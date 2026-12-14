# Testing Guide

## Self-hosted compiler tests

Run these commands from the source root after a [three-stage build](build.md). Use the exact executables produced by that build. On Windows, add `.exe` to both compiler paths.

```sh
python tests/selfhost/run_selfhost_tests.py --root . --stage0-role bootstrap --stage0 out/selfhost/stage1/kinal --compiler out/selfhost/stage3/kinal --out-dir out/selfhost/tests
```

The suite compares the first and third generations of the current sources. It exercises the parser, type checker, Native backend, KNC execution and CLI. The KNC tests cover the registered VM programs and a separate language suite with generics, aggregates and invalid inputs. The suite runs successful builds on the stage3 VM and the stage1 VM when present, checks repeated emission and exercises the superloop and listing options. See `out/selfhost/tests/results.json` for the results. Set `KINAL_VM_PATH` to the stage3 VM before running Python unit discovery separately.

The Native GC tests retain a chain of 100,000 nodes across a collection. The separate `gc_block_lookup` fixture checks interior pointers across address ranges, index collisions, headers, gaps, one-past-the-end addresses and the fallback search.

The [language server tests](language-server.md) exercise the stage3 executable, including incremental updates, UTF-16 ranges, project scope, generic navigation and SDK relocation.

## Native optimization tests

Use the matching LLVM tools and host profile runtime. The first command covers levels, LTO, CPU attributes, fast math, project overrides, stripping, reports and the PGO training cycle. The second compares 22 kernels on Windows and requires a fresh results directory.

```sh
python -X utf8 tests/selfhost/check_native_optimization.py path/to/kinal out/native-opt --pgo
python -X utf8 benchmarks/native_optimization.py path/to/kinal.exe out/native-bench --pgo
```

The C maintenance tests below use the compiler in `apps/kinal`, the VM built with it, the shared runtime and the standard library.

## Build and Run

```bash
python x.py dev --release
python x.py test --release
python x.py test --release --full
```

`test` uses an existing staged compiler unless it is missing or `--build` is passed. Rebuild after changing compiler/runtime sources; otherwise a successful run may describe an older executable.

| Option | Behavior |
|--------|----------|
| `--release` | Select `out/stage/host-release/` instead of `host-debug/` |
| `--compiler <path>` | Use an explicit compiler executable |
| `--build` | Build and stage the selected host configuration first |
| `--full` | Run `tests/manifest.json` and driver integrations instead of the smoke and freestanding manifests |

Both modes also run Python unit discovery, builtin/opcode/stdlib ownership checks, package payload/cache checks, target spelling checks, version checks, and parser/Sema stage checks. `--full` describes the main regression manifest; it does not include every independent LSP, stress, or selfhost workflow.

Some Python VM fixtures independently default to `out/stage/host-debug/kinalvm`; `--release` does not redirect that default. To validate a freshly built release VM, set `KINAL_VM_PATH` before running the suite:

```bash
# Linux/macOS
export KINAL_VM_PATH="$PWD/out/stage/host-release/kinalvm"
```

```powershell
# Windows PowerShell
$env:KINAL_VM_PATH = (Resolve-Path out/stage/host-release/kinalvm.exe).Path
```

## Focused Checks

```bash
python tests/run_tests.py --compiler out/stage/host-release/kinal.exe --manifest tests/smoke.json --out-dir out/test/docs-smoke
python tests/run_stage_tests.py --compiler out/stage/host-release/kinal.exe
python -m unittest discover -s tests -p test_knc_numeric_format.py
python tests/check_builtin_registry.py
python tests/check_knc_opcode_registry.py
python tests/check_stdlib_coverage.py
```

The explicit compiler paths above use Windows spelling; on Linux/macOS omit `.exe`. `x.py test` does not accept a positional source filename. To investigate one program, use `kinal build`/`run`, or pass a small temporary manifest to `tests/run_tests.py`.

For a change to variadic calls, run `variadic_functions`, `variadic_expand` and `variadic_members` on Native and KNC. Check argument order, empty and repeated expansions, forwarding into `any[]`, generic inference, overload ties and array aliasing. The manifest includes invalid calls and declarations. `tests/selfhost/check_freestanding.py` also checks rejection without hosted storage.

## Manifest Contract

A source file is not automatically a regression merely because it exists under `tests/`. Register it in the appropriate JSON manifest.

| Field | Meaning |
|-------|---------|
| `name` | Unique test/artifact name |
| `sources` | Source file list, relative to the repository root |
| `expected` | Expected stdout for an executed positive case |
| `expect_error` | Expected compiler-error text for a negative case |
| `compile_only` | Successful compilation and artifact creation are sufficient |
| `platforms` | Restrict execution to supported host platforms |
| `expected_exit_code` | Program exit code; default is zero |
| `stdin` | Text supplied to the program's standard input |
| `runtime_files` | Additional files copied beside the generated executable |

Inspect adjacent entries before adding a case: optional fixture, target, backend, and link settings depend on the runner. `error_` is a naming convention, not the mechanism that makes a test negative. The runner reads `expect_error`; comments in `.kn` files do not replace manifest expectations.

Tests commonly live in `tests/common/`, with host-specific programs in `tests/windows/`, `tests/linux/`, and `tests/macos/`. A manifest can refer to multiple source files and exercise imported units together.

## Writing Useful Regressions

1. Reduce the problem to a complete program or project that triggers the actual behavior.
2. For runtime changes, assert observable output/exit status; compilation alone is insufficient.
3. For errors, check the intended diagnostic and ensure no backend or host crash occurs.
4. Register the case in the main manifest and, when appropriate, smoke or freestanding coverage.
5. For builtin/official-package additions, update `tests/stdlib_coverage.json` and run its ownership check.
6. For KNC opcode changes, update emitter, declarations, sizes, loader/VM behavior, and the ABI registry check together.

Use a scratch name such as `out/test/my_case_data/` for files created by the program. On Unix, `out/test/my_case` may already be the generated executable. Keep network tests on local fixtures, distinguish optional prerequisites from failures, and preserve deterministic output.

## Stress, LSP, and Cross-Platform Evidence

```bash
python x.py stress --release --profile quick
python x.py stress --release --profile max
python tests/lsp/run_lsp_tests.py --help
```

Stress tests generate workloads under `out/stress/`; they complement the behavioral manifest. The LSP runner covers diagnostics and editor protocol behavior and has its own arguments and generated workspaces.

The hosted CI matrix includes Windows, Linux, and macOS on x64 and ARM64. Cross-target IR/object emission establishes code generation for a target, not successful execution on that target. Record the host, compiler path/version, manifest, skips, and failures when reporting results. A green C suite does not establish selfhost bootstrap stability.

## See Also

- [Build Guide](build.md)
- [Architecture](architecture.md)
- [Diagnostic Reference](../docs/advanced/error-codes/index.md)
- [KinalVM](../docs/cli/vm.md)
