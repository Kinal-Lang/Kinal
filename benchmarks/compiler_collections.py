"""Compare real ParseCursor storage choices on the selfhost compiler project."""
import argparse
import hashlib
import json
from pathlib import Path
import random
import re
import shutil
import statistics
import subprocess
import tempfile
import time


ROOT = Path(__file__).resolve().parents[1]
APP = ROOT / "apps/kinal-selfhost"
PROJECT = APP / "kinal.knproj"
PARSER = Path("src/IO/Kinal/Compiler/Syntax/Parser.kn")
KINDS = ("list", "List<Token>", "Token[]")


def variant(text, kind):
    # Lexing and specialization produce List<Token>. Count the cost of
    # materializing the cursor's chosen representation for each source.
    if kind == "List<Token>":
        return text
    if kind == "Token[]":
        init, access = "tokens.ToArray()", "cursor.Tokens[index]"
    elif kind == "list":
        init = ("list.Create();\n"
                "        For (int i = 0; i < tokens.Count(); i++) This.Tokens.Add(tokens[i])")
        access = "[Token](cursor.Tokens.Fetch(index))"
    else:
        raise ValueError(f"Unknown cursor storage {kind}")
    # The shared angle matcher still takes the original typed list.
    for old, new in [
        ("Public List<Token> Tokens;\n    Public list AddressedNames;",
         f"Public {kind} Tokens;\n    Public List<Token> Original;\n    Public list AddressedNames;"),
        ("This.Tokens = tokens;\n        This.TokenCount",
         f"This.Original = tokens;\n        This.Tokens = {init};\n        This.TokenCount"),
        ("cursor.Tokens, cursor.Position, TokenKind.Less", "cursor.Original, cursor.Position, TokenKind.Less"),
        ("cursor.Tokens, index, TokenKind.Less", "cursor.Original, index, TokenKind.Less"),
        ("Return cursor.Tokens[index];", f"Return {access};"),
    ]:
        if text.count(old) != 1:
            raise ValueError(f"ParseCursor has changed, expected one {old!r}")
        text = text.replace(old, new, 1)
    return text


def run(*args):
    start = time.perf_counter()
    result = subprocess.run(args, cwd=ROOT, stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                            text=True, encoding="utf-8", errors="replace", timeout=240)
    elapsed = (time.perf_counter() - start) * 1000
    if result.returncode:
        raise RuntimeError(f"{args}\n{result.stdout[:3000]}")
    return result.stdout, elapsed


def compare(compiler, out, samples, work):
    sdk = work / "sdk"
    sdk.mkdir()
    for name in ("bridge", "linker", "llvm", "locales", "runtime", "stdpkg"):
        source = compiler.parent / name
        if source.is_dir():
            shutil.copytree(source, sdk / name)
    for source in compiler.parent.glob("*.dll"):
        shutil.copy2(source, sdk)
    project = work / "compiler"
    shutil.copytree(APP / "src", project / "src")
    shutil.copy2(PROJECT, project)
    parser = (APP / PARSER).read_text(encoding="utf-8")
    tools = {}
    reference = None
    for i, kind in enumerate(KINDS):
        (project / PARSER).write_text(variant(parser, kind), encoding="utf-8")
        for level in ("O1", "O2", "O3"):
            exe = sdk / f"cursor-{i}-{level}{compiler.suffix}"
            print("building", kind, level, flush=True)
            run(compiler, "build", "--project", project / PROJECT.name, "--profile",
                "stage1", "-" + level, "-o", exe)
            # Verify that every compiler sees the same symbols in the unchanged sources.
            symbols, _ = run(exe, "symbols", PROJECT, "stage1")
            digest = hashlib.sha256(symbols.encode()).hexdigest()
            if not symbols.strip() or (reference and digest != reference):
                raise ValueError(f"symbol mismatch for {kind} {level}")
            reference = digest
            tools[kind, level] = exe
    records = []
    order = list(tools)
    rng = random.Random(1214)
    for trial in range(samples + 1):
        rng.shuffle(order)
        for kind, level in order:
            profile, elapsed = run(tools[kind, level], "build", "--project", PROJECT,
                                   "--profile", "stage1", "--emit", "check", "--time",
                                   "-o", work / "sample.kcheck")
            values = {k: int(v) for k, v in re.findall(r"\[Profile\] (\w+): (\d+) ms", profile)}
            if not {"parse", "sema", "total"} <= values.keys():
                raise ValueError(profile[:500])
            if trial:
                records.append(dict(kind=kind, level=level, trial=trial, wall_ms=elapsed, **values))
        print("round", trial, flush=True)
    out.write_text(json.dumps(dict(compiler_sha256=hashlib.sha256(compiler.read_bytes()).hexdigest(),
                                   symbols_sha256=reference, samples_ms=records), indent=2) + "\n",
                   encoding="utf-8")
    print("level storage parse_ms sema_ms total_ms wall_ms")
    for kind, level in sorted(tools, key=lambda key: key[1]):
        rows = [r for r in records if (r["kind"], r["level"]) == (kind, level)]
        print(level, kind, *(round(statistics.median(r[k] for r in rows), 1)
                             for k in ("parse", "sema", "total", "wall_ms")))


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("--compiler", type=Path, required=True, help="compiler in a complete SDK")
    cli.add_argument("--out", type=Path, required=True, help="raw JSON file in a scratch directory")
    cli.add_argument("--samples", type=int, default=5)
    args = cli.parse_args()
    if args.samples < 1:
        cli.error("--samples must be positive")
    args.out.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=args.out.parent) as scratch:
        compare(args.compiler.resolve(), args.out, args.samples, Path(scratch).resolve())
