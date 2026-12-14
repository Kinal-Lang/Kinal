"""Build the portable interpreter as KNC and compare it with its native build."""
import argparse
from pathlib import Path
import subprocess
import time


def check_nested_vm(compiler: Path, runner: Path, root: Path, out: Path) -> dict:
    out.mkdir(parents=True, exist_ok=True)
    interpreter = out / "kinalvm.knc"
    project = root / "apps/kinalvm/kinal.knproj"

    def build(*args):
        subprocess.run([compiler, *args], cwd=out, check=True, timeout=180)

    def execute(*args, executable=runner):
        proc = subprocess.run([executable, *args], cwd=out, capture_output=True, timeout=90)
        return proc.returncode, proc.stdout, proc.stderr

    def compare(*args, exit_code):
        native = execute(*args)
        nested = execute(interpreter, *args)
        assert native[0] == exit_code and native == nested, (args, native, nested)
        return nested[1]

    build("vm", "build", "--project", project, "--profile", "vm", "-o", interpreter)
    assert interpreter.read_bytes()[:4] == b"KNC2"
    compare("--version", exit_code=0)
    compare(exit_code=1)

    entry = out / "arguments.kn"
    image = out / "来宾.knc"
    entry.write_text(
        'Unit Tests.NestedVM; Get IO.Console; Static Function int Main(string[] args) { '
        'IO.Console.PrintLine(args[0]); Return [int](args[1]); }\n', encoding="utf-8")
    build("vm", "build", "--no-module-discovery", entry, "-o", image)
    output = compare(image, "雪", "42", exit_code=42)
    assert output.decode("utf-8").splitlines() == ["雪"]
    assert execute(interpreter, interpreter, image, "雪", "42") == (42, output, b"")
    listing = compare("--disasm", image, exit_code=0)
    assert b"Tests.NestedVM.Main" in listing

    subjects = ("knc_superloop", "knc_frame_unwind", "knc_guest_heap", "knc_dict_set",
                "stdlib_text_builder", "stdlib_json_complete", "knc_f32_rounding")
    for name in subjects:
        build("vm", "build", "--no-module-discovery", root / f"tests/common/{name}.kn", "-o", image)
        compare(image, exit_code=0)

    executable = out / ("reference" + runner.suffix)
    parity = [root / "tests/selfhost/fixtures/nested_vm/nullable_strings.kn"]
    parity.extend(root / f"tests/common/{name}.kn" for name in
                  ("is_keyword", "multidim_arrays", "package_contextual_default", "dict",
                   "implicit_any", "array_bounds", "value_contracts", "generic_types",
                   "scope_binding", "overload_ranking", "argument_order",
                   "generic_inference",
                   "typed_functions", "typed_collections",
                   "runtime_arrays", "string_constants", "collection_growth", "collection_protocol",
                   "nullable_refs",
                   "variadic_expand", "variadic_members",
                   "generic_resolution", "generic_collections", "generic_callable", "generic_constraint"))
    nested_seconds = {}
    for source in parity:
        build("build", "--no-module-discovery", source, "-o", executable)
        build("vm", "build", "--no-module-discovery", source, "-o", image)
        reference = execute(executable=executable)
        direct = execute(image)
        start = time.monotonic()
        try:
            nested = execute(interpreter, image)
        except subprocess.TimeoutExpired as exc:
            raise AssertionError(f"Nested KinalVM timed out on {source.name} after {exc.timeout}s") from exc
        nested_seconds[source.name] = round(time.monotonic() - start, 3)
        assert reference[0] == 0 and direct == nested == reference, (source, reference, direct, nested)

    image.write_bytes(b"wrong!")
    compare(image, exit_code=1)
    compare(out / "does-not-exist.knc", exit_code=1)
    slowest = max(nested_seconds, key=nested_seconds.get)
    print(f"[OK] Nested KinalVM parity, slowest {slowest} ({nested_seconds[slowest]:.3f}s)")
    return {"name": "nested_kinalvm", "ok": True, "subjects": len(subjects) + len(parity),
            "nested_seconds": nested_seconds}


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--compiler", required=True, type=Path)
    parser.add_argument("--runner", required=True, type=Path,
                        help="Native release build of apps/kinalvm/kinal.knproj (portable entry for stack parity)")
    parser.add_argument("--out-dir", required=True, type=Path)
    args = parser.parse_args()
    print(check_nested_vm(args.compiler.resolve(), args.runner.resolve(),
                          Path(__file__).resolve().parents[2], args.out_dir.resolve()))
