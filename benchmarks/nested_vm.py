"""Time 0-5 nested KinalVM interpreters, one fresh process per depth, without a time limit."""

import argparse
import csv
from datetime import timedelta
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import threading
import time


ROOT = Path(__file__).resolve().parents[1]
EXE = ".exe" if os.name == "nt" else ""
DEFAULT_COMPILER = ROOT / "out/kinalvm/sdk" / ("kinal" + EXE)
SOURCE = """Unit Bench.Nesting;

Get IO.Console;

Static Function int Main(string[] args)
{
    int rounds = [int](args[0]);
    int checksum = 7;
    For (int i = 0; i < rounds; i++)
    {
        checksum = (checksum * 17 + i) % 4093;
    }
    IO.Console.PrintLine(checksum);
    Return 42;
}
"""


def build_inputs(compiler, folder):
    project = ROOT / "apps/kinalvm/kinal.knproj"
    runner = folder / ("kinalvm" + EXE)
    (folder / "bench.kn").write_text(SOURCE, encoding="utf-8")
    for args in (
        ["build", "--project", project, "--profile", "release", "--lto=thin", "-o", runner],
        ["vm", "build", "--project", project, "--profile", "vm", "-o", "kinalvm.knc"],
        ["vm", "build", "--no-module-discovery", "bench.kn", "-o", "bench.knc"],
    ):
        subprocess.run([compiler, *args], cwd=folder, check=True)
    return runner


def measure(runner, depth):
    command = [runner, *(["kinalvm.knc"] * depth), "bench.knc", "32"]
    finished = threading.Event()

    def heartbeat():
        progress_start = time.monotonic()
        while not finished.wait(60):
            elapsed = timedelta(seconds=int(time.monotonic() - progress_start))
            print(f"  depth {depth} still running, elapsed {elapsed}", flush=True)

    print(f"Starting depth {depth} ...", flush=True)
    thread = threading.Thread(target=heartbeat, daemon=True)
    thread.start()
    try:
        start = time.perf_counter()
        result = subprocess.run(command, cwd=runner.parent, capture_output=True,
                                stdin=subprocess.DEVNULL)
        seconds = time.perf_counter() - start
    finally:
        finished.set()
        thread.join()
    return seconds, result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", type=Path, default=DEFAULT_COMPILER,
                        help="matching selfhost kinal executable")
    parser.add_argument("--out", type=Path, help="new directory for binaries and timings.csv")
    parser.add_argument("--max-depth", type=int, choices=range(6), default=5)
    args = parser.parse_args()
    compiler = args.compiler.resolve()
    if not compiler.is_file():
        parser.error(f"missing compiler: {compiler}; set --compiler to the matching selfhost kinal")
    if args.out:
        folder = args.out.resolve()
        folder.mkdir(parents=True, exist_ok=False)
    else:
        runs = ROOT / "benchmarks/results/runs"
        runs.mkdir(parents=True, exist_ok=True)
        folder = Path(tempfile.mkdtemp(prefix="nested-vm-", dir=runs))
    csv_path = folder / "timings.csv"
    print(f"Results: {csv_path}\nBuilding runner, interpreter and workload ...", flush=True)
    runner = build_inputs(compiler, folder)
    # Pay the first Windows executable launch cost before measuring depth zero.
    subprocess.run([runner, "--version"], cwd=folder, stdout=subprocess.DEVNULL, check=True)
    all_ok = True
    baseline = None
    with csv_path.open("x", encoding="utf-8", newline="") as stream:
        writer = csv.writer(stream)
        writer.writerow(["depth", "wall_seconds", "relative_to_depth_0", "exit_code", "stdout", "stderr", "ok"])
        stream.flush()
        for depth in range(args.max_depth + 1):
            seconds, result = measure(runner, depth)
            ok = result.returncode == 42 and result.stdout.splitlines() == [b"2931"] and not result.stderr
            if depth == 0 and ok:
                baseline = seconds
            ratio = f"{seconds / baseline:.2f}" if baseline and ok else ""
            stdout = result.stdout.decode("utf-8", errors="replace").rstrip("\r\n")
            stderr = result.stderr.decode("utf-8", errors="replace").rstrip("\r\n")
            writer.writerow([depth, f"{seconds:.6f}", ratio, result.returncode, stdout, stderr, ok])
            stream.flush()
            if ok:
                comparison = f" ({ratio}x depth 0)" if ratio else ""
                print(f"  OK  {seconds:.6f} s{comparison}", flush=True)
            else:
                all_ok = False
                print(f"  FAILED after {seconds:.6f} s, exit={result.returncode}, "
                      f"stdout={stdout!r}, stderr={stderr!r}", flush=True)
    return 0 if all_ok else 1


if __name__ == "__main__":
    try:
        sys.exit(main())
    except KeyboardInterrupt:
        sys.exit(130)
