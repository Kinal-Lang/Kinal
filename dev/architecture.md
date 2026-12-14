# Project Structure

```
Kinal/
├── VERSION                  # Kinal version number (single source of truth)
├── CMakeLists.txt           # Root CMake configuration
├── x.py                     # Build entry script
├── apps/
│   ├── kinal-selfhost/      # SDK compiler (Kinal) and native bridge
│   ├── kinal/               # Reference compiler (C)
│   │   ├── include/kn/      # Compiler headers (version.h is generated in the build tree)
│   │   └── src/             # Compiler source code
│   ├── kinal-lsp/           # Language server
│   │   ├── src/             # SDK server (Kinal)
│   │   └── server/src/      # C++ reference implementation
│   └── kinalvm/             # KinalVM virtual machine (written in Kinal)
│       └── src/
├── libs/
│   ├── runtime/             # Runtime library (C)
│   └── std/                 # Standard library packages (stdpkg)
├── infra/
│   ├── assets/              # Asset files (locales, etc.)
│   ├── cmake/               # CMake modules
│   ├── scripts/             # Python build scripts
│   └── toolchains/          # CMake toolchain files
├── tests/                   # Compiler test cases
├── docs/                    # User documentation
└── dev/                     # Developer specification documents (this directory)
```

## Core Components

- The **SDK compiler** in [apps/kinal-selfhost](../apps/kinal-selfhost/README.md) is written in Kinal. Its two backends generate native code through LLVM and bytecode for KinalVM.
- The **C compiler** in `apps/kinal/` supports maintenance builds and comparisons with earlier releases.
- **KinalVM** (`apps/kinalvm/`): A bytecode virtual machine written in Kinal itself
- The [language server](language-server.md) shares the self-hosted compiler frontend and indexes source declarations for editor requests.
- **Runtime** (`libs/runtime/`): Target platform runtime library (C)
- **Standard Library** (`libs/std/`): Standard library packages distributed as stdpkg

## Self-hosted compiler

`CompileSession` resolves sources, project profiles and package versions. The lexer and parser retain source locations on tokens and syntax nodes. The specializer materializes generic declarations as needed. `SemanticCompilation` checks visibility, resolves calls and builds typed HIR. The Native backend sends LLVM IR through the bridge in `apps/kinal-selfhost/bridge`. The KNC backend encodes instructions for KinalVM.

CI uses the version in `SEED_TAG` to build stage1, then runs two more generations from the same sources. Stage2 and stage3 must agree byte for byte. The [release process](releasing.md) packages stage3 together with its VM, libraries and toolchain.

Token streams use `List<Token>` from lexing through parsing. Source probes are indexed by canonical path and by unit. The editor reuses immutable tokens across edits and rebuilds mutable trees for semantic analysis.

## C reference compiler

```text
Lexer -> Parser AST -> Sema -> Typed HIR slices (Call v1 + Binary v1) -> Native LLVM / KNC
```

The HIR boundary is being introduced incrementally. Sema normalizes every
direct and member call into `KnResolvedCall`, including the selected
builtin/function/delegate or static/direct/virtual/interface method target.
Native and KNC dispatch from that record; they must not infer the call kind
again from parser-facing names and flags.

The C frontend indexes top-level functions by source name and by compiled
symbol. Candidates for a source name retain declaration order so overload and
visibility checks see the same functions in both the compiler and the language
server. A generic specialization enters both indexes as soon as it is created.
After checking the bodies, Sema appends specializations to the AST in index
order. Call HIR can then use the same symbol index to find the final target.

For class, interface, struct and enum lookups, the C frontend expands local
renames once per query. Qualification preserves the final identifier, so only
declarations with a matching identifier need visibility and import checks.
For example, both `Left.Box` and `Right.Box` remain candidates for `Box`.
This avoids building qualified strings for every unrelated declaration.

Typed Binary HIR v1 applies the same rule to every `EXPR_BINARY`. Sema stores a
backend-independent `KnResolvedBinary` plan with:

- `kind`: numeric arithmetic, string concatenation, pointer arithmetic,
  bitwise, string/reference/scalar equality, numeric comparison, or logical
  short-circuit lowering
- `lhs_coercion` and `rhs_coercion`: the already-selected operand types
- `pointer_side`: which operand is the pointer for pointer arithmetic
- `is_unsigned` and `integer_bits`: signedness and the resolved 8/16/32/64-bit
  width; `isize` and `usize` follow the target pointer width

Both Native LLVM and KNC consume this plan directly. Backend code may select a
mechanical instruction for the recorded plan, but must not repeat Sema's type
classification or choose different coercions. Equality on aggregate or `any`
values is not part of Binary HIR v1 and is rejected by Sema before either
backend runs.

This is not yet a complete Typed HIR. Other expression families do not yet
have a backend-independent resolved plan and still rely on typed-AST semantics.
They will move behind the same boundary incrementally. `kinal build --emit
check` exposes deterministic
`kinal-call-hir-v1` and `kinal-binary-hir-v1` structural counts for stage
differential tests.

## Variadic calls

For a direct `[Variadic]` call the parser marks `Expand` on the argument. During overload resolution and generic inference, an expanded array contributes its element type. The selected call keeps fixed parameters separate and groups the remaining arguments into one array. An expansion cannot bind a fixed parameter.

Native and KNC evaluate the explicit arguments once in source order, retaining the source arrays until the copy is complete. They compute the combined length, allocate a new outer array and fill it in order. Omitted defaults run afterwards. The callee still receives one array in the final slot. This uses the existing KNC instructions and leaves C ABI signatures unchanged. See [Functions](../docs/language/functions.md).

## KNC Unsigned Integer ABI

Unsigned integer operations that differ from their signed equivalents use
stable KNC opcodes appended after the existing opcode space:

| ID | Opcode |
|---:|---|
| 130 | `UDivInt` |
| 131 | `URemInt` |
| 132 | `ULtInt` |
| 133 | `ULeInt` |
| 134 | `UGtInt` |
| 135 | `UGeInt` |
| 136 | `LShrInt` |

Each instruction is five bytes: `[opcode, dst, lhs, rhs, width]`. `width` is
the Binary HIR `integer_bits` value and must be one of 8, 16, 32, or 64. These
IDs and the width byte are bytecode ABI and must not be reordered or omitted.

The existing KNC condition/backedge/superloop comparison shortcuts are
signed-only. An unsigned comparison skips those shortcuts, emits the matching
unsigned opcode, and uses the general expression-plus-branch path. This keeps
optimization from changing unsigned ordering semantics.

## KNC Numeric Storage and Rounding

C and selfhost emit KNC2 revision 4. After the magic and two little-endian u16
fields (revision and flags), a length-prefixed UTF-8 string records the producing
compiler version. The rest uses the revision 3 layout. File, memory and packed
loaders accept revisions 2 (signed i32 constants), 3 and 4 (signed i64).
On a producer version mismatch, an otherwise compatible program runs normally.
Loading or execution errors include both versions once the producer can be read.

Float registers remain binary64 containers. `FloatToF32` (137) is three bytes:
`[opcode, dst, src]`; it rounds a Float value to IEEE binary32 and widens the
rounded value back to the register container. `IntToF32` (138) is four bytes:
`[opcode, dst, src, unsigned]`; the final byte is 0 for signed and 1 for unsigned.
This direct integer conversion avoids double rounding through binary64.
Typed f32 transfers and numeric operands are rounded before use, and f32
arithmetic is rounded after each operation. Function-object calls normalize
f32 parameters at entry because argument type information is erased there.

`tests/test_knc_numeric_format.py` checks the reader independently with hand-built
v2/v3/v4 files and packed payloads, IEEE boundary cases, and exact-rational f32
arithmetic oracles. Set `KINAL_V2_VM_PATH` to an old VM executable to include
its explicit version-3 rejection check.

## Builtin Registry Boundary

`KnBuiltinKind` is the stable compiler-wide builtin identity space and ends in
`KN_BUILTIN_COUNT`. Backend responsibility groups and the sparse KNC/VM ABI ID
mapping live in `kn_std.c`; KNC consumes that mapping instead of maintaining a
second switch. VM IDs are stable ABI values, so unimplemented reserved IDs stay
as gaps rather than being renumbered.

Native lowering dispatches through small responsibility helpers (platform,
collections, system, text, filesystem, and dynamic operations), with collection
lowering split again by string/dict/list/set/math/conversion. Adding a builtin
must update the centralized registry and its actual Native helper. The
`tests/check_builtin_registry.py` structural check enforces:

~~~text
all builtin kinds == exactly one Native lowering
KNC emitted builtin IDs ⊆ VM handlers ⊆ Bytecode.BuiltinId declarations
~~~

An unavailable VM builtin must fail during KNC compilation; emitting bytecode
that can only reach `Unregistered builtin` at runtime is not allowed.

## Large-Function Boundaries

Sema expression analysis keeps the public recursive dispatcher small by moving
leaf expression families, direct calls, and member-builtin families into
single-responsibility helpers. Member builtin probes use an explicit boolean
“handled” result; an unknown type is a valid error result and must never be used
as the not-handled sentinel.

Hosted runtime IR construction is coordinated by `build_runtime_hosted`, which
calls ordered helpers for declarations, console, string operations, conversions,
time, and entry generation. `HostedPlatformApi` carries the small set of
Win32 LLVM handles shared by console and entry lowering. Helper extraction must
preserve LLVM declaration/body creation order because generated IR is part of
the compiler's differential-test surface.

The O0+ASan build uses `-Wframe-larger-than=16384` as a structural guard.
The Sema dispatcher, builtin dispatcher, and hosted runtime coordinator are
required to stay below that threshold.

## Driver, Packages and Runtime Ownership

The C driver selects a project/profile, collects local source candidates, resolves declared Unit imports and packages, performs frontend analysis, then emits Native LLVM or KNC. Backend selection is explicit; --emit check/tokens/ast stop before code generation/linking. Package archives contain source/native assets rather than serialized typed HIR.

The C compiler is not the same component as the language runtime. `libs/runtime` supplies legacy C runtime helpers and narrow native ABI leaves. Versioned `IO.Core`/`IO.Kinal.Runtime` sources also implement public standard-library algorithms, managed data and host-boundary wrappers in Kinal. C-built applications can consume these packages without using the selfhost compiler. Preserve the ownership/ABI boundary; do not return legacy-C managed allocations through a package path requiring another runtime's ownership.

Hosted Native storage uses frame/global roots and managed closure cells. KNC has its own register/object/capture representations; an ABI or frontend type existing in Native does not establish KNC lowering. See [Backend Support](../docs/advanced/backend-support.md), [Memory](../docs/advanced/memory-management.md) and [Testing](testing.md).
