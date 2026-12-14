"""Measure pinned HTTP packages with a shared loopback peer. Fails on a bad response."""

import argparse
import contextlib
import csv
import hashlib
import http.client
import json
import math
import os
from pathlib import Path
import platform
import socket
import statistics
import subprocess
import tempfile
import time

VERSIONS = ("1.0.0", "2.0.0")
# package, path, verb, body size, concurrency, client connection policy
CASES = [
    ("Client", "/small", "GET", 64, 1, "default"),
    ("Client", "/close", "GET", 64, 1, "close"),
    ("Client", "/echo", "POST", 4096, 1, "default"),
    ("Client", "/large", "GET", 65536, 1, "default"),
    ("Server", "/small", "GET", 64, 1, "default"),
    ("Server", "/small", "GET", 64, 1, "close"),
    ("Server", "/small", "GET", 64, 8, "default"),
    ("Server", "/small", "GET", 64, 8, "close"),
    ("Server", "/small", "GET", 64, 32, "default"),
    ("Server", "/echo", "POST", 4096, 8, "default"),
    ("Server", "/static/blob.txt", "GET", 65536, 8, "default"),
]


@contextlib.contextmanager
def background(cmd, stop):
    with subprocess.Popen(
        cmd, stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True
    ) as proc:
        try:
            yield proc
        finally:
            try:
                proc.communicate(input=stop, timeout=6)
            except subprocess.TimeoutExpired:
                proc.kill()
                proc.communicate()


def run_child(cmd, timeout):
    result = subprocess.run(cmd, capture_output=True, text=True, timeout=timeout)
    if result.returncode:
        raise RuntimeError(
            f"{cmd} exited {result.returncode}: {result.stderr} {result.stdout[:1500]}"
        )
    return result.stdout


def local_port():
    with socket.socket() as sock:
        sock.bind(("127.0.0.1", 0))
        return sock.getsockname()[1]


def wait_server(proc, port):
    deadline = time.monotonic() + 20
    while proc.poll() is None and time.monotonic() < deadline:
        conn = http.client.HTTPConnection("127.0.0.1", port, timeout=1)
        try:
            conn.request("GET", "/small", headers={"Connection": "close"})
            response = conn.getresponse()
            if response.status == 200 and response.read() == b"x" * 64:
                return
        except OSError:
            pass
        finally:
            conn.close()
        time.sleep(0.05)
    raise RuntimeError(
        f"Kinal server failed to become ready on {port}, exit {proc.poll()}"
    )


def measure(out, data, case, version, count, warm):
    side, path, method, size, concurrency, policy = case
    ext = ".exe" if os.name == "nt" else ""
    peer = out / ("peer" + ext)
    binary = out / (side + "-" + version) / ("bench" + ext)
    if side == "Client":
        with background([peer, "serve"], "") as server:
            port = int(server.stdout.readline())
            stdout = run_child(
                [
                    binary,
                    f"http://127.0.0.1:{port}{path}",
                    method,
                    str(size),
                    str(warm),
                    str(count),
                ],
                max(120, count * 2),
            )
            wall, *samples = map(int, stdout.split())
            server.stdin.write("stats\n")
            server.stdin.flush()
            connections, requests = map(int, server.stdout.readline().split())
            if requests != count + warm:
                raise RuntimeError(f"unexpected HTTP request count {requests}")
        result = dict(
            wall_ns=wall,
            samples_ns=samples,
            connections=connections,
            connection_observations=requests,
        )
    else:
        port = local_port()
        with background([binary, str(port), str(data)], "\n") as server:
            wait_server(server, port)
            stdout = run_child(
                [
                    peer,
                    "load",
                    f"http://127.0.0.1:{port}{path}",
                    method,
                    str(size),
                    str(concurrency),
                    str(warm),
                    str(count),
                    policy,
                ],
                max(120, count * 2),
            )
        result = json.loads(stdout)
        result["connection_observations"] = count
    if (
        len(result["samples_ns"]) != count
        or min(result["samples_ns"]) <= 0
        or result["wall_ns"] <= 0
    ):
        raise RuntimeError("invalid timing data")
    return result


def summary(rows, stream):
    dest = csv.writer(stream)
    dest.writerow(
        [
            "package",
            "path",
            "method",
            "bytes",
            "concurrency",
            "policy",
            "version",
            "rounds",
            "n_per_round",
            "median_rps",
            "median_p50_ms",
            "median_p95_ms",
            "new_connections",
            "observed_requests",
        ]
    )
    for case in CASES:
        for v in VERSIONS:
            group = [r for r in rows if tuple(r["case"]) == case and r["version"] == v]
            if not group:
                continue
            counts = [len(r["samples_ns"]) for r in group]
            rps = statistics.median(
                n * 1e9 / r["wall_ns"] for n, r in zip(counts, group)
            )

            def quantile(q):
                return (
                    statistics.median(
                        sorted(r["samples_ns"])[math.ceil(q * n) - 1]
                        for n, r in zip(counts, group)
                    )
                    / 1e6
                )

            dest.writerow(
                [
                    {"Client": "IO.Request", "Server": "IO.Web"}[case[0]],
                    *case[1:],
                    v,
                    len(group),
                    counts[0],
                    round(rps, 2),
                    round(quantile(0.5), 4),
                    round(quantile(0.95), 4),
                    sum(r["connections"] for r in group),
                    sum(r["connection_observations"] for r in group),
                ]
            )


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build_dir", type=Path)
    parser.add_argument("results", type=Path, help="new output directory")
    parser.add_argument("--rounds", type=int, default=6)
    parser.add_argument(
        "--count", type=int, default=256, help="requests per round at concurrency one"
    )
    parser.add_argument("--environment", default="native")
    parser.add_argument(
        "--round-gap",
        type=float,
        default=45 if os.name == "nt" else 0,
        help="idle seconds between rounds to let short-lived TCP ports recover",
    )
    args = parser.parse_args()
    if args.rounds < 1 or not 1 <= args.count <= 4096 or args.round_gap < 0:
        parser.error(
            "expected positive rounds, count in 1..4096, and a non-negative gap"
        )
    out = args.build_dir.resolve()
    args.results.mkdir(exist_ok=False, parents=True)
    ext = ".exe" if os.name == "nt" else ""
    bins = [
        out / (side + "-" + v) / ("bench" + ext)
        for side in ("Client", "Server")
        for v in VERSIONS
    ]
    build = json.loads((out / "build.json").read_text())
    meta = dict(
        platform=platform.platform(),
        machine=platform.machine(),
        cpu=platform.processor(),
        logical_cpu=os.cpu_count(),
        environment=args.environment,
        round_gap_seconds=args.round_gap,
        build=build,
        sha256={
            str(p): digest(p)
            for p in [*bins, out / ("peer" + ext), Path(build["compiler"])]
        },
    )
    (args.results / "environment.json").write_text(
        json.dumps(meta, indent=2), encoding="utf-8"
    )
    rows = []
    with tempfile.TemporaryDirectory() as scratch, (
        args.results / "samples.jsonl"
    ).open("w") as log:
        data = Path(scratch)
        (data / "blob.txt").write_bytes(b"x" * 65536)
        for i in range(args.rounds):
            for j, case in enumerate(CASES):
                versions = VERSIONS if (i + j) % 2 == 0 else VERSIONS[::-1]
                count = args.count * (1 if case[4] == 1 else 3)
                warm = max(12, case[4] * 2)
                for version in versions:
                    result = measure(out, data, case, version, count, warm)
                    result.update(case=case, version=version, round=i + 1, warmup=warm)
                    rows.append(result)
                    print(
                        json.dumps(result, separators=(",", ":")), file=log, flush=True
                    )
            print(f"round {i+1}/{args.rounds} complete", flush=True)
            if i + 1 < args.rounds:
                time.sleep(args.round_gap)
    with (args.results / "summary.csv").open(
        "w", newline="", encoding="utf-8"
    ) as stream:
        summary(rows, stream)


if __name__ == "__main__":
    main()
