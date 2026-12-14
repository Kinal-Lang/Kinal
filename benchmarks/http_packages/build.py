"""Build the same Kinal programs twice, selecting package versions with exact pins."""

import argparse
import json
import os
import platform
import shutil
import subprocess
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]


def build(compiler, out, system_linker, prebuilt_peer):
    out.mkdir(parents=True, exist_ok=True)
    sdk = compiler.parent
    overlay = out / "std"
    versions = ("1.0.0", "2.0.0")
    packages = {"Client": "IO.Request", "Server": "IO.Web"}
    for name in packages.values():
        source = ROOT / "libs/std" / name / versions[1]
        dest = overlay / name / versions[1]
        shutil.copytree(source / "src", dest / "src", dirs_exist_ok=True)
        shutil.copy2(source / "package.knpkg.json", dest)
    subprocess.run(
        [sys.executable, ROOT / "infra/scripts/x/native_http.py", "--std", overlay],
        check=True,
    )
    for name in packages.values():
        dest = overlay / name / versions[1]
        (dest / "lib").mkdir(exist_ok=True)
        subprocess.run(
            [
                compiler,
                "pkg",
                "build",
                "--manifest",
                dest / "package.knpkg.json",
                "-o",
                dest / "lib" / (name + ".klib"),
            ],
            check=True,
        )
    for base, name in packages.items():
        for version in versions:
            path = out / (base + "-" + version)
            path.mkdir(exist_ok=True)
            src = base + ".kn"
            shutil.copy2(HERE / src, path / src)
            manifest = path / "kinal.knproj"
            manifest.write_text(
                f"""Project Benchmark
{{
    Packages {{ Pins = ["{name}@{version}"]; }}
    SourceSet "bench" {{ Roots = ["."]; Include = ["{src}"]; }}
    Profile "native" {{
        Source {{ Entry = "{src}"; Sets = ["bench"]; }}
        Build {{ Backend = Native; Environment = Hosted; }}
    }}
}}
""",
                encoding="utf-8",
            )
            exe = path / ("bench.exe" if os.name == "nt" else "bench")
            cmd = [compiler, "build", "--project", manifest, "--profile", "native"]
            pkgdir = sdk / "stdpkg" if version == versions[0] else overlay
            if version == versions[1]:
                cmd += ["--stdpkg-root", overlay]
            if system_linker:
                if not sys.platform.startswith("linux"):
                    raise ValueError("--system-linker requires Linux")
                obj = path / "bench.o"
                subprocess.run([*cmd, "--emit", "obj", "-o", obj], check=True)
                target = (
                    "linux-" + {"x86_64": "x64", "aarch64": "arm64"}[platform.machine()]
                )
                runtime = sdk / "runtime" / target
                objects = sorted(
                    (pkgdir / name / version / "native" / target).glob("*.o")
                )
                if not objects:
                    raise RuntimeError(f"missing native objects for {name} {version}")
                if base == "Client":
                    objects += sorted(
                        (sdk / "stdpkg/IO.Json").glob(f"*/native/{target}/*.o")
                    )
                subprocess.run(
                    [
                        "cc",
                        "-no-pie",
                        "-o",
                        exe,
                        obj,
                        runtime / "kn_runtime.o",
                        runtime / "kn_math.o",
                        *objects,
                        "-pthread",
                        "-ldl",
                        "-lm",
                    ],
                    check=True,
                )
            else:
                subprocess.run([*cmd, "-o", exe], check=True)
    peer = out / ("peer.exe" if os.name == "nt" else "peer")
    if prebuilt_peer:
        shutil.copy2(prebuilt_peer, peer)
        peer.chmod(0o755)
    else:
        clock = "clock_windows.go" if os.name == "nt" else "clock_linux.go"
        subprocess.run(
            ["go", "build", "-o", peer, HERE / "peer.go", HERE / clock], check=True
        )
    (out / "build.json").write_text(
        json.dumps(
            {
                "compiler": str(compiler),
                "version": (sdk / "VERSION").read_text().splitlines(),
                "system_linker": system_linker,
            },
            indent=2,
        ),
        encoding="utf-8",
    )


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("compiler", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--system-linker", action="store_true")
    parser.add_argument(
        "--prebuilt-peer", type=Path, help="Go peer cross-compiled for this host"
    )
    args = parser.parse_args()
    build(
        args.compiler.resolve(),
        args.out.resolve(),
        args.system_linker,
        args.prebuilt_peer,
    )
