# kinal CLI Overview

`kinal` is the unified command-line tool for the Kinal language. All operations are distinguished by **subcommands**; each subcommand has its own independent set of options.

This reference covers the self-hosted compiler in the SDK. The `metrics` command is exclusive to that compiler. Legacy C output formats are identified separately. See [Project Files](project-files.md) for build configuration and [Backend Support](../advanced/backend-support.md) for execution limits.

## Subcommand Reference

| Subcommand | Purpose |
|------------|---------|
| [`build`](#kinal-build) | Compile source code to native executables, object files, assembly, or IR |
| [`run`](#kinal-run) | Compile a source file to a temporary native executable and run it immediately |
| [`fmt`](fmt.md) | Format `.kn` source files |
| [`vm`](vm.md) | Bytecode operations (build `.knc`, run, pack vm-exe) |
| [`pkg`](packages.md) | Package management (build `.klib`, view info, unpack) |
| [`metrics`](metrics.md) | Project complexity, text/JSON/HTML reports (selfhost only) |

```
kinal [options] <subcommand> [options] [args...]
kinal build [options] <input file> [file2 ...]
kinal run [options] <file.kn> [-- program-args...]
```

---

## Global Options

### Version

```bash
kinal --version            # Show compiler version
kinal -V                   # Same (short form)
kinal --version --verbose  # Also show KinalVM version
```

For source-level access to the same version families, use `IO.Version` and `IO.Version.VM`. See [IO.Version Constants](../advanced/version-constants.md).

### Diagnostic Language and Localization

`--lang` and `--locale-file` can be placed **before** (global) or **after** (local) a subcommand with the same effect:

```bash
kinal --lang zh build main.kn    # Global
kinal build --lang zh main.kn    # Equivalent: local
```

| Option | Default | Description |
|--------|---------|-------------|
| `--lang <en\|zh>` | `en` | Diagnostic output language |
| `--locale-file <file>` | — | Custom locale JSON (overrides the built-in language pack) |

> **Tip:** When `--lang zh` is specified, the tool automatically looks for `locales/zh-CN.json` in the same directory as the compiler.  Usually no manual `--locale-file` is needed.

---

## Quick Reference

```bash
# Compile to executable
kinal build main.kn -o main

# Compile to object file
kinal build main.kn --emit obj -o main.o

# Output LLVM IR
kinal build main.kn --emit ir

# Quick run (native compile, auto-cleanup after execution)
kinal run main.kn

# Build bytecode
kinal vm build main.kn -o main.knc

# Build from a project file
kinal build --project .

# Run via VM
kinal vm run main.kn

# Format code
kinal fmt main.kn

# View .klib info
kinal pkg info mylib.klib
```

---

## kinal build

Compile `.kn` source files to native outputs.

```
kinal build [options] <file.kn> [file2.kn ...]
```

### Output Control

| Option | Description |
|--------|-------------|
| `-o, --output <file>` | Specify the output file path |
| `--emit <mode>` | Output format (see table below), default `bin` |
| `--kind <type>` | Artifact type: `exe` (default), `static`, `shared` |

#### `--emit` Modes

| Mode | Description |
|------|-------------|
| `bin` | Link to an executable (default) |
| `obj` | Generate an object file (`.o` / `.obj`) |
| `asm` | Generate assembly code |
| `ir` | Generate LLVM IR (`.ll`) |
| `check` | Stop after semantic analysis and write a deterministic `.kcheck` summary; no backend or linker is invoked |
| `tokens` | Stop after lexical analysis and write a deterministic token summary |
| `ast` | Stop after parsing and write a deterministic AST summary |

Use `--emit check` for editor or CI validation. Both compilers report the target, pointer width and build environment. Read the `format` field before consuming the other counters.

| Compiler | Summary format | Selected fields |
| --- | --- | --- |
| C stage0 | `kinal-sema-v1` | Declaration counts, `hir_unresolved_calls` and binary HIR statistics |
| Self-hosted | `kinal-selfhost-sema-v1` | Unit and declaration counts, generic instances, `bound_expressions` and `unresolved_expressions` |

Use `build --emit ast` to inspect syntax without loading dependencies. The compiler preserves the syntax of imported generic types even when their declarations are unavailable. For example, `List<List<int>>` can appear in a source-only summary. Use `--emit check` to resolve imports and check type arguments.

Use `--emit tokens` to inspect spelling. Each token row contains its kind, one-based line and byte column, and the original bytes in uppercase hexadecimal. A leading UTF-8 BOM is excluded from the column count. The self-hosted compiler keeps token lists for lexical metrics and releases its references to them after dependency discovery in ordinary checks and backend builds. [Compiler time and memory measurements](../../benchmarks/README.md#source-token-storage)

### Target Platform

| Option | Description |
|--------|-------------|
| `--target <triple>` | Target platform triple (e.g. `x86_64-pc-linux-gnu`) |
| `--freestanding` | Bare-metal/embedded mode |
| `--env <env>` | Execution environment: `hosted` (default) or `freestanding` |
| `--runtime <type>` | Runtime: `none`, `alloc`, `gc` |
| `--panic <strategy>` | Panic strategy: `trap`, `loop` |
| `--entry <symbol>` | Override entry symbol (default `Main`/`KMain`) |

#### Built-in Platform Aliases

| Alias | Equivalent Triple |
|-------|------------------|
| `win86` | `i686-pc-windows-msvc` |
| `win64` | `x86_64-pc-windows-msvc` |
| `win-arm64` | `aarch64-pc-windows-msvc` |
| `linux64` | `x86_64-pc-linux-gnu` |
| `linux-arm64` | `aarch64-unknown-linux-gnu` |
| `macos-x64` | `x86_64-apple-darwin` |
| `macos-arm64` | `aarch64-apple-darwin` |
| `bare64` | `x86_64-unknown-none-elf` |
| `bare-arm64` | `aarch64-unknown-none-elf` |

### Native optimization

Both `build` and `run` accept the following options. Put them before the `--` that separates program arguments. They apply to Native builds. The VM bytecode compiler rejects native optimization flags.

| Option | Purpose |
|---|---|
| `-O0` | Minimize optimization for debugging. This does not generate debug symbols. |
| `-O1` | Use a lighter optimization pipeline. |
| `-O2` | Optimize for general application performance. Start here for a release. |
| `-O3` | Try more aggressive optimizations. Measure code size and speed. |
| `-Os`, `-Oz` | Favor smaller code. `-Oz` puts more weight on size. |
| `--cpu=generic` | Use a portable baseline for the selected target. |
| `--cpu=native` | Use this host's CPU and features. Requires the host target. |
| `--cpu=<name>` | Select an LLVM CPU for the target architecture, such as `znver4` on x86-64. |
| `--lto=off`, `--lto=thin`, `--lto=full` | Select [link-time optimization](../advanced/linking.md). Bare `--lto` selects full. |
| `--pgo-generate`, `--pgo-use=<file>` | Instrument a program or consume a merged LLVM profile. |
| `--fast-math` | Allow floating-point reassociation, contraction and assumptions about signed zero, NaNs and infinities. |
| `--strip` | Run `llvm-strip` on a linked executable or shared library. Keep an unstripped copy when debugging. |
| `--opt-report` | Save LLVM YAML remarks on inlining, vectorization and loop unrolling to `<output>.opt.yaml`. |

```sh
kinal run main.kn -O1 -- input.txt
kinal build main.kn -O2 --lto=thin -o app
kinal build main.kn -O3 --cpu=native --lto=full --opt-report -o app-local
kinal build main.kn -Oz --strip -o app-small
kinal build main.kn -O2 --emit ir -o main.ll
```

With no options the existing Native code generation path stays in effect. LTO defaults to off. Specifying CPU, fast math, PGO or an optimization report without a level selects O2. Strip alone leaves optimization unchanged. An explicit level also applies to IR, assembly and object output. With LTO, the level controls pre-link optimization. The linker may use a separate optimization policy, including level 2 for size modes. At O0 the compiler can still remove unreachable platform branches before LTO.

When compiling Kinal source to optimized LLVM IR, the self-hosted compiler removes the leading Clang comment that names its temporary input file. This makes it possible to compare the saved files byte for byte across output directories. The LLVM source filename and instructions are preserved.

A binary built for a specific CPU may use instructions unavailable on another machine. Choose a compatible baseline for distribution. Fast math is always opt-in, including at O3. Avoid it when code depends on exact IEEE floating-point behavior. The optimization level does not relax Kinal's type or bounds checks.

A report covers compilation of a module and can be empty when there are no matching decisions. It does not include final linker passes. For `kinal run`, the selfhost driver writes `kinal-run.opt.yaml` in the current directory. For stable report names prefer a single source build with an explicit output. Use `--show-link` to inspect native tool arguments and `--time` to measure build phases.

On macOS, the SDK runs LLVM utilities in their installed directory so they can find the matching dynamic libraries. If you use a custom LLVM 21 installation, set `KINAL_CLANG` to its Clang executable and `KINAL_LLVM_BIN` to the directory containing `llvm-ar`, `llvm-strip` and `llvm-profdata`.

### Profile-guided optimization

Use a hosted Native executable on the current host with a matching LLVM toolchain, compiler-rt profile runtime and `llvm-profdata`. Choose a representative workload. In PowerShell, add the Windows SDK directory and its `linker/` subdirectory to PATH, then run the example.

```powershell
kinal build main.kn -O2 --pgo-generate -o train.exe
$env:LLVM_PROFILE_FILE = "$PWD/workload.profraw"
.\train.exe
Remove-Item Env:LLVM_PROFILE_FILE
llvm-profdata merge workload.profraw -o workload.profdata
kinal build main.kn -O2 --pgo-use=workload.profdata -o app.exe
```

The SDK tools directory is `linker/`. On POSIX set `LLVM_PROFILE_FILE=workload.profraw ./train` for the training run. For several workloads use distinct raw files and pass all of them to `llvm-profdata merge`. Keep sources, CPU, level and LTO consistent across training and use. Regenerate the data after changing the program. Generation and use are mutually exclusive. Both require a level above O0. A raw file must be merged before use.

[Project profiles](project-files.md) can supply each setting. Override them with CLI values or `--no-fast-math`, `--no-strip`, `--no-opt-report`, `--no-pgo` and `--lto=off`.

### Linking Options

| Option | Description |
|--------|-------------|
| `-L, --lib-dir <dir>` | Add a library search directory |
| `-l, --lib <name>` | Link the specified library |
| `--link-file <file>` | Link a specific object file |
| `--link-root <dir>` | Add a link root directory |
| `--link-arg <arg>` | Pass extra arguments to the linker |
| `--link-script <script>` | Freestanding linker script (`.ld`) |
| `--linker <backend>` | Linker backend: `lld`, `zig`, `msvc`; Windows/freestanding default LLD, hosted Linux/macOS prefer Zig |
| `--linker-path <path>` | Specify linker executable path |
| `--lto[=off\|full\|thin]` | Link-time optimization (default `off`) |
| `--crt <auto\|dynamic\|static>` | CRT selection (default `auto`) |
| `--no-crt` | Freestanding only: suppress CRT |
| `--no-default-libs` | Do not link default libraries |
| `--show-link` | Display the link command |
| `--show-link-search` | Display library search paths |

### Project and Packages

| Option | Description |
|--------|-------------|
| `--project <file\|dir>` | Build from `kinal.knproj` or a legacy project manifest |
| `--profile <name>` | Select a profile from `kinal.knproj` |
| `--pkg-root <dir>` | Add a package search root directory |
| `--stdpkg-root <dir>` | Override the standard package root directory |

If `--project` points to a directory, `kinal` looks for `kinal.knproj` first. Without `--profile`, it uses `DefaultProfile`, or the first declared profile if that field is absent. See [Project Files](project-files.md) for field support, path rules, CLI overrides and source participation modes.

### Frontend Options

| Option | Description |
|--------|-------------|
| `--strict-null` | Check nullable references and definite assignment. Off by default. See [nullable references](../language/variables.md). |
| `--no-module-discovery` | Disable automatic module discovery |
| `--keep-temps` | Retain intermediate files |

### Diagnostics

| Option | Description |
|--------|-------------|
| `-h, --help` | Show help |
| `--color <auto\|always\|never>` | Color output mode |
| `--lang <en\|zh>` | Diagnostic language |
| `--locale-file <file>` | Custom locale file |
| `--Werror` | Treat warnings as errors |
| `--warn-level <level>` | Warning level (`0` disables warnings) |

### Developer Options

| Option | Description |
|--------|-------------|
| `--trace` | Print compile phase trace |
| `--time` | Print compile phase timing |
| `--dump-locale-en <file>` | Export English locale template JSON (for translation use) |

---

## Input File Types

`kinal build` accepts multiple input formats, allowing entry at different stages of the compilation pipeline:

| Extension | Description |
|-----------|-------------|
| `.kn` / `.kinal` / `.fx` | Full frontend compilation |
| `.ll` / `.s` / `.asm` | Continue compilation from an intermediate representation |
| `.o` / `.obj` | Continue from object file and link |
| `.knc` | Bytecode; use `kinal vm run`, `kinal vm disasm`, or `kinal vm pack` |

---

## kinal run

Accepts the same [native optimization options](#native-optimization) as `build`.

Compile a source file to a native executable and run it immediately; the temporary file is deleted automatically after execution. Ideal for rapid iteration — similar to `go run`.

```
kinal run [options] <file.kn> [-- program-args...]
```

| Option | Description |
|--------|-------------|
| `--strict-null` | Check nullable references and definite assignment. Off by default. See [nullable references](../language/variables.md). |
| `--no-module-discovery` | Disable source file/module auto-discovery |
| `--project <file\|dir>` | Run from `kinal.knproj` or a legacy project manifest |
| `--profile <name>` | Select a profile from `kinal.knproj` |
| `--pkg-root <dir>` | Add a local package root directory |
| `--stdpkg-root <dir>` | Override the official stdpkg root directory |
| `--keep-temps` | Retain the temporary executable after execution |
| `-L, --lib-dir <dir>` | Add a library search directory |
| `-l, --lib <name>` | Link the specified library |
| `--link-file <file>` | Link a specific object/archive file |
| `--link-root <dir>` | Add a link root directory |
| `--link-arg <arg>` | Pass extra arguments to the linker |
| `--lang <en\|zh>` | Diagnostic language |
| `--locale-file <file>` | Custom locale file |
| `--color <auto\|always\|never>` | Diagnostic color mode |
| `--Werror` | Treat warnings as errors |
| `--warn-level <n>` | Warning level (0 disables warnings) |

`kinal run` compiles the source file to a temporary native executable via the LLVM backend and cleans it up after execution. All arguments after `--` are passed as-is to the executed program.

> To run `.knc` bytecode, use `kinal vm run` instead.

```bash
# Quick run
kinal run main.kn

# Run from the default project profile
kinal run --project .

# Pass program arguments
kinal run main.kn -- arg1 arg2

# Keep the temporary executable for debugging
kinal run --keep-temps main.kn
```

---

## Common Workflows

### Development and Debugging

```bash
# Quick compile and run (native, similar to go run)
kinal run main.kn

# View LLVM IR
kinal build main.kn --emit ir --keep-temps
```

### Production Builds

```bash
# Optimized build with LTO
kinal build main.kn -o app -O2 --lto=thin

# Static library
kinal build mylib.kn --kind static -o libmylib.a

# Shared library
kinal build mylib.kn --kind shared -o libmylib.so
```

### Cross-Compilation

```bash
# Compile a Windows executable from Linux
kinal build --target win64 main.kn -o main.exe --linker zig

# Embedded bare-metal target
kinal build --target bare-arm64 \
      --freestanding \
      --runtime none \
      --panic trap \
      main.kn -o firmware.elf
```

### Chinese Diagnostics

```bash
kinal build --lang zh main.kn
```

---

## VM / Package Management Quick Reference

```bash
# Bytecode operations
kinal vm build main.kn -o main.knc
kinal vm build --project . --profile vm
kinal vm run main.kn                       # or main.knc
kinal vm disasm main.knc
kinal vm pack main.kn -o myapp             # Standalone executable

# Package management
kinal pkg build --manifest mylib/ -o mylib.klib
kinal pkg info mylib.klib
kinal pkg unpack mylib.klib -o output_dir/
```

> See [kinal vm](vm.md) and [kinal pkg](packages.md) for detailed options.

---

## See Also

- [kinal fmt](fmt.md) — Code formatting
- [kinal vm](vm.md) — Bytecode VM operations
- [kinal pkg](packages.md) — Package management
- [Cross-Compilation](../advanced/cross-compilation.md) — Cross-platform build details
- [Linking](../advanced/linking.md) — Linker configuration
- [Freestanding](../advanced/freestanding.md) — Embedded/OS-less environments
- [CLI Specification](cli-spec.md) — CLI design specification (developer reference)
