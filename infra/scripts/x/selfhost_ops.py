from __future__ import annotations

import os
import shutil
import sys
from pathlib import Path

from .context import (
    ROOT,
    SELFHOST_APP_DIR,
    SELFHOST_OUT,
    exe_name,
    host_tag,
    is_windows,
    release_dir,
    release_fallback_dir,
    stage_dir,
)
from .llvm import detect_llvm_dir, llvm_bin_dir
from .release_ops import build_official_stdpkg_klibs, create_kinalvm_stdpkg
from .runtime_build import build_cjson_for_available_targets, build_runtime_for_host, kinalvm_host_project
from .util import run
from .vm_metadata import generate_kinalvm_build_info
from .compiler_metadata import generate_selfhost_build_info


def default_staged_compiler(release: bool) -> Path:
    return stage_dir("Release" if release else "Debug") / exe_name("kinal")


def selfhost_stage0_dir() -> Path:
    return SELFHOST_OUT / "stage0-host"


def selfhost_stage0_exe() -> Path:
    return selfhost_stage0_dir() / exe_name("kinal")


def selfhost_stage1_dir() -> Path:
    return SELFHOST_OUT / "stage1"


def selfhost_stage1_exe() -> Path:
    return selfhost_stage1_dir() / exe_name("kinal")


def selfhost_test_dir() -> Path:
    return SELFHOST_OUT / "tests"


def selfhost_bridge_object() -> Path:
    return SELFHOST_OUT / "bridge" / "kn_selfhost_llvm.o"


def build_selfhost_icon() -> Path | None:
    if not is_windows():
        return None
    output = selfhost_bridge_object().with_name("kinal.res")
    output.parent.mkdir(parents=True, exist_ok=True)
    resource = ROOT / "apps/kinal/resources/kinal.rc"
    # Compile the original resource script, including its original resource ID.
    run([llvm_bin_dir(detect_llvm_dir()) / "llvm-rc.exe", "/FO", output,
         resource.name], cwd=resource.parent)
    return output


def build_selfhost_bridge() -> Path:
    llvm_dir = detect_llvm_dir()
    llvm_root = llvm_dir.resolve().parents[2]
    llvm_bin = llvm_bin_dir(llvm_dir)
    clang = llvm_bin / exe_name("clang")
    if not clang.is_file():
        raise SystemExit(f"LLVM clang was not found: {clang}")
    current_path = os.environ.get("PATH", "")
    llvm_bin_text = str(llvm_bin)
    if llvm_bin_text not in current_path.split(os.pathsep):
        os.environ["PATH"] = llvm_bin_text + (os.pathsep + current_path if current_path else "")
    output = selfhost_bridge_object()
    output.parent.mkdir(parents=True, exist_ok=True)
    run(
        [
            clang,
            "-std=c11",
            "-O2",
            "-Wall",
            "-Wextra",
            "-Werror",
            "-I",
            SELFHOST_APP_DIR / "bridge" / "include",
            "-I",
            llvm_root / "include",
            "-c",
            SELFHOST_APP_DIR / "bridge" / "src" / "kn_selfhost_llvm.c",
            "-o",
            output,
        ]
    )
    runtime_output = output.with_name("kn_selfhost_runtime.o")
    run(
        [
            clang,
            "-std=c11",
            "-O2",
            "-Wall",
            "-Wextra",
            "-Werror",
            "-I",
            SELFHOST_APP_DIR / "bridge" / "include",
            "-c",
            SELFHOST_APP_DIR / "bridge" / "src" / "kn_selfhost_runtime.c",
            "-o",
            runtime_output,
        ]
    )
    return output


def copy_selfhost_llvm_runtime(stage0: Path, stage1: Path) -> None:
    if is_windows():
        for name in ("LLVM-C.dll", "LTO.dll", "Remarks.dll"):
            source = stage0.parent / name
            if source.is_file():
                shutil.copy2(source, stage1.parent / name)
        return

    # Non-Windows stage1 links with an rpath into the frozen stage0 bundle.
    # Keep a local copy as well so the stage can later be packaged in isolation.
    source_dir = stage0.parent / "llvm" / "lib"
    target_dir = stage1.parent / "llvm" / "lib"
    if source_dir.is_dir():
        shutil.copytree(source_dir, target_dir, dirs_exist_ok=True)


def sync_selfhost_stdlib_native_assets(stage0: Path) -> None:
    packaged = stage0.parent / "stdpkg"
    if not packaged.is_dir():
        return
    for native_dir in sorted(packaged.glob("*/*/native")):
        relative = native_dir.relative_to(packaged)
        shutil.copytree(native_dir, ROOT / "libs" / "std" / relative, dirs_exist_ok=True)


def write_selfhost_clang_wrapper(stage1_root: Path) -> None:
    llvm_dir = detect_llvm_dir()
    clang = llvm_bin_dir(llvm_dir) / exe_name("clang")
    if not clang.is_file():
        raise SystemExit(f"LLVM clang was not found: {clang}")
    if is_windows():
        # Native IR/LTO compilation must also work outside a developer PATH.
        target = stage1_root / "linker" / "clang.exe"
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(clang, target)
        return
    wrapper = stage1_root / "linker" / "clang"
    wrapper.parent.mkdir(parents=True, exist_ok=True)
    # Homebrew Cellar and runner-specific paths may change after installation.
    wrapper.write_text("""#!/bin/sh
set -eu
if [ -n "${KINAL_CLANG:-}" ]; then exec "$KINAL_CLANG" "$@"; fi
if command -v clang-21 >/dev/null 2>&1; then exec clang-21 "$@"; fi
if command -v brew >/dev/null 2>&1; then
    clang="$(brew --prefix llvm@21)/bin/clang"
    if [ -x "$clang" ]; then exec "$clang" "$@"; fi
fi
if [ -x /usr/lib/llvm-21/bin/clang ]; then exec /usr/lib/llvm-21/bin/clang "$@"; fi
echo "Install LLVM 21 or set KINAL_CLANG to its clang executable." >&2
exit 127
""", encoding="utf-8", newline="\n")
    wrapper.chmod(0o755)

    # Homebrew lld loads its own dylibs relative to its executable. Run it
    # inside its keg, including after the SDK moves to a different machine.
    elf_linker = stage1_root / "linker" / "ld.lld"
    if host_tag().startswith("macos-"):
        elf_linker.write_text("""#!/bin/sh
set -eu
if command -v brew >/dev/null 2>&1; then
    linker="$(brew --prefix lld@21)/bin/ld.lld"
    if [ -x "$linker" ]; then exec "$linker" "$@"; fi
fi
echo "Install lld@21 for freestanding ELF linking or set KINAL_LINKER_LLD." >&2
exit 127
""", encoding="utf-8", newline="\n")
        elf_linker.chmod(0o755)
    else:
        source = llvm_bin_dir(llvm_dir) / "ld.lld"
        if not source.is_file():
            raise SystemExit(f"LLVM linker was not found: {source}")
        shutil.copy2(source, elf_linker)


def install_llvm_tool(source: Path, directory: Path) -> None:
    target = directory / source.name
    if not host_tag().startswith("macos-"):
        shutil.copy2(source, target)
        return
    # Homebrew's Mach-O utilities resolve @rpath/libLLVM.dylib relative
    # to their own bin directory. Keep running them inside the installed keg.
    target.write_text(f"""#!/bin/sh
set -eu
if [ -n "${{KINAL_LLVM_BIN:-}}" ]; then
    exec "$KINAL_LLVM_BIN/{source.name}" "$@"
fi
if [ -n "${{KINAL_CLANG:-}}" ]; then
    tool="$(dirname "$KINAL_CLANG")/{source.name}"
    if [ -x "$tool" ]; then exec "$tool" "$@"; fi
fi
if command -v brew >/dev/null 2>&1; then
    tool="$(brew --prefix llvm@21)/bin/{source.name}"
    if [ -x "$tool" ]; then exec "$tool" "$@"; fi
fi
echo "Install LLVM 21 or set KINAL_LLVM_BIN to the directory containing {source.name}." >&2
exit 127
""", encoding="utf-8", newline="\n")
    target.chmod(0o755)


def package_selfhost_toolchain(stage0: Path, stage1: Path) -> None:
    stage0_root = stage0.parent
    stage1_root = stage1.parent
    shutil.copy2(ROOT / "VERSION", stage1_root / "VERSION")
    bridge_dir = selfhost_bridge_object().parent
    shutil.copytree(bridge_dir, stage1_root / "bridge", dirs_exist_ok=True)
    for stale in (
        stage1_root / "runtime-src",
        stage1_root / "stdlib-src",
        stage1_root / "stdlib-cache",
    ):
        if stale.exists():
            shutil.rmtree(stale)
    stdpkg_source = stage0_root / "stdpkg"
    stdpkg_target = stage1_root / "stdpkg"
    if stdpkg_target.exists():
        shutil.rmtree(stdpkg_target)
    shutil.copytree(stdpkg_source, stdpkg_target)
    for source_dir in stdpkg_target.glob("*/*/src"):
        if source_dir.is_dir():
            shutil.rmtree(source_dir)

    # The self-hosted seed may already contain Homebrew tools with mode
    # 0555. Install each tool once, preferring the LLVM used by the bridge.
    llvm_bin = llvm_bin_dir(detect_llvm_dir())
    names = ("llvm-ar", "llvm-lib", "lld-link", "ld64.lld", "llvm-strip", "llvm-profdata")
    candidates = (llvm_bin / exe_name(name) for name in names)
    tools = [tool for tool in candidates if tool.is_file()]
    generated = [exe_name("clang"), *(tool.name for tool in tools)]
    if not is_windows():
        generated.append("ld.lld")
    linker_source = stage0_root / "linker"
    linker_target = stage1_root / "linker"
    if linker_target.exists():
        if (linker_target.resolve() != stage1_root.resolve() / "linker"
                or linker_source.resolve().is_relative_to(linker_target.resolve())):
            raise SystemExit("Unsafe bootstrap linker directory")
        shutil.rmtree(linker_target)
    if linker_source.is_dir():
        shutil.copytree(linker_source, linker_target, ignore=shutil.ignore_patterns(*generated))
    linker_target.mkdir(parents=True, exist_ok=True)
    write_selfhost_clang_wrapper(stage1_root)
    for tool in tools:
        install_llvm_tool(tool, linker_target)

    # PIC shared artifacts and explicitly requested cross-target builds need
    # the platform ABI source/headers as well as prebuilt host leaves. Runtime
    # policy still comes from the Kinal package, and the VM is built by stage1.
    runtime_source = stage0_root / "runtime"
    if runtime_source.is_dir():
        shutil.copytree(runtime_source, stage1_root / "runtime", dirs_exist_ok=True)
    runtime_target = stage1_root / "runtime" / host_tag()
    if is_windows():
        # PGO instrumentation must use compiler-rt from the same LLVM as clang.
        root = llvm_bin.parent / "lib" / "clang"
        for runtime in root.glob("*/lib/windows/clang_rt.profile-*.lib"):
            runtime_target.mkdir(parents=True, exist_ok=True)
            shutil.copy2(runtime, runtime_target / runtime.name)
    required_runtime = (
        (
            "kn_runtime.obj",
            "kn_math.obj",
            "kernel32.lib",
            "user32.lib",
            "gdi32.lib",
            "oldnames.lib",
            "msvcrt.lib",
            "vcruntime.lib",
            "ucrt.lib",
        )
        if is_windows()
        else ("kn_runtime.o", "kn_math.o")
    )
    for name in required_runtime:
        source = runtime_target / name
        if not source.is_file():
            raise SystemExit(f"Selfhost toolchain input is missing: {source}")

    if is_windows():
        llvm_import = stage0_root / "llvm" / "lib" / "LLVM-C.lib"
        llvm_target = stage1_root / "llvm" / "lib"
        llvm_target.mkdir(parents=True, exist_ok=True)
        shutil.copy2(llvm_import, llvm_target / llvm_import.name)


def freeze_selfhost_stage0_bundle(bundle_dir: Path) -> Path:
    bundle = bundle_dir.expanduser().resolve()
    compiler = bundle / exe_name("kinal")
    required = [
        compiler,
        bundle / "llvm" / "lib",
        bundle / "runtime",
        bundle / "stdpkg",
    ]
    # Windows release bundles carry lld-link. POSIX bundles may omit the linker:
    # packaging adds clang plus Linux lld, while macOS uses Xcode's system ld.
    if is_windows():
        required.append(bundle / "linker")
    missing = [path for path in required if not path.exists()]
    if missing:
        details = "\n".join(f"  - {path}" for path in missing)
        raise SystemExit(f"Selfhost stage0 bundle is incomplete:\n{details}")

    stage0_dir = selfhost_stage0_dir()
    # An explicitly supplied bundle may already be the frozen stage0 directory
    # (for example when repeating a local convergence check).  Deleting the
    # destination before copytree would also delete the source in that case.
    if os.path.normcase(str(bundle)) == os.path.normcase(str(stage0_dir.resolve())):
        sync_selfhost_stdlib_native_assets(compiler)
        return compiler
    destination = stage0_dir.resolve()
    if bundle.is_relative_to(destination) or destination.is_relative_to(bundle):
        raise SystemExit(
            f"Selfhost stage0 source and destination overlap: {bundle} -> {destination}"
        )
    if stage0_dir.exists():
        shutil.rmtree(stage0_dir)
    shutil.copytree(bundle, stage0_dir)
    frozen = selfhost_stage0_exe()
    sync_selfhost_stdlib_native_assets(frozen)
    return frozen


def refresh_selfhost_stage0_runtime(stage0: Path) -> None:
    """Build the runtime ABI expected by the current Kinal selfhost sources.

    A published stage0 compiler can predate native leaf symbols used by the
    current Kinal runtime package.  Keep the released compiler executable, but
    replace its adjacent host runtime objects with objects built from this
    checkout.  Runtime policy remains in Kinal; the C object supplies only the
    startup/platform ABI and legacy symbols required while stage0 is frozen.
    """
    llvm_dir = detect_llvm_dir()
    build_runtime_for_host(stage0.parent / "runtime", llvm_bin_dir(llvm_dir))


def refresh_selfhost_stage0_stdpkg(stage0: Path) -> None:
    """Repack current Kinal stdlib sources for a frozen stage0 compiler.

    Published stage0 executables remain the bootstrap authority, while the
    versioned .klib payload must match the current selfhost/runtime sources.
    Release bundles intentionally contain no loose stdlib source tree.
    """
    # The cJSON bridge and IO.Json declarations form a single numeric ABI.
    build_cjson_for_available_targets(llvm_bin_dir(detect_llvm_dir()))
    build_official_stdpkg_klibs(stage0)
    target = stage0.parent / "stdpkg"
    if target.exists():
        shutil.rmtree(target)
    shutil.copytree(ROOT / "libs" / "std", target)
    for source_dir in target.glob("*/*/src"):
        if source_dir.is_dir():
            shutil.rmtree(source_dir)
    create_kinalvm_stdpkg(stage0, target, include_sources=False)


def prepare_selfhost_stage0(*, clean_first: bool, cmd_dist, bundle_dir: Path | None = None) -> Path:
    if bundle_dir is not None:
        stage0 = freeze_selfhost_stage0_bundle(bundle_dir)
        refresh_selfhost_stage0_runtime(stage0)
        refresh_selfhost_stage0_stdpkg(stage0)
        return stage0

    # Selfhosting is a compiler correctness boundary. Rebuild before freezing so
    # stage0 never carries stale runtime/compiler objects from an older bundle.
    cmd_dist(type("Args", (), {"clean": clean_first})())
    # A running Windows compiler can keep the stable release directory locked;
    # cmd_dist then publishes the fresh bundle as *.next. Always freeze the
    # newest available compiler bundle, otherwise bootstrap silently uses stale
    # stage0 code after a successful rebuild.
    candidates = [release_dir(), release_fallback_dir()]
    available = [path for path in candidates if (path / exe_name("kinal")).is_file()]
    if not available:
        raise SystemExit("No release compiler bundle is available for selfhost stage0.")
    bundle = max(available, key=lambda path: (path / exe_name("kinal")).stat().st_mtime_ns)
    stage0 = freeze_selfhost_stage0_bundle(bundle)
    refresh_selfhost_stage0_runtime(stage0)
    refresh_selfhost_stage0_stdpkg(stage0)
    return stage0


def build_selfhost_vm_runner(compiler: Path) -> Path:
    """Build the matching KinalVM with the newly built selfhost compiler.

    Published bootstrap bundles may contain older bytecode ABIs. Never copy an
    arbitrary frozen VM into a stage that emits the current format, and never
    invoke the C compiler as a callback for this runner build.
    """
    generate_kinalvm_build_info()
    runner = compiler.parent / exe_name("kinalvm")
    command = [compiler, "build", "--project", kinalvm_host_project(), "-o", runner]
    if host_tag() == "win-x64":
        command.append("--lto=thin")
    run(command)
    return runner


def sync_stage0_bridges(stage0: Path, llvm_object: Path, runtime_object: Path) -> None:
    """Refresh the host bridge in the private bootstrap SDK, never the installed SDK."""
    if stage0.resolve().parent != selfhost_stage0_dir().resolve():
        raise SystemExit(f"Expected the frozen bootstrap compiler, got {stage0}")
    # Released Kinal linkers deduplicate --link-file by basename and inject
    # the objects beside the seed. Both paths must implement the current ABI.
    bridge_dir = stage0.parent / "bridge"
    bridge_dir.mkdir(exist_ok=True)
    for obj in (llvm_object, runtime_object):
        shutil.copy2(obj, bridge_dir / obj.name)


def build_selfhost_stage1(stage0: Path) -> Path:
    generate_selfhost_build_info()
    bridge_llvm = build_selfhost_bridge()
    bridge_runtime = bridge_llvm.with_name("kn_selfhost_runtime.o")
    sync_stage0_bridges(stage0, bridge_llvm, bridge_runtime)
    stage1 = selfhost_stage1_exe()
    stage1.parent.mkdir(parents=True, exist_ok=True)
    command: list[str | Path] = [
        stage0,
        "build",
        "--project",
        SELFHOST_APP_DIR,
        "--profile",
        "stage1",
        "-o",
        stage1,
        "--lib-dir",
        stage0.parent / "llvm" / "lib",
        "--lib",
        "LLVM-C" if is_windows() else "LLVM",
        "--link-file",
        bridge_llvm,
        "--link-file",
        bridge_runtime,
    ]
    if is_windows():
        command.extend(["--link-arg", "/stack:16777216", "--link-file", build_selfhost_icon()])
    elif host_tag().startswith("macos-"):
        command.extend(
            [
                "--link-arg",
                "-rpath",
                "--link-arg",
                "@loader_path/llvm/lib",
            ]
        )
    else:
        command.extend(
            [
                "--link-arg",
                "-rpath",
                "--link-arg",
                r"\$ORIGIN/llvm/lib",
            ]
        )
    run(command)
    copy_selfhost_llvm_runtime(stage0, stage1)
    package_selfhost_toolchain(stage0, stage1)
    build_selfhost_vm_runner(stage1)
    return stage1


def run_selfhost_tests(stage0: Path, stage1: Path) -> Path:
    out_dir = selfhost_test_dir()
    out_dir.mkdir(parents=True, exist_ok=True)
    run(
        [
            sys.executable,
            str(ROOT / "tests" / "selfhost" / "run_selfhost_tests.py"),
            "--stage0",
            str(stage0),
            "--compiler",
            str(stage1),
            "--root",
            str(ROOT),
            "--out-dir",
            str(out_dir),
        ]
    )
    return out_dir


def run_selfhost_bootstrap(*, target: float, max_stage: int, bootstrap_backend: str, metric_backend: str, clean: bool) -> None:
    cmd = [
        sys.executable,
        str(ROOT / "tests" / "selfhost" / "run_bootstrap.py"),
        "--target",
        str(target),
        "--max-stage",
        str(max_stage),
        "--bootstrap-backend",
        bootstrap_backend,
        "--metric-backend",
        metric_backend,
    ]
    if clean:
        cmd.append("--clean")
    run(cmd)
