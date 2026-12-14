"""Check marker lowering before LLVM optimizations can conceal runtime work."""
import argparse
from pathlib import Path
import re
import subprocess


SOURCE = r'''Unit MarkerCheck;
Const string GlobalText = "abc";
Function int Count() { Return [chars][raw]"a\n雪".Length(); }
Function char Item() { Return [c]"abc".Index(1); }
Function char Read(int i) { Var a = [c]"abc"; Return a[i]; }
Function char[] Fresh() { Return [c]"abc"; }
Function char[] Format() { Const int n = 2; Return [f][c]"v{n * 3 + 1}"; }
Function char[] Joined() { Const string t = "ab" + "c"; Return t.ToChars(); }
Function char[] Dynamic(string text) { Return text.ToChars(); }
Function string Pair(string a, string b) { Return a + b; }
Function string Leading(string a, string b) { Return [f]"{a}{b}"; }
Function string Message(string a, string b) { Return "got " + a + "." + b; }
Function string Mixed(string a, int i) { Return [f]"{a}.{i}"; }
Function string Number(int i) { Return "temp_" + [string](i); }
Function string Loop(int count)
{
    string result = "";
    string snapshot = "";
    For (int i = 0; i < count; i++)
    {
        result = result + "." + [string](i);
        If (i == 1) snapshot = result;
    }
    Return snapshot + "/" + result;
}
int Sequence;
Function int Mark()
{
    Sequence = Sequence + 1;
    Return Sequence;
}
Function int Current() { Return GlobalText.Length(); }
Static Unsafe Function int Main()
{
    If (Count() != 6 || Item() != 'b' || Read(2) != 'c') Return 1;
    Var a = Fresh();
    a[0] = 'x';
    If (Fresh()[0] != 'a' || Format()[1] != '7' || Joined()[1] != 'b') Return 2;
    If (Dynamic("ok")[1] != 'k') Return 3;
    If (Pair("a", "b") != "ab" || Leading("a", "b") != "ab") Return 6;
    If (Message("a", "b") != "got a.b" || Mixed("a", -12) != "a.-12") Return 7;
    If (Number(0) != "temp_0") Return 8;
    If (Loop(4) != ".0.1/.0.1.2.3") Return 9;
    // Preserve numeric prefix reduction, nested grouping, and evaluation order.
    string ordered = Mark() + Mark() + ":" + Mark() + ":" + (Mark() + Mark());
    If (ordered != "3:3:9" || Sequence != 5) Return 10;
    string* address = &GlobalText;
    *address = "hello";
    If (Current() != 5) Return 4;
    Var writable = [c]"abc";
    char* p = &writable[0];
    *p = 'z';
    Return writable[0] == 'z' ? 0 : 5;
}
'''


def check_string_constants(compiler: Path, vm: Path, out: Path) -> dict:
    out.mkdir(parents=True, exist_ok=True)
    source = out / "markers.kn"
    source.write_text(SOURCE, encoding="utf-8")

    def run(*args):
        result = subprocess.run(args, cwd=out, capture_output=True, encoding="utf-8",
                                errors="replace", timeout=120)
        assert not result.returncode, (args, result.returncode, result.stdout, result.stderr)
        return result.stdout

    build = ("build", "--no-module-discovery", source)
    ir = out / "markers.ll"
    run(compiler, *build, "--emit", "ir", "-o", ir)
    definitions = ir.read_text(encoding="utf-8")

    def native(name):
        match = re.search(r"^define [^\n]*@__kn_sh_MarkerCheck_" + name + r"_\d+\(.*?^}",
                          definitions, re.M | re.S)
        assert match, name
        return match[0]

    for name in ("Count", "Item", "Read", "Fresh", "Format", "Joined"):
        assert "Runtime_StringToChars" not in native(name), name
    for name in ("Count", "Item", "Read"):
        assert "array_memory" not in native(name) and "Runtime_StringLength" not in native(name), name
    assert "ret i64 6" in native("Count") and "ret i8 98" in native("Item")
    assert "char_bytes" in native("Read") and "GarbageCollector_Allocate" in native("Fresh")
    assert "Runtime_StringToChars" in native("Dynamic")
    for name in ("Pair", "Leading"):
        assert native(name).count("Runtime_StringConcat") == 1, name
    for name in ("Message", "Mixed", "Number"):
        body = native(name)
        assert body.count("Runtime_AllocateText") == 1 and "Runtime_StringConcat" not in body, body
        assert "Int64ToString" not in body and "IntToString" not in body, body
    assert "Runtime_StringAppendLocal" in native("Loop")
    binary = out / ("markers" + compiler.suffix)
    run(compiler, *build, "-o", binary)
    run(binary)

    # Keep the pointer check native. The scalar and array probes share the same source.
    source.write_text(SOURCE.split("    string* address")[0] + "    Return 0;\n}\n", encoding="utf-8")
    image = out / "markers.knc"
    run(compiler, "vm", *build, "-o", image)
    run(vm, image)
    disasm = run(vm, "--disasm", image)
    functions = {chunk.split()[1]: chunk for chunk in disasm.split(".function #")[1:]}
    for name in ("Fresh", "Format", "Joined"):
        body = functions["MarkerCheck." + name]
        assert "LoadChars" in body and "CallBuiltin" not in body, body
    for name in ("Count", "Item"):
        body = functions["MarkerCheck." + name]
        assert not re.search(r"LoadChars|CallBuiltin|NewArray|LoadIndex|ArrayLength", body), body
    assert "#22," in functions["MarkerCheck.Dynamic"]
    for name in ("Pair", "Leading"):
        assert functions["MarkerCheck." + name].count("#20,") == 1, name
    for name in ("Message", "Mixed", "Number"):
        body = functions["MarkerCheck." + name]
        assert body.count("ConcatRange") == 1 and "#20," not in body and "IntToString" not in body, body
    # A single expression can span more operands than there are VM registers.
    # The binder must not reserve a full recursive frame per left-hand term.
    terms = 1024
    long_join = " + ".join(["s"] * terms)
    long_source = out / "long.kn"
    long_source.write_text(
        "Unit LongJoin;\n"
        f"Function string Repeat(string s) {{ Return {long_join}; }}\n"
        f'Static Function int Main() {{ Return Repeat("ab").Length() == {terms * 2} ? 0 : 1; }}\n',
        encoding="utf-8",
    )
    long_native = out / ("long" + compiler.suffix)
    run(compiler, "build", "--no-module-discovery", long_source, "-o", long_native)
    run(long_native)
    long_image = out / "long.knc"
    run(compiler, "vm", "build", "--no-module-discovery", long_source, "-o", long_image)
    run(vm, long_image)
    assert run(vm, "--disasm", long_image).count("ConcatRange") >= 2
    return {"name": "string_constant_lowering", "ok": True}


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--compiler", required=True, type=Path)
    parser.add_argument("--vm", required=True, type=Path)
    parser.add_argument("--out-dir", required=True, type=Path)
    options = parser.parse_args()
    print(check_string_constants(options.compiler.resolve(), options.vm.resolve(), options.out_dir.resolve()))
