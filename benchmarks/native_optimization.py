"""Interleave native optimization configurations on the checked 22-kernel suite."""
import argparse
from collections import defaultdict
from math import exp, log
from pathlib import Path
from random import Random
from statistics import median
import shutil
import subprocess
import time

import suite

CONFIGS = {
    "default": [],
    **{"O" + level: ["-O" + level] for level in "0123sz"},
    "O2-thin": ["-O2", "--lto=thin"],
    "O3-full": ["-O3", "--lto=full"],
    "native": ["-O3", "--cpu=native", "--lto=full", "--strip"],
}


def train(compiler, source, out, journal):
    # Train on the smaller checked inputs and measure the catalog sizes.
    exe = out / "training.exe"
    subprocess.run([compiler, "build", source, "--no-module-discovery", "-O2",
                    "--pgo-generate", "-o", exe], cwd=out, check=True, timeout=180)
    variant = dict(id="training", cwd=str(out), run=[str(exe)])
    raw = []
    previous = suite.lab.ENV.get("LLVM_PROFILE_FILE")
    try:
        for index, case in enumerate(suite.CATALOG):
            path = out / f"train-{index}.profraw"
            suite.lab.ENV["LLVM_PROFILE_FILE"] = str(path)
            size = min(map(int, case["expected"]))
            with suite.worker(variant, index, size) as child:
                suite.checked_batch(child, journal, "training", variant, case["name"], size, 7)
            raw.append(path)
    finally:
        if previous is None:
            suite.lab.ENV.pop("LLVM_PROFILE_FILE", None)
        else:
            suite.lab.ENV["LLVM_PROFILE_FILE"] = previous
    tool = compiler.parent / "linker" / "llvm-profdata.exe"
    profile = out / "training.profdata"
    subprocess.run([tool if tool.exists() else "llvm-profdata", "merge", *raw, "-o", profile],
                   cwd=out, check=True, timeout=120)
    return profile


def compare(compiler, out, rounds, configs, pgo=False):
    out.mkdir(parents=True, exist_ok=False)
    source = out / "bench.kn"
    shutil.copyfile(suite.ROOT / "bench.kn", source)
    journal = suite.Journal(out)
    if pgo:
        profile = train(compiler, source, out, journal)
        configs = dict(configs, PGO=["-O2", "--pgo-use=" + str(profile)])
    rng = Random(1214)
    cases = list(enumerate(suite.CATALOG))
    variants = {}
    builds = defaultdict(list)
    elapsed = defaultdict(list)
    reps = {}
    for label, flags in configs.items():
        exe = out / (label + "-kernels.exe")
        variants[label] = dict(id=label, cwd=str(out), run=[str(exe)], flags=flags)
    # Run a full untimed build round to warm filesystem and compiler dependencies.
    order = list(variants)
    for r in range(rounds + 1):
        rng.shuffle(order)
        for label in order:
            v = variants[label]
            cmd = [compiler, "build", source, "--no-module-discovery", *v["flags"], "-o", v["run"][0]]
            start = time.perf_counter()
            subprocess.run(cmd, check=True, cwd=out, timeout=180)
            ms = 1000 * (time.perf_counter() - start)
            journal.write("build", variant=label, warmup=r == 0, wall_ms=ms)
            if r:
                builds[label].append(ms)
    for r in range(rounds):
        rng.shuffle(cases)
        for case_id, case in cases:
            name, size = case["name"], case["size"]
            rng.shuffle(order)
            for label in order:
                v = variants[label]
                with suite.worker(v, case_id, size) as child:
                    first = suite.checked_batch(child, journal, "warmup", v, name, size, 7)
                    # Use equal work for all variants. Seven seeds per cycle.
                    reps.setdefault(name, 7 * max(1, min(10000, round(12 / max(first["wall_ms"], .01)))))
                    for index in range(3):
                        sample = suite.checked_batch(child, journal, "runtime", v, name, size, reps[name],
                                                     process=r, sample=index)
                        elapsed[label, name].append(sample["wall_ms"] / reps[name])
        print(f"verified round {r+1}/{rounds}", flush=True)
    rows = {}
    for label, v in variants.items():
        binary = Path(v["run"][0])
        times = {name: median(elapsed[label, name]) for name in reps}
        speedup = exp(sum(log(median(elapsed["default", name]) / value)
                          for name, value in times.items()) / len(times))
        rows[label] = dict(flags=v["flags"], build_ms=median(builds[label]), bytes=binary.stat().st_size,
                           sha256=suite.lab.sha(binary), runtime_ms=times, speedup=speedup)
        print(f"{label:10} {median(builds[label]):7.1f} ms {binary.stat().st_size/1024:7.1f} KiB {speedup:.3f}x")
    suite.save_json(out / "summary.json", dict(host=suite.host_name(), compiler=suite.lab.sha(compiler),
                    source=suite.lab.sha(source), processes=rounds, samples=3, repetitions=reps, variants=rows))


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("compiler", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--rounds", type=int, default=3)
    parser.add_argument("--pgo", action="store_true", help="Also train and measure an O2 PGO build")
    args = parser.parse_args()
    if args.rounds < 1:
        parser.error("rounds must be positive")
    compare(args.compiler.resolve(), args.out.resolve(), args.rounds, CONFIGS, args.pgo)
