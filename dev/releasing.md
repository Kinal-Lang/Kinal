# Releasing Kinal

The public SDK ships the stage3 compiler under the name `kinal`. The last C feature release is v0.10.0. Its maintenance branch, `maintenance/c-0.10`, retains the C compiler and its manually dispatched CI and release workflows.

## Prepare the version

Set the compiler and VM component versions independently in `VERSION`. Regenerate both checked-in metadata units and add release notes in `dev/releases/<compiler-version>.md`.

```sh
python -m infra.scripts.x.compiler_metadata
python -m infra.scripts.x.vm_metadata
```

The KNC wire revision is independent of both components. Revision 4 embeds the producing compiler version.

## Validate the SDK

Push the release commit to the default branch. **CI** runs on Windows, Linux and macOS on x64 and Arm64. Each host verifies the pinned release, uses its compiler to build stage1, then builds stage2 and stage3 in turn. The regression suite compares stage3 against stage1 so both use the same language rules and diagnostics. It extracts the public ZIP, checks that its compiler matches the converged binary, and builds and executes Native and KNC programs with the extracted SDK. Pull requests run the same checks. Default-branch pushes also upload the release archives and per-host checksums.

To reproduce convergence locally, use the version set by `SEED_TAG` in `.github/workflows/ci.yml`. For this branch, pass an extracted v1.1.0 SDK to `python x.py selfhost-bootstrap --stage0-bundle <sdk>`. The build refreshes the runtime, standard packages and bridge objects in the isolated copy, retaining the published compiler. Run `tests/selfhost/run_selfhost_tests.py` with `--stage0-role bootstrap`, passing stage1 to `--stage0` and stage3 to `--compiler`. The Linux and macOS linker wrapper uses LLVM 21; `KINAL_CLANG` can select its executable explicitly. On macOS, freestanding ELF builds run the linker from the Homebrew lld@21 keg.

Each host builds the [language server](language-server.md) with the verified stage3 compiler and runs the bounded LSP suite. Packaging checks the architecture of that executable and runs editor contracts against the extracted SDK, including its version and localized diagnostics.

The SDK includes both language editions of the documentation. Links to compiler sources and benchmarks point to the commit that produced the SDK, so development builds work before a tag exists. When building from a source archive without Git metadata or `GITHUB_SHA`, the packager uses the version tag.

## Create a GitHub release

After all six CI jobs pass, dispatch **Release** on the same commit. Optionally supply the CI run ID. A matching `v<compiler-version>` tag also triggers draft preparation. The workflow verifies the default branch, commit, workflow, six successful jobs and all archive checksums before assembling the release. It reuses the tested SDKs. Manual dispatch defaults to a draft; explicitly select `publish` to publish after uploading the assets.

GitHub Release publication and website deployment have separate workflows. The installer and production download feed should continue to point to the latest public release while a newer draft is being reviewed.
