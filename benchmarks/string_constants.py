"""Compare two matching SDKs on the same checked Native and KNC workloads."""
import argparse
import hashlib
import json
import os
from pathlib import Path
from statistics import median
import subprocess
import tempfile

CASES = ("length + constant index", "read-only local", "returned writable array",
         "constant interpolation", "Const + ToChars", "runtime ToChars")
DATA = b"0123456789abcdef"
SOURCE = Path(__file__).with_suffix(".kn")


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def reference(n):
    scalar = read = write = 17
    for i in range(n):
        value = 88 if (write & 15) == (i & 15) else DATA[i & 15]
        write = (write * 33 + value + i) & 0x7fffffff
        scalar = (scalar * 33 + 16 + DATA[7] + i) & 0x7fffffff
        read = (read * 33 + DATA[read & 15] + i) & 0x7fffffff
    return [scalar, read, write, read, read, read]


def sample(command, folder, count, expected, combined):
    # A shared heap can move a collection from one loop into another when
    # earlier allocations disappear. Use a fresh process per loop by default.
    times = []
    for mode in ([-1] if combined else range(len(expected))):
        stdin = f"{count}\n".encode() + DATA + f"\n{mode}\n".encode()
        result = subprocess.run(command, cwd=folder, input=stdin, capture_output=True, check=True, timeout=150)
        rows = [list(map(int, line.split())) for line in result.stdout.splitlines() if line.strip()]
        wanted = list(range(len(expected))) if combined else [mode]
        if len(rows) != len(wanted) or any(len(row) != 3 or row[:2] != [m, expected[m]] or row[2] <= 0
                                           for m, row in zip(wanted, rows)):
            raise ValueError((command, rows, expected))
        times.extend(row[2] for row in rows)
    return times


def measure(options, folder):
    ext = ".exe" if os.name == "nt" else ""
    sdks = {"before": options.before.resolve(), "after": options.after.resolve()}
    data = dict(source_sha256=digest(SOURCE), samples=options.samples, combined=options.combined, binaries={})
    for label, sdk in sdks.items():
        data["binaries"][label] = {exe: digest(sdk / (exe + ext)) for exe in ("kinal", "kinalvm")}
    for backend, count in (("native", options.native_count), ("vm", options.vm_count)):
        flags = ["-O3", "--lto=full"] if backend == "native" else []
        expected = reference(count)
        commands = {}
        sizes = {}
        for label, sdk in sdks.items():
            artifact = folder / (label + (ext if backend == "native" else ".knc"))
            compiler = sdk / ("kinal" + ext)
            runner = sdk / ("kinalvm" + ext)
            prefix = [] if backend == "native" else ["vm"]
            subprocess.run([compiler, *prefix, "build", "--no-module-discovery", SOURCE,
                            *flags, "-o", artifact], cwd=folder, check=True, timeout=150)
            commands[label] = [artifact] if backend == "native" else [runner, artifact]
            sizes[label] = artifact.stat().st_size
        if backend == "vm":
            commands["old_image_updated_vm"] = [commands["after"][0], commands["before"][1]]
        raw = {k: [] for k in commands}
        for command in commands.values():
            sample(command, folder, count, expected, options.combined)
        for iteration in range(options.samples):
            keys = list(commands)
            offset = iteration % len(keys)
            for key in keys[offset:] + keys[:offset]:
                raw[key].append(sample(commands[key], folder, count, expected, options.combined))
        times = {k: list(map(median, zip(*values))) for k, values in raw.items()}
        data[backend] = dict(iterations=count, flags=flags, checksums=expected, size=sizes,
                             samples_ns=raw, median_ns=times)
    return data


def report(data):
    layout = ("The six loops run in the same process. A collection triggered by prior allocations "
              "can affect a later loop. Compare the whole batch for this configuration."
              if data["combined"] else "Each loop runs in its own process with a fresh heap.")
    lines = ["# String constant benchmarks", "", layout, "",
             f"Each cell is the median of {data['samples']} fresh processes after one warm-up. "
             "The runner rotates the order and checks every result against a Python implementation. "
             "The timed loop excludes compilation, program startup and console I/O.", "",
             "Native uses `-O3 --lto=full`. KNC uses the default VM build. Each SDK runs its own program. "
             "The additional VM column runs the original bytecode on the updated interpreter to isolate "
             "interpreter changes. Speedups compare the two matched SDKs.", ""]
    for backend in ("native", "vm"):
        item = data[backend]
        times = item["median_ns"]
        count = item["iterations"]
        lines += [f"## {backend.upper()} · {count:,} iterations", "",
                  f"Program size changed from {item['size']['before']:,} to {item['size']['after']:,} bytes.", "",
                  "| Workload | Before ns/op | After ns/op | Speedup |" +
                  (" Old KNC on updated VM ns/op |" if backend == "vm" else ""),
                  "|---|---:|---:|---:|" + ("---:|" if backend == "vm" else "")]
        for index, name in enumerate(CASES):
            old, new = (times[label][index] / count for label in ("before", "after"))
            extra = f" {times['old_image_updated_vm'][index] / count:.2f} |" if backend == "vm" else ""
            lines.append(f"| {name} | {old:.2f} | {new:.2f} | {old / new:.2f}× |" + extra)
        if data["combined"]:
            totals = {key: median(map(sum, batches)) / 1e6 for key, batches in item["samples_ns"].items()}
            before, after = totals["before"], totals["after"]
            lines += ["", f"Median batch time changed from {before:.2f} ms to {after:.2f} ms ({before/after:.2f}×)."]
        lines.append("")
    lines += ["Each iteration includes a dependent integer checksum. Results describe these small loops. "
              "The writable case creates an independent array, edits one byte and reads another index. "
              "The runtime case uses text supplied on standard input.", "",
              "See [raw samples and SHA-256 digests](string_constants.json).", ""]
    return "\n".join(lines)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("before", type=Path)
    parser.add_argument("after", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--combined", action="store_true", help="share one heap between the six loops")
    parser.add_argument("--samples", type=int, default=7)
    parser.add_argument("--native-count", type=int, default=300000)
    parser.add_argument("--vm-count", type=int, default=10000)
    args = parser.parse_args()
    if min(args.samples, args.native_count, args.vm_count) < 1:
        parser.error("counts must be positive")
    outputs = [args.out / "string_constants.json", args.out / "PERFORMANCE.md"]
    if any(p.exists() for p in outputs):
        parser.error("choose an output directory without a prior report")
    args.out.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="kinal-strings-") as tmp:
        data = measure(args, Path(tmp))
    data["cases"] = CASES
    outputs[0].write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8")
    outputs[1].write_text(report(data), encoding="utf-8")
    print(report(data))


if __name__ == "__main__":
    main()
