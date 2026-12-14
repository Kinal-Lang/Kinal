"""Compare + and [f] with the same inputs, loop bodies and checked output."""
import argparse
import json
from pathlib import Path
import random
from statistics import median
import subprocess


CASES = (
    ('"temp_" + [string](42)', '[f]"temp_{42}"'),
    ('a + b', '[f]"{a}{b}"'),
    ('"Hello " + a', '[f]"Hello {a}"'),
    ('"Expected " + a + ", got " + b', '[f]"Expected {a}, got {b}"'),
    ('"temp_" + [string](n)', '[f]"temp_{n}"'),
    ('"Hello " + a + ", age=" + [string](n)', '[f]"Hello {a}, age={n}"'),
    ('a + "." + b', '[f]"{a}.{b}"'),
    ('"temp_" + n', '[f]"temp_{n}"'),
)


def source():
    # Generate a separate hot loop for each expression. No dispatch inside the timer loop.
    functions = []
    loops = []
    for index, expression in enumerate(e for pair in CASES for e in pair):
        functions.append(f"Function string Text{index}(string a, string b, int n) {{ Return {expression}; }}")
        loops.append(f"""    If (mode == {index})
    {{
        For (int i = 0; i < count; i++)
        {{
            string result = Text{index}(a,b,i);
            int size = result.Length();
            check = (check + [int](result[i % size]) + size) & 2147483647;
        }}
    }}""")
    return """Unit PerfCompare;
Get IO.Console;
Get IO.Time;
""" + "\n".join(functions) + """

Static Function int Main()
{
    int mode = [int](IO.Console.ReadLine());
    int count = [int](IO.Console.ReadLine());
    string a = IO.Console.ReadLine();
    string b = IO.Console.ReadLine();
    int check = 0;
    int start = IO.Time.GetNanoTick();
""" + "\n".join(loops) + """
    int elapsed = IO.Time.GetNanoTick() - start;
    IO.Console.PrintLine(check,elapsed);
    Return 0;
}
"""


def checksums(count):
    values = [0] * len(CASES)
    for i in range(count):
        expected = ("temp_42", "KinalCompiler", "Hello Kinal", "Expected Kinal, got Compiler",
                    f"temp_{i}", f"Hello Kinal, age={i}", "Kinal.Compiler", f"temp_{i}")
        for j, text in enumerate(expected):
            values[j] = (values[j] + len(text) + ord(text[i % len(text)])) & 0x7fffffff
    return values


def measure(sdk, out):
    out.mkdir(parents=True, exist_ok=True)
    compiler = sdk / "kinal.exe"
    vm = sdk / "kinalvm.exe"

    def run(*command, stdin=""):
        result = subprocess.run(command, cwd=out, input=stdin, stdout=subprocess.PIPE,
                                encoding="utf-8", timeout=60, check=True)
        return result.stdout.strip()

    (out / "probe.kn").write_bytes(source().replace("\n", "\r\n").encode())
    flags = ("build", "--no-module-discovery", "probe.kn")
    run(compiler, *flags, "-O3", "--lto=full", "-o", "probe.exe")
    run(compiler, *flags, "--emit", "ir", "-o", "probe.ll")
    run(compiler, "vm", *flags, "-o", "probe.knc")
    (out / "probe.dis").write_text(run(vm, "--disasm", "probe.knc"), encoding="utf-8")

    rng = random.Random(131)
    results = {}
    for backend, command, n in (("native", [out / "probe.exe"], 64000), ("vm", [vm, "probe.knc"], 12000)):
        refs = checksums(n)
        if backend == "native":
            refs[0] = sum(7 + ord("temp_42"[i % 7]) for i in range(n * 16))
        times = [[] for _ in range(2 * len(CASES))]
        for cycle in range(-1, 10):
            cases = list(range(len(CASES)))
            rng.shuffle(cases)
            for case in cases:
                count = n * 16 if backend == "native" and case == 0 else n
                for variant in ((0, 1) if (cycle + case) % 2 == 0 else (1, 0)):
                    mode = 2 * case + variant
                    output = run(*command, stdin=f"{mode}\n{count}\nKinal\nCompiler\n")
                    check, ns = map(int, output.split())
                    if check != refs[case] or ns <= 0:
                        raise ValueError((backend, mode, check, refs[case], ns))
                    if cycle >= 0:
                        times[mode].append(ns / count)
        results[backend] = times
        for i, (_, fmt) in enumerate(CASES):
            plus, interpolation = map(median, times[2*i:2*i+2])
            print(f"{backend:6} {fmt:32} {plus:8.2f} {interpolation:8.2f} ns/op {interpolation/plus-1:+.1%}")
    (out / "times.json").write_text(json.dumps(results, indent=2), encoding="utf-8")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("sdk", type=Path)
    parser.add_argument("out", type=Path)
    args = parser.parse_args()
    measure(args.sdk.resolve(), args.out.resolve())
