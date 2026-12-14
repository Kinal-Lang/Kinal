# Build Guide

The development branch builds from the pinned 1.1.0 SDK using `python x.py selfhost-bootstrap --stage0-bundle <sdk>`. The resulting public compiler is stage3. See the [release process](releasing.md) for convergence checks and packaging. The CMake and `x.py dist` commands below also support the C maintenance toolchain.

## Prerequisites

- Python 3.10+
- CMake 3.20+
- Ninja
- LLVM/Clang toolchain (obtain via `python x.py fetch llvm-prebuilt`)
- Zig (for target runtime builds, obtain via `python x.py fetch zig-prebuilt`)
- OpenSSL command-line tool on `PATH` for HTTPS fixture tests (OpenSSL 1.1.1/3.x command syntax)

HTTPS tests generate a fresh one-day localhost certificate and private key at
runtime. Generated files stay in a private temporary directory and are removed
before the fixture serves requests. Missing or failing OpenSSL is a test failure,
not a skipped test. No certificate is added to the system trust store.
Run the compiler-independent fixture checks with
`python -m unittest discover -s tests -p test_request_https_fixture.py`.
Their Python TLS client verifies trust and both localhost/127.0.0.1 identities;
this does not change the current `IO.Request` peer-verification limitation
documented in [IO.Request](../docs/stdlib/request.md).

On Linux, the LLVM bootstrap builds `libLLVM.so` from the official archive's
static components when necessary. This requires a host C++ development toolchain
and LLVM's system libraries (such as zlib, zstd, and libxml2). The shared runtime
is built atomically and a failed link is reported before the toolchain is marked
ready. A complete system installation can also be selected with `LLVM_DIR`.

On an Intel Mac with Homebrew, run `python3 infra/scripts/install_macos_llvm.py`. It verifies the Intel LLVM and lld 21.1.8 bottles before installing them through Homebrew. On Apple Silicon, use `brew install llvm@21 lld@21`.

## Build the SDK compiler

Use the same [Kinal-ThirdParty](https://github.com/Kinal-Lang/Kinal-ThirdParty) revision as the checkout step in `.github/workflows/ci.yml`. Place it next to the Kinal repository. The bootstrap uses the LLVM manifests, cJSON and CivetWeb from that directory and uses Zig to build target runtime objects.

Download the ZIP and its `SHA256SUMS-<host>.txt` from the [pinned release](https://github.com/Kinal-Lang/Kinal/releases/tag/v1.1.0) into a directory such as `seed-download`. The following commands use Windows x64 as an example. Substitute your host tag and choose a destination that does not exist yet.

```sh
python -m infra.scripts.selfhost_release extract-seed seed-download v1.1.0 win-x64 out/selfhost/stage0-host
python x.py selfhost-bootstrap --stage0-bundle out/selfhost/stage0-host --max-stage 3
```

The first command verifies the archive checksum and host architecture. The second builds three generations and writes `out/selfhost/bootstrap-report.json`. Use the resulting [stage1 and stage3 executables for regression tests](testing.md).

The compiler project sets `Optimization = O2` for all three stages. Windows x64 also uses full LTO for stages 2 and 3. These settings apply to the compiler executable. Projects you build keep their own optimization settings.

After convergence, run `python -m infra.scripts.selfhost_release build-lsp` to add the Kinal language server and diagnostic catalogs to stage3. See the [language server guide](language-server.md) for configuration and tests.

## C maintenance commands

```bash
# Check environment
python x.py doctor

# Development build (Debug)
python x.py dev

# Release build
python x.py dev --release

# Run tests
python x.py test

# Build a C maintenance distribution
python x.py dist
```

## Build Outputs

| Path | Description |
|------|-------------|
| `out/selfhost/stage3/` | Converged SDK compiler and KinalVM |
| `out/build/host-debug/` | CMake build directory |
| `out/stage/host-debug/` | Staged artifacts (compiler + VM + runtime) |
| `artifacts/release/` | Release packages |

## Version Numbers

The root `VERSION` file controls both component versions. Regenerate `apps/kinal-selfhost/src/IO/Kinal/Compiler/Core/BuildInfo.kn` with `python -m infra.scripts.x.compiler_metadata` and verify it with `--check`. CMake reads it during configuration and generates `generated/kn/version.h` in the build directory.

KinalVM embeds the `kinalvm` component version through the generated
`apps/kinalvm/src/IO/Kinal/VM/BuildInfo.kn` Unit. It is checked in so a clean
checkout supports direct source/project builds with a bootstrap compiler. After
editing `VERSION`, regenerate it with `python -m infra.scripts.x.vm_metadata`;
`python -m infra.scripts.x.vm_metadata --check` verifies synchronization. The C
and selfhost VM build helpers also refresh it automatically. Distribution bundles
include the matching canonical `VERSION` file.

The Native interpreter profiles in `apps/kinalvm/kinal.knproj` and
`apps/kinalvm/windows.knproj` use `Optimization = O2`. This optimizes the interpreter
itself. The `vm` profile emits portable KNC with no Native optimization flags.

See [releasing.md](releasing.md) for details.

## Selecting and Checking a C Toolchain

The C maintenance commands build the reference compiler, its language server and KinalVM. The current hosted workflows select LLVM 21. When choosing a system LLVM, point LLVM_DIR at its CMake package directory and ensure the matching clang, libraries and target dependencies are available. Do not silently mix llvm-config/clang from another installed major version.

```bash
python x.py status
python x.py status --json
python -m infra.scripts.x.vm_metadata --check
```

`out/stage/host-release/` is the Release counterpart of the Debug staging directory. Use that exact compiler path during verification when PATH contains another installation. `python x.py test --release --build` rebuilds before validation; independent Python VM fixtures still need a matching KINAL_VM_PATH as explained in [Testing](testing.md).

For native cross-compilation, a target triple is not a complete SDK: target CRT/system libraries, compatible package assets, startup files and a linker remain required. Preserve the staged bundle layout for LLVM, linker, runtime and stdpkg discovery. `python x.py dist` packages the host release; there is no x.py release command.
