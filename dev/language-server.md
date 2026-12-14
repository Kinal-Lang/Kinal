# Kinal language server

The 1.2 development branch builds `kinal-lsp-server` from [apps/kinal-lsp](../apps/kinal-lsp/kinal.knproj). It runs over standard input and output. Editors keep using the same executable name. Kinal 1.1.0 ships the earlier C++ server.

## Build and test

Start with a [three-stage compiler build](build.md). From the repository root, run the following commands.

```sh
python -m infra.scripts.selfhost_release build-lsp
python tests/lsp/run_lsp_tests.py --profile bounded --out-dir out/lsp-tests
python tests/lsp/check_editor.py --server out/selfhost/stage3/kinal-lsp-server --expected-version 1.2.0
```

On Windows, append `.exe` to the server path. Point an editor to that executable or use the complete SDK. Keep its standard packages and the `locales` directory available. The editor project excludes the compiler driver entry and code generators. This keeps LLVM out of the running server. The standalone CMake target under `apps/kinal-lsp/server` builds the C++ reference implementation for older tools.

The bounded profile exercises 650 generated units and 360 edits. Use `--profile soak` for 1,200 units and 1,600 edits. The [edit benchmark](../benchmarks/README.md#editor-diagnostics-and-completion) measures completion while a previous validation is queued, idle completion and diagnostics. After extracting the SDK, the packager tests the server against small fixtures and both the compiler and language server projects. It checks completion, definitions and diagnostic recovery after an unsaved edit.

## Projects and unsaved documents

The server loads the nearest `kinal.knproj`. It selects `Lsp.Profile`, then `DefaultProfile`, then the first declared profile. The selected profile supplies the target and backend. `Lsp.ExtraSets` adds source sets to an explicit `Source.Sets` selection. Omitting `Sets` or writing `Sets = [];` already selects all declared sets. Package resolution uses the selected profile’s pins. See [project files](../docs/cli/project-files.md) for the full rules.

Open source files and manifests override disk contents in memory. With `StrictProjectScope`, a file outside the selected graph is checked on its own. A project scan binds the project as a whole. Interactive diagnostics bind the active document against project declarations. Completion, hover and navigation use source locations in the unspecialized declarations so that a generic use leads back to the original definition.

A package error can prevent the compiler from checking your code. The server shows the first such error on the active document or, during a project scan, on the manifest. The diagnostic links to the package source.

The server indexes references to an overload set by unit, owner and name. Rename edits apply to the entire set. Renaming an import alias changes the local binding. The server rejects renames that would redirect a bare reference to a local or parameter. A name after an explicit receiver, such as `row.Count`, remains separate from a local called `Count`. Library sources are read-only. Review multi-file edits in your client before applying them.

## Protocol and cache behavior

- Positions are zero-based UTF-16 columns. The server converts them to the compiler’s UTF-8 byte offsets. A change batch applies in order. A malformed range, split surrogate pair or stale version leaves the previous buffer intact.
- Clients may negotiate `experimental.kinalDeferredDiagnostics` and send `kinalDeferDiagnostics: true` on `textDocument/didChange`. Request the latest validation with a `kinal/validateDocument` notification carrying `uri` and `version`. Clients that omit the flag receive diagnostics immediately.
- With `experimental.kinalProjectDiagnostics`, send a `kinal/projectDiagnostics` request containing the manifest URI in `uri`. Results include the manifest and checked project sources.
- Semantic token deltas refer to the previous result for the same document. An unknown ID requests a full result. The `kinal/stdlibText` method returns library text for the virtual module keys issued by the server.
- Edits that keep the same imports can reuse immutable token streams for other units. A code change creates fresh bindings. When only trivia changes and there are no diagnostics, the server may reuse the empty diagnostic result. Line-sensitive `Unsafe Alias` directives require reanalysis.
