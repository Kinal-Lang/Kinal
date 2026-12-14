"""Exercise optimization through real LLVM IR, object generation and execution."""
from pathlib import Path
import os
import platform
import shutil
import subprocess


def check_native_optimization(compiler: Path, out: Path, *, pgo: bool = False):
    compiler, out = compiler.resolve(), out.resolve()
    out.mkdir(parents=True, exist_ok=True)
    source = out / "Main.kn"
    source.write_text("""Unit Test.Optimization;
Get IO.Console;
Function f64 Calc(f64 x, f64 y) { Return x * y + x; }
Static Function int Main() { IO.Console.PrintLine([int](Calc(3.0, 4.0))); Return 0; }
""", encoding="utf-8")
    exe = out / ("optimized.exe" if os.name == "nt" else "optimized")
    manifest = out / "kinal.knproj"
    checks = 0

    def invoke(*args, fail=False, env=None):
        nonlocal checks
        result = subprocess.run(list(map(str, args)), cwd=out, capture_output=True,
                                env=env, timeout=120, text=True, errors="replace")
        log = result.stdout + result.stderr
        if (result.returncode != 0) != fail:
            raise AssertionError((args, result.returncode, log[:2000]))
        checks += 1
        return log

    def build(*args, **kw):
        return invoke(compiler, "build", source, "--no-module-discovery", *args, **kw)

    def execute(env=None):
        assert invoke(exe, env=env).strip() == "15"

    def project(options):
        manifest.write_text("""Project Test {
    DefaultProfile = "Release";
    SourceSet "app" { Roots = ["."]; Include = ["Main.kn"]; }
    Profile "Release" {
        Source { Entry = "Main.kn"; Sets = ["app"]; Mode = ReachableUnits; }
        Build { Backend = Native; """ + options + """ }
    }
}
""", encoding="utf-8")

    for level in ("0", "1", "2", "3", "s", "z"):
        build("-O" + level, "-o", exe)
        execute()
    for mode in ("thin", "full"):
        build("-O0", "--lto=" + mode, "-o", exe)
        execute()
    assert invoke(compiler, "run", source, "--no-module-discovery", "-O1", "--cpu=native").strip() == "15"
    ir = out / "probe.ll"
    build("-O0", "--emit", "ir", "-o", ir)
    assert "fmul fast" not in ir.read_text()
    build("-O0", "--fast-math", "--cpu=native", "--emit", "ir", "-o", ir)
    text = ir.read_text()
    assert "fmul fast" in text, [line for line in text.splitlines() if "fmul" in line][:4]
    assert '"target-cpu"="' in text, [line for line in text.splitlines() if "attributes #" in line][:4]
    arch = platform.machine().lower()
    if arch in ("amd64", "x86_64", "aarch64", "arm64"):
        model = "znver4" if arch in ("amd64", "x86_64") else "cortex-a76"
        build("-O2", "--cpu=" + model, "--emit", "ir", "-o", ir)
        assert f'"target-cpu"="{model}"' in ir.read_text()
    # Generated IR must be reproducible across output locations. Compare
    # the actual bytes, including line endings and the leading comments.
    relocated = out / "other output" / "second.ll"
    relocated.parent.mkdir(exist_ok=True)
    for output in (ir, relocated):
        build("-O2", "--emit", "ir", "-o", output)
    assert ir.read_bytes() == relocated.read_bytes()
    assert b'source_filename = "kinal.selfhost.output"' in ir.read_bytes()
    assert b".backend.ll" not in ir.read_bytes()
    build("-O1", "--emit", "asm", "-o", out / "probe.s")
    build("-Os", "--emit", "obj", "-o", out / "probe.o")
    assert (out / "probe.s").stat().st_size and (out / "probe.o").stat().st_size
    invoke(compiler, "build", "-O2", out / "probe.o", "-o", exe, fail=True)
    invoke(compiler, "build", "--fast-math", ir, "-o", exe, fail=True)
    project('Optimization = O2; LTO = Thin; CPU = "generic"; FastMath = true; Strip = true; OptReport = true;')
    report = Path(str(exe) + ".opt.yaml")
    report.unlink(missing_ok=True)
    invoke(compiler, "build", "--project", manifest, "-o", exe)
    execute()
    assert report.is_file() and report.stat().st_size > 0
    report.unlink()
    invoke(compiler, "build", "--project", manifest, "-O0", "--no-strip", "--lto=off",
           "--no-fast-math", "--no-opt-report", "--emit", "ir", "-o", ir)
    assert "fmul fast" not in ir.read_text() and not Path(str(ir) + ".opt.yaml").exists()
    for args in (["-O9"], ["--cpu="], ["--cpu=nowhere-invalid"], ["--pgo-use=missing.profdata"],
                 ["--pgo-generate", "--pgo-use=missing.profdata"], ["--pgo-generate", "-O0"],
                 ["--cpu=native", "--target", "bare64"]):
        build(*args, "-o", exe, fail=True)
    for field in ("Optimization = O7;", "LTO = Weird;", "PgoGenerate = true; PgoUse = \"a\";"):
        project(field)
        invoke(compiler, "build", "--project", manifest, "-o", exe, fail=True)
    invoke(compiler, "vm", "build", source, "-O2", fail=True)
    project("Optimization = O2;")
    manifest.write_text(manifest.read_text().replace("Backend = Native", "Backend = VM"), encoding="utf-8")
    invoke(compiler, "vm", "build", "--project", manifest, fail=True)
    if pgo:
        raw, merged = out / "test run.profraw", out / "test run.profdata"
        tool = "llvm-profdata" + (".exe" if os.name == "nt" else "")
        profdata = compiler.parent / "linker" / tool
        if not profdata.is_file():
            profdata = shutil.which(tool) or tool
        raw.unlink(missing_ok=True)
        project("Optimization = O2; PgoGenerate = true;")
        invoke(compiler, "build", "--project", manifest, "-o", exe)
        execute(dict(os.environ, LLVM_PROFILE_FILE=str(raw)))
        assert raw.stat().st_size
        invoke(profdata, "merge", raw, "-o", merged)
        assert merged.stat().st_size
        project('Optimization = O2; PgoUse = "test run.profdata";')
        invoke(compiler, "build", "--project", manifest, "-o", exe)
        execute()
        build("-O2", "--pgo-use", merged, "--lto=thin", "-o", exe)
        execute()
    return {"name": "native_optimization", "ok": True, "checks": checks, "pgo": pgo}


if __name__ == "__main__":
    import argparse
    parser = argparse.ArgumentParser()
    parser.add_argument("compiler", type=Path)
    parser.add_argument("out", type=Path)
    parser.add_argument("--pgo", action="store_true")
    print(check_native_optimization(**vars(parser.parse_args())))
