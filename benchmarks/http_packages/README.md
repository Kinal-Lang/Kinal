# IO.Request and IO.Web HTTP/1.1 benchmark

Use a hosted Windows or Linux Kinal SDK containing the official 1.0.0 packages, Python 3, Go 1.19+, and the host C compiler used by the Kinal package builder. Run from the Kinal repository root:

~~~powershell
python benchmarks/http_packages/build.py artifacts/release/Kinal-win-x64/kinal.exe benchmarks/results/http-build
python benchmarks/http_packages/run.py benchmarks/results/http-build benchmarks/results/http-run
~~~

On Linux, pass the Linux SDK's kinal executable. If the SDK linker cannot use the host compiler, pass --system-linker to build.py to link both Kinal versions' emitted objects with the same system cc and SDK runtime. When cross-building the Go peer, include peer.go and clock_linux.go or clock_windows.go and pass the executable to build.py with --prebuilt-peer.

Client.kn and Server.kn are compiled unchanged with exact 1.0.0 and 2.0.0 package pins. The 1.0.0 objects come from the SDK. The 2.0.0 objects and archives are built from the checkout. Go supplies the same local reference server or load generator to both versions. Tests use IPv4 loopback and plain HTTP/1.1. Each pair alternates execution order every round. No external web service is contacted.

* IO.Request sends serial GET or POST requests through the public API. The Go endpoint normally permits connection reuse. On /close it explicitly closes each connection. The client times each API call and validates status, length and text. Overall wall time includes validation.
* IO.Web serves a 64-byte dynamic GET, a 4 KiB POST echo, or a cached-on-disk 64 KiB static file. The Go client drains and validates every response. Each concurrency slot issues one request at a time. Both the allowed-reuse and forced-close cases use the same transport and load generator.
* A fresh server and client are used for each sample. Process startup, readiness probes and warmup are outside the timed phase. The default is six rounds with 256 timed requests per serial case and 768 per concurrent case, plus at least two warmup requests per concurrency slot (minimum 12).
* summary.csv uses the median round throughput and the median of within-round nearest-rank latency percentiles. IO.Request connection counts include warmup, while IO.Web counts new TCP connections during the timed phase only. samples.jsonl contains each request duration, round wall time and connection count. environment.json records the compiler and executable hashes.

The suite measures local API and transport costs. TLS, Internet latency, streaming uploads and sustained application load require separate measurements.

## Recorded runs

Both runs used the Kinal 1.0.0 SDK. The 2.0 package sources came from revision `287a3f6` with a local correction to the C argument widths for `__kn_request_send`. Each result includes HTTP status and body validation.

* [Windows x64](../baselines/20261123-http-packages-windows-x64.csv) ran natively on an i7-13700KF (16 cores, 24 threads), Windows 11 build 26300, with `--rounds 6 --count 192 --round-gap 45`. The gap lets short-lived TCP ports recover. An earlier run without pacing hit a TCP connect timeout and was excluded in full.
* [Ubuntu 22.04 x64](../baselines/20261123-http-packages-ubuntu-x64-tcg.csv) ran in QEMU TCG software emulation with four virtual CPUs, using `--rounds 4 --count 128` and the Linux system linker. Use these numbers only to compare versions within this guest. A native Linux baseline is still needed.
