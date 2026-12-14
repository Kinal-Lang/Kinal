"""Editor contracts shared by the stage3 SDK and Kinal Studio."""
from __future__ import annotations

import argparse
import json
from pathlib import Path
import subprocess
import tempfile

from run_lsp_tests import (
    LspClient,
    did_change_full,
    initialize,
    line_col,
    path_to_uri,
    text_document,
    write_text,
)


def frame(payload):
    body = json.dumps(payload, ensure_ascii=False).encode() if isinstance(payload, dict) else payload
    return f"Content-Length: {len(body)}\r\nContent-Type: application/vscode-jsonrpc; charset=utf-8\r\n\r\n".encode() + body


def check_transport(server, cwd, expected_version):
    requests = [
        b"{",
        b'{"bad":"\xff"}',
        {"jsonrpc": "1.0", "id": "old", "method": "initialize"},
        {"jsonrpc": "2.0", "id": [], "method": "initialize"},
        {"jsonrpc": "2.0", "method": "initialize"},
        {"jsonrpc": "2.0", "id": 8, "method": "textDocument/hover"},
        {"jsonrpc": "2.0", "id": "雪😀", "method": "initialize", "params": {"padding": "🙂" * 8192}},
        {"jsonrpc": "2.0", "id": 9, "method": "initialize"},
        {"jsonrpc": "2.0", "method": "kinal/stdlibText", "params": {"module": "IO.Version"}},
        {"jsonrpc": "2.0", "method": "shutdown"},
        {"jsonrpc": "2.0", "id": 10, "method": "textDocument/didChange"},
        {"jsonrpc": "2.0", "id": 0, "method": "nonexistent"},
        {"jsonrpc": "2.0", "id": 1, "method": "shutdown"},
        {"jsonrpc": "2.0", "id": 2, "method": "textDocument/hover"},
        {"jsonrpc": "2.0", "method": "exit"},
    ]
    output = subprocess.run([server], cwd=cwd, input=b"".join(map(frame, requests)), capture_output=True,
                            timeout=30, check=True).stdout
    responses = []
    while output:
        header, output = output.split(b"\r\n\r\n", 1)
        length = int(header.split(b":", 1)[1])
        responses.append(json.loads(output[:length]))
        output = output[length:]
    assert all(r["jsonrpc"] == "2.0" for r in responses)
    assert [(r["id"], r.get("error", {}).get("code")) for r in responses] == [
        (None, -32700), (None, -32700), (None, -32600), (None, -32600),
        (8, -32002), ("雪😀", None), (9, -32600), (10, -32600), (0, -32601), (1, None), (2, -32600),
    ], responses
    results = {r["id"]: r["result"] for r in responses if "result" in r}
    info = results["雪😀"]["serverInfo"]
    assert info["name"] == "kinal-lsp-server" and info["version"]
    if expected_version is not None:
        assert info["version"] == expected_version, info
    capabilities = results["雪😀"]["capabilities"]
    assert capabilities["positionEncoding"] == "utf-16" and capabilities["textDocumentSync"] == 2
    assert capabilities["experimental"]["kinalDeferredDiagnostics"]
    assert capabilities["experimental"]["kinalProjectDiagnostics"]
    assert results[1] is None
    early_exit = subprocess.run([server], cwd=cwd, input=frame({"jsonrpc": "2.0", "method": "exit"}),
                                capture_output=True, timeout=15)
    assert early_exit.returncode == 1 and not early_exit.stdout, early_exit


def query(client, path, text, op, needle, offset=0, **params):
    line, col = line_col(text, needle, offset)
    return client.request("textDocument/" + op, {
        "textDocument": {"uri": path_to_uri(path)},
        "position": {"line": line, "character": col},
        **params,
    })[0]


def colors(client, path):
    data = client.request("textDocument/semanticTokens/full", {"textDocument": {"uri": path_to_uri(path)}})[0]["data"]
    result = {}
    line, col = 0, 0
    for i in range(0, len(data), 5):
        delta, step, length, kind, mods = data[i:i + 5]
        assert min(delta, step) >= 0 and length > 0
        line += delta
        col = (0 if delta else col) + step
        assert (line, col) not in result
        result[line, col] = (kind, mods)
    return result


def open_doc(client, path, text):
    uri = path_to_uri(path)
    seq = client.diag_seq.get(uri, 0)
    client.notify("textDocument/didOpen", {"textDocument": text_document(path, text, 1)})
    return client.wait_for_diagnostics(uri, seq)


def close_doc(client, path):
    uri = path_to_uri(path)
    seq = client.diag_seq[uri]
    client.notify("textDocument/didClose", {"textDocument": {"uri": uri}})
    assert client.wait_for_diagnostics(uri, seq) == []


def check_navigation(client, root):
    path = root / "语言 help" / "Main.kn"
    source = '''Unit Contract.Navigation;
Get IO.Console;
Alias Show By IO.Console.PrintLine;
Class User
{
    Public int Age;
    Public string Name;
    Private int Hidden;
    Public Function string Read(int value) { Return This.Name + value; }
}
Static Function int Main()
{
    User user = New User();
    string msg = [f]"雪😀 {{escaped}} {user.Age}";
    list names = list.Create();
    names.Add(user.Name);
    Show(msg.Length());
    Return user.Name.Length();
}
'''
    write_text(path, source)
    assert not open_doc(client, path, source)
    uri = path_to_uri(path)

    def ask(op, needle, offset, **params):
        return query(client, path, source, op, needle, offset, **params)

    def labels(needle, offset):
        return {it["label"] for it in ask("completion", needle, offset)["items"]}

    assert {"Age", "Name", "Read"} <= labels("user.Age", 5)
    assert "Hidden" not in labels("user.Age", 5)
    assert {"Length", "ToChars"} <= labels("msg.Length", 4)
    assert "Length" in labels("user.Name.Length", 10)
    assert {"Add", "TryFetch", "EnsureCapacity"} <= labels("names.Add", 6)
    assert {"IO.Console.PrintLine", "Show"} <= labels("Show(msg", 2)
    assert "PrintLine" not in labels("Show(msg", 2)
    assert {"Console", "Text"} <= labels("IO.Console", 3)
    assert {"format", "f", "c", "raw"} <= labels("[f]", 1)
    age = ask("definition", "user.Age", 6)
    assert len(age) == 1 and age[0]["range"]["start"]["line"] == line_col(source, "int Age")[0]
    references = ask("references", "User user", 6, context={"includeDeclaration": False})
    assert len(references) == 3
    assert any((r["range"]["start"]["line"], r["range"]["start"]["character"]) ==
               line_col(source, "user.Age") for r in references)
    edits = ask("rename", "Show(msg", 2, newName="Display")["changes"]
    assert set(edits) == {uri} and len(edits[uri]) == 2, edits
    assert all(edit["newText"] == "Display" for edit in edits[uri])
    assert not ask("rename", "Show(msg", 2, newName="Return")
    assert not ask("rename", "Show(msg", 2, newName="bad name")
    assert not ask("rename", "msg.Length", 5, newName="Size")
    assert not ask("rename", "IO.Console.PrintLine", 13, newName="Display")
    virtual = ask("definition", "msg.Length", 6)[0]["uri"]
    assert virtual == "kinal-stdlib:/IO.Type.string.kn", virtual
    assert "int Length(" in client.request("kinal/stdlibText", {"module": "IO.Type.string"})[0]
    library = ask("definition", "Show(msg", 1)[0]["uri"]
    if library.startswith("kinal-stdlib:/klib/"):
        module = library.removeprefix("kinal-stdlib:/")
        text = client.request("kinal/stdlibText", {"module": module})[0]
        assert "Unit IO.Console" in text and "PrintLine" in text
        client.notify("textDocument/didOpen", {"textDocument": {"uri": library, "version": 1, "text": text}})
        assert not client.wait_for_diagnostics(library)
        assert client.request("textDocument/semanticTokens/full", {"textDocument": {"uri": library}})[0]["data"]
        client.notify("textDocument/didClose", {"textDocument": {"uri": library}})
    assert not client.request("kinal/stdlibText", {"module": "klib/../VERSION"})[0]
    paint = colors(client, path)
    assert paint[line_col(source, "Show(msg")][0] == 7
    assert paint[line_col(source, "int value", 4)] == (10, 1)
    assert paint[line_col(source, "user.Age", 5)][0] == 11
    assert paint[line_col(source, "int Age", 4)] == (11, 1)
    assert paint[line_col(source, "user.Age")][0] == 9
    close_doc(client, path)


def check_edits(client, root):
    path = root / "edits" / "Main.kn"
    source = "Unit Edit;\r\nStatic Function int Main() { string msg = \"😀\"; Return msg.Length(); }\r\n"
    write_text(path, source)
    uri = path_to_uri(path)
    assert not open_doc(client, path, source)
    seq = client.diag_seq[uri]

    def replace(needle, replacement, text=source):
        line, col = line_col(text, needle)
        return {"range": {"start": {"line": line, "character": col},
                          "end": {"line": line, "character": col + len(needle)}},
                "text": replacement}

    def change(version, changes):
        client.notify("textDocument/didChange", {"textDocument": {"uri": uri, "version": version},
                      "contentChanges": changes, "kinalDeferDiagnostics": True})

    def validate(version):
        client.notify("kinal/validateDocument", {"uri": uri, "version": version})

    # Positions in the second edit are relative to the first. The astral
    # character preceding the second edit occupies two UTF-16 code units.
    changed = source.replace("string msg", "string caption")
    change(2, [replace("string msg", "string caption"), replace("msg.Length()", "missing", changed)])
    validate(1)
    colors(client, path)
    assert client.diag_seq[uri] == seq
    validate(2)
    errors = client.wait_for_diagnostics(uri, seq)
    missing = next(e for e in errors if e["code"] == "E-RES-00022")
    assert missing["range"]["start"] == {"line": 1, "character": line_col(changed, "msg.Length")[1]}, missing
    # A stale version and an invalid second edit must leave the previous
    # snapshot intact. A subsequent valid edit still targets the same source.
    broken = changed.replace("msg.Length()", "missing")
    change(1, [{"text": ""}])
    change(3, [{"text": ""}, replace("missing", "0", broken)])
    # Reject malformed ranges, invalid text and non-increasing versions
    # without advancing the version or changing what completion sees.
    half = {"line": 1, "character": line_col(broken, "😀")[1] + 1}
    for invalid in ({"text": 7}, {"text": "", "range": True},
                    {"text": "!", "range": {"start": {}, "end": half}},
                    {"text": "!", "range": {"start": half, "end": half}}):
        change(3, [invalid])
        result = query(client, path, broken, "definition", "string caption", 8)
        assert result and result[0]["range"]["start"]["character"] == line_col(broken, "string caption", 7)[1]
    change(0, [{"text": ""}])
    seq = client.diag_seq[uri]
    change(3, [replace("missing", "caption.Length()", broken)])
    validate(3)
    assert not client.wait_for_diagnostics(uri, seq)
    fixed = broken.replace("missing", "caption.Length()")
    result = query(client, path, fixed, "definition", "caption.Length", 2)
    assert result[0]["range"]["start"]["character"] == line_col(fixed, "string caption", 7)[1]
    close_doc(client, path)


def check_overloads(client, root):
    project = root / "overloads"
    manifest, entry, helper = (project / p for p in ("kinal.knproj", "Main.kn", "Library.kn"))
    config = """Project Overloads {
    SourceSet "s" { Files = ["Main.kn", "Library.kn"]; }
    Profile "test" { Source { Entry="Main.kn"; Sets=["s"]; Mode=AllSources; } }
    Lsp { Profile="test"; StrictProjectScope=true; }
}"""
    main = """Unit Names;
[Overload] [SymbolName("SumOne")] Function int Sum(int n) { Return n; }
Function int Existing() { Return 0; }
Class Thing { Public Function int Sum(int n) { Return n; } }
Static Function int Main()
{
    Thing t = New Thing();
    int count = Sum(1);
    int extra = Sum(2, 3);
    If (count < extra && count > (0)) Return t.Sum(count);
    Return extra;
}
"""
    other = """Unit Names;
[Overload] [SymbolName("SumTwo")] Function int Sum(int a, int b) { Return a + b; }
Class Other { Public Function int Sum() { Return 0; } }
"""
    for path, source in [(manifest, config), (entry, main), (helper, other)]:
        write_text(path, source)
    assert not open_doc(client, entry, main)
    assert not open_doc(client, helper, other)
    entry_uri, helper_uri = path_to_uri(entry), path_to_uri(helper)
    for path, text, at in ((entry, main, "Sum(1)"), (helper, other, "Sum(int a")):
        def ask(op, **params):
            return query(client, path, text, op, at, 1, **params)
        locations = ask("definition")
        assert {item["uri"] for item in locations} == {entry_uri, helper_uri}, locations
        uses = ask("references", context={"includeDeclaration": False})
        assert len(uses) == 2 and all(item["uri"] == entry_uri for item in uses), uses
        edits = ask("rename", newName="Total")["changes"]
        assert sorted(edit["range"]["start"]["line"] for edit in edits[entry_uri]) == [1, 7, 8], edits
        assert len(edits[helper_uri]) == 1 and edits[helper_uri][0]["range"]["start"]["line"] == 1
        assert not ask("rename", newName="Existing")
    methods = query(client, entry, main, "rename", "t.Sum", 3, newName="Read")["changes"]
    assert list(methods) == [entry_uri] and len(methods[entry_uri]) == 2, methods
    assert not query(client, entry, main, "rename", "count =", 1, newName="extra")
    close_doc(client, helper)
    close_doc(client, entry)


def check_captures(client, root):
    path = root / "conflicts" / "Names.kn"
    source = """Unit Contract.Captures;
Get IO.Console;
Alias Show By IO.Console.PrintLine;
int Total = 6;
Class RowData
{
    Public int Count;
    Public Function int Next(int n) { Return Count + n; }
}
Static Function int Main()
{
    int local = 12;
    RowData row = New RowData();
    Show(local);
    Return local + Total + row.Count;
}
"""
    write_text(path, source)
    assert not open_doc(client, path, source)

    def rename(needle, name):
        return query(client, path, source, "rename", needle, 1, newName=name)

    # A bare reference must never change its binding through a rename.
    for old, new in (("Count;", "n"), ("Count;", "Total"), ("Show(local", "Total"),
                     ("Total =", "local"), ("local =", "Total"), ("local =", "Show")):
        assert not rename(old, new), (old, new)
    # An explicit receiver remains unambiguous even when a local shares the new name.
    assert len(rename("Count;", "local")["changes"][path_to_uri(path)]) == 3
    assert len(rename("local =", "Count")["changes"][path_to_uri(path)]) == 3
    close_doc(client, path)


def check_dependency_diagnostics(client, root, official):
    project = root / ("official-errors" if official else "package-errors")
    cfg = project / "kinal.knproj"
    entry = project / "Main.kn"
    package = project / ("std" if official else "kpkg") / "Library/1.0.0"
    helper = package / "src/Library.kn"
    official_roots = 'Packages { OfficialRoots = ["std"]; }' if official else ""
    write_text(cfg, "Project Example {\n" + official_roots + """
    SourceSet "app" { Files = ["Main.kn"]; }
    Profile "main" { Source { Entry = "Main.kn"; Sets = ["app"]; Mode = AllSources; } }
}""")
    write_text(package / "package.knpkg.json", json.dumps({
        "name": "Library", "version": "1.0.0", "kind": "package",
        "source_root": "src", "entry": "src/Library.kn",
    }))
    source = "Unit Example;\nGet Library;\nStatic Function int Main() { Return Library.Read(); }\n"
    write_text(entry, source)
    write_text(helper, "Unit Library;\nFunction BadType Read() { Return 1; }\n")
    issues = open_doc(client, entry, source)
    assert issues and "Library.kn" in issues[0]["message"], issues
    origin = issues[0]["relatedInformation"][0]["location"]
    assert origin["uri"] == path_to_uri(helper) and origin["range"]["start"]["line"] == 1
    manifest = path_to_uri(cfg)
    reports = client.request("kinal/projectDiagnostics", {"uri": manifest})[0]
    assert any(item["uri"] == manifest and item["diagnostics"] for item in reports), reports
    seq = client.diag_seq[path_to_uri(entry)]
    write_text(helper, "Unit Library;\nFunction int Read() { Return 1; }\n")
    client.notify("workspace/didChangeWatchedFiles", {"changes": [{"uri": path_to_uri(helper), "type": 2}]})
    assert not client.wait_for_diagnostics(path_to_uri(entry), seq)
    close_doc(client, entry)


def check_extra_sets(client, root):
    project = root / "sets"
    main, lib, test = (project / name for name in ("Main.kn", "Lib.kn", "Support.kn"))
    config = project / "kinal.knproj"
    spec = """Project Sets {
    SourceSet "app" { Files = ["Main.kn", "Lib.kn"]; }
    SourceSet "support" { Files = ["Support.kn"]; }
    Profile "default" { Source { Entry = "Main.kn"; Mode = AllSources; } }
    Lsp { ExtraSets = ["support"]; StrictProjectScope = true; }
}"""
    src = "Unit Front;\nStatic Function int Main() { Return Value() + Extra(); }\n"
    write_text(main, src)
    write_text(lib, "Unit Front;\nFunction int Value() { Return 10; }\n")
    write_text(test, "Unit Front;\nFunction int Extra() { Return 32; }\n")
    write_text(config, spec)
    assert not open_doc(client, main, src)
    for needle, declared in (("Value()", lib), ("Extra()", test)):
        definition = query(client, main, src, "definition", needle, 1)
        assert [item["uri"] for item in definition] == [path_to_uri(declared)], definition
    manifest = path_to_uri(config)

    def check_all():
        reports = client.request("kinal/projectDiagnostics", {"uri": manifest})[0]
        assert {item["uri"] for item in reports} == {manifest, *(path_to_uri(p) for p in (main, lib, test))}, reports
        assert not any(item["diagnostics"] for item in reports), reports

    check_all()
    # An editor-only source set augments an explicit selection. Omitting Sets
    # (or using an empty list) already selects every declared source set.
    assert not open_doc(client, config, spec.replace("Mode =", 'Sets = ["app"]; Mode ='))
    check_all()
    seq = client.diag_seq[manifest]
    did_change_full(client, config, spec.replace("Mode =", "Sets = []; Mode ="), 2)
    assert not client.wait_for_diagnostics(manifest, seq)
    check_all()
    close_doc(client, config)
    close_doc(client, main)


def check_target_profiles(client, root):
    project = root / "target"
    manifest, path = project / "kinal.knproj", project / "Main.kn"
    spec = """Project Cross {
    DefaultProfile = "guest";
    SourceSet "files" { Files = ["Main.kn"]; }
    Profile "guest" {
        Source { Entry = "Main.kn"; Sets = ["files"]; Mode = AllSources; }
        Build { Backend = VM; }
    }
    Profile "small" {
        Source { Entry = "Main.kn"; Sets = ["files"]; Mode = AllSources; }
        Build { Backend = Native; Target = "win86"; }
    }
    Lsp { Profile = "small"; StrictProjectScope = true; }
}"""
    main = """Unit CheckTarget;
Get T By IO.Target;
Get R By IO.Runtime;
Static Function int Main() {
    If (T.Arch != T.Arch.X86) Return WrongArch();
    If (R.IsVM) Return WrongRuntime();
    Return 1;
}
"""
    write_text(manifest, spec)
    write_text(path, main)
    assert not open_doc(client, path, main)
    uri = path_to_uri(path)
    seq = client.diag_seq[uri]
    did_change_full(client, path, main.replace("Return 1", "Return 2"), 2)
    assert not client.wait_for_diagnostics(uri, seq)
    # The manifest is an overlay. Both a project scan and a source rebind
    # must now see the VM profile without touching the file on disk.
    assert not open_doc(client, manifest, spec.replace('Profile = "small"', 'Profile = "guest"'))
    reports = client.request("kinal/projectDiagnostics", {"uri": path_to_uri(manifest)})[0]
    errors = next(r["diagnostics"] for r in reports if r["uri"] == uri)
    assert {e["range"]["start"]["line"] for e in errors if e["code"] == "E-RES-00009"} == {4, 5}, errors
    seq = client.diag_seq[uri]
    did_change_full(client, path, main.replace("Return 1", "Return 3"), 3)
    errors = client.wait_for_diagnostics(uri, seq)
    assert {e["range"]["start"]["line"] for e in errors if e["code"] == "E-RES-00009"} == {4, 5}, errors
    assert manifest.read_text(encoding="utf-8") == spec
    close_doc(client, manifest)
    close_doc(client, path)


def check_project(client, root):
    project = root / "有 空格 #1"
    manifest = project / "kinal.knproj"
    entry = project / "Main.kn"
    other = project / "Helper.kn"
    config = '''Project Editor {
    SourceSet "s" { Files = ["Main.kn", "Helper.kn"]; }
    Profile "debug" { Source { Entry="Main.kn"; Sets=["s"]; Mode=AllSources; } }
    Lsp { Profile="debug"; StrictProjectScope=true; }
}'''
    main = "Unit Demo;\nStatic Function int Main() { Return Value(); }\n"
    helper = "Unit Demo;\nFunction int Value() { Return 7; }\n"
    for path, source in [(manifest, config), (entry, main), (other, helper)]:
        write_text(path, source)
    entry_uri, helper_uri = path_to_uri(entry), path_to_uri(other)
    assert not open_doc(client, entry, main)
    assert query(client, entry, main, "definition", "Value()", 1)[0]["uri"] == helper_uri
    assert not open_doc(client, other, helper)

    def project_diagnostics():
        reports = client.request("kinal/projectDiagnostics", {"uri": path_to_uri(manifest)})[0]
        return {report["uri"]: report for report in reports}

    def change(path, source, version):
        uri = path_to_uri(path)
        seq = client.diag_seq[uri]
        did_change_full(client, path, source, version)
        return client.wait_for_diagnostics(uri, seq)

    initial = project_diagnostics()
    assert {entry_uri, helper_uri} <= set(initial) and not any(r["diagnostics"] for r in initial.values())
    assert change(other, helper.replace("Return 7", "Return missingValue"), 2)
    report = project_diagnostics()[helper_uri]
    assert report["version"] == 2 and any(d["code"] == "E-RES-00022" for d in report["diagnostics"])
    assert change(other, helper.replace("Return 7", "Return ("), 3)
    report = project_diagnostics()[helper_uri]
    assert report["version"] == 3 and report["diagnostics"]
    assert not change(other, helper, 4)
    # Only an open overlay changes the Unit graph. Switching imports must
    # discard the earlier receiver and navigation indexes.
    added = main.replace("Unit Demo;", "Unit Demo;\nGet C By IO.Console;").replace("Return Value();", 'C.PrintLine("ok"); Return Value();')
    assert not change(entry, added, 2)
    assert "PrintLine" in {it["label"] for it in query(client, entry, added, "completion", "C.Print", 2)["items"]}
    assert not change(entry, main, 3)
    assert query(client, entry, main, "definition", "Value()", 1)[0]["uri"] == helper_uri
    assert change(entry, main.replace("Value()", "missing"), 4)
    seq = client.diag_seq[entry_uri]
    client.notify("workspace/didChangeConfiguration", {"settings": {"kinal": {"diagnosticsLanguage": "zh-CN"}}})
    translated = client.wait_for_diagnostics(entry_uri, seq)
    assert any("未知变量" in d["message"] for d in translated), translated
    assert entry.read_text(encoding="utf-8") == main and other.read_text(encoding="utf-8") == helper
    close_doc(client, other)
    close_doc(client, entry)


def check_recovery(client, root):
    project = root / "recovery"
    manifest, entry, model = (project / p for p in ("kinal.knproj", "Main.kn", "Model.kn"))
    write_text(manifest, '''Project Recovery {
    SourceSet "s" { Files = ["Main.kn", "Model.kn"]; }
    Profile "debug" { Source { Entry="Main.kn"; Sets=["s"]; Mode=ReachableUnits; } }
    Lsp { Profile="debug"; StrictProjectScope=true; }
}''')
    write_text(model, "Unit Shared;\nClass Model { Public string Name; Public int Value; }\nFunction int Sample() { Return 1; }\n")
    src = """Unit Demo;
Get Shared;
Get C By IO.Console;
Static Function int Main()
{
    Model item = New Model();
    C.;
    Return Shared.Sample();
}
"""
    # A first open can already have errors. Import and package discovery
    # cannot depend on keeping an earlier successful analysis alive.
    # The entry has not been saved to disk yet.
    errors = open_doc(client, entry, src)
    assert any(d["code"].startswith("E-SYN") for d in errors), errors
    assert "PrintLine" in {it["label"] for it in query(client, entry, src, "completion", "C.;", 2)["items"]}
    assert query(client, entry, src, "definition", "Sample()", 1)[0]["uri"] == path_to_uri(model)
    uri = path_to_uri(entry)
    for version, expression in enumerate(["item.;", "C.PrintLine(item.Name);", "item.;"], 2):
        text = src.replace("C.;", expression)
        seq = client.diag_seq[uri]
        did_change_full(client, entry, text, version)
        errors = client.wait_for_diagnostics(uri, seq)
        assert bool(errors) == (expression == "item.;"), errors
        items = query(client, entry, text, "completion", "item.", 5)["items"]
        assert {"Name", "Value"} <= {it["label"] for it in items}, items
    assert not entry.exists()
    close_doc(client, entry)

def check_generic_receivers(client, root):
    path = root / "typed" / "Main.kn"
    source = """Unit Demo;
Get IO.Collections;
Class Item
{
    Public int HowMany;
    Public string Title;
    Public Function int Score() { Return This.HowMany; }
}
Class Cell<T> { Public T Value; Public Function T Read() { Return This.Value; } }
Static Function int Main()
{
    List<Item> rows = New List<Item>();
    Dict<string, Item> table = New Dict<string, Item>();
    Cell<Item> a = New Cell<Item>();
    Var other = rows.Fetch(0);
    Item[] data = New Item[1];
    List<List<Item>> grid = New List<List<Item>>();
    int n = rows[0].HowMany + rows.Fetch(0).Score();
    n = n + a.Value.Score() + a.Read().Score();
    n += table["key"].Score() + data[0].Score();
    n += other.Score() + grid[0][0].Score();
    Return n + rows.Fetch(0).Title.Length();
}
"""
    write_text(path, source)
    errors = open_doc(client, path, source)
    assert not errors, errors
    for receiver in ("rows[0].", "rows.Fetch(0).", "a.Value.", "a.Read().", 'table["key"].',
                     "data[0].", "other.", "grid[0][0]."):
        result = query(client, path, source, "completion", receiver, len(receiver))
        names = {item["label"] for item in result["items"]}
        assert {"Score", "HowMany", "Title"} <= names and "Fetch" not in names, (receiver, names)
    receiver = "rows.Fetch(0).Title."
    strings = query(client, path, source, "completion", receiver, len(receiver))
    assert "Length" in {item["label"] for item in strings["items"]}
    location = query(client, path, source, "definition", "rows[0].HowMany", 9)
    line, column = line_col(source, "int HowMany", 4)
    assert location[0]["range"]["start"] == {"line": line, "character": column}, location
    uses = query(client, path, source, "references", "int HowMany", 6, context={"includeDeclaration": True})
    assert len(uses) == 3, uses
    hover = query(client, path, source, "hover", "rows.Fetch(0).", 7)
    assert "Item Fetch(int index)" in hover["contents"]["value"]
    close_doc(client, path)


def check_intrinsics(client, root):
    path = root / "intrinsics" / "Main.kn"
    source = """Unit Config;
Get IO.Runtime;
Get IO.Target;
Get IO.Host;
Get V By IO.Version;
Static Function int Main()
{
    bool virtualMachine = IO.Runtime.IsVM;
    string suffix = IO.Target.DynamicLibrarySuffix;
    int architecture = IO.Host.Arch.Arm64;
    int version = V.VM.Minor;
    If (IO.Target.OS == IO.Target.OS.Windows && virtualMachine) Return IO.Runtime.Kind.VM;
    Return version;
}
"""
    write_text(path, source)
    assert not open_doc(client, path, source)
    cases = [
        ("IO.Runtime.", "IsVM", "bool"),
        ("IO.Target.", "DynamicLibrarySuffix", "string"),
        ("IO.Host.Arch.", "Arm64", "int"),
        ("V.VM.", "Minor", "int"),
        ("IO.Target.OS.", "Windows", "int"),
        ("IO.Runtime.Kind.", "VM", "int"),
    ]
    for qualifier, name, kind in cases:
        key = qualifier + name
        result = query(client, path, source, "completion", key, len(qualifier))
        assert name in {item["label"] for item in result["items"]}, (key, result)
        hover = query(client, path, source, "hover", key, len(qualifier) + 1)
        assert f"{kind} {name}" in hover["contents"]["value"], hover
        location = query(client, path, source, "definition", key, len(qualifier) + 1)[0]
        file = qualifier.rstrip(".").replace("V.VM", "IO.Version.VM") + ".kn"
        assert location["uri"] == "kinal-stdlib:/" + file
        # Studio sends the file name. VS Code sends the module name.
        for module in (file, file[:-3]):
            stub = client.request("kinal/stdlibText", {"module": module})[0]
            assert f"Const {kind} {name};" in stub, (module, stub)
        assert not query(client, path, source, "rename", key, len(qualifier) + 1, newName="Replaced")
    close_doc(client, path)



def check_tool_sources(server, scratch):
    """Exercise the compiler and editor projects themselves without changing any file."""
    apps = Path(__file__).resolve().parents[2] / "apps"
    cases = (
        ("kinal-selfhost", "src/Main.kn", "IO.Kinal.Compiler.Driver.Run", "src/IO/Kinal/Compiler/Driver/Driver.kn"),
        ("kinal-lsp", "src/Main.kn", "server.Handle", "src/IO/Kinal/Editor/Server.kn"),
    )
    for name, entry, member, definition in cases:
        project = apps / name
        path = project / entry
        uri = path_to_uri(path)
        text = path.read_text(encoding="utf-8")
        label = member.rsplit(".", 1)[1]
        position = len(member) - len(label)
        with LspClient(server, project, scratch / f"{name}.jsonl", 120) as client:
            initialize(client, project)
            assert not open_doc(client, path, text)
            items = query(client, path, text, "completion", member, position)["items"]
            assert label in {item["label"] for item in items}, name
            locations = query(client, path, text, "definition", member, position + 1)
            assert {item["uri"] for item in locations} == {path_to_uri(project / definition)}, locations
            seq = client.diag_seq[uri]
            did_change_full(client, path, text.replace(member, member[:position] + "MissingMember", 1), 2)
            assert any(issue["severity"] == 1 for issue in client.wait_for_diagnostics(uri, seq))
            seq = client.diag_seq[uri]
            did_change_full(client, path, text, 3)
            assert not client.wait_for_diagnostics(uri, seq)
            manifest = path_to_uri(project / "kinal.knproj")
            reports = client.request("kinal/projectDiagnostics", {"uri": manifest})[0]
            checked = {item["uri"] for item in reports}
            assert {uri, manifest, path_to_uri(project / definition)} <= checked
            if name == "kinal-lsp":
                # Importing Driver.CliOutput also selects its parent Unit when
                # the driver is in the set. Keep LLVM out of the editor.
                compiler = apps / "kinal-selfhost/src/IO/Kinal/Compiler"
                assert path_to_uri(compiler / "Driver/Driver.kn") not in checked
                assert not any(u.startswith(path_to_uri(compiler / "Backend") + "/") for u in checked)
            errors = [(report["uri"], issue) for report in reports
                      for issue in report["diagnostics"] if issue["severity"] == 1]
            assert not errors, errors[:3]
            close_doc(client, path)
            client.request("shutdown", None)
            client.notify("exit", None)
            assert client.proc.wait(timeout=10) == 0


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--server", type=Path, required=True)
    parser.add_argument("--expected-version")
    args = parser.parse_args()
    server = args.server.resolve(strict=True)
    with tempfile.TemporaryDirectory(prefix="kinal-editor-") as folder:
        root = Path(folder).resolve()
        check_transport(server, root, args.expected_version)
        print("[OK] framing and JSON-RPC lifecycle")
        with LspClient(server, root, root / "transcript.jsonl", 30) as client:
            initialize(client, root)
            check_navigation(client, root)
            print("[OK] aliases, intrinsic units, UTF-16 interpolation, colors and library sources")
            check_overloads(client, root)
            check_captures(client, root)
            print("[OK] overload references and safe rename across source files")
            check_edits(client, root)
            print("[OK] versioned incremental edits, rollback and deferred validation")
            check_recovery(client, root)
            print("[OK] completion and navigation through incomplete syntax")
            check_generic_receivers(client, root)
            print("[OK] generic receivers, arrays and nested collection indexing")
            check_intrinsics(client, root)
            print("[OK] compiler facts and read-only virtual documents")
            for official in (True, False):
                check_dependency_diagnostics(client, root, official)
            print("[OK] dependency diagnostics and recovery after package changes")
            check_extra_sets(client, root)
            check_target_profiles(client, root)
            print("[OK] target and backend selection on edits and unsaved manifest changes")
            check_project(client, root)
            print("[OK] project overlays, import changes, syntax errors and localization")
            client.request("shutdown", None)
            client.notify("exit", None)
            assert client.proc.wait(timeout=10) == 0
        check_tool_sources(server, root)
        print("[OK] completion, definitions, diagnostics and recovery in the compiler and server sources")


if __name__ == "__main__":
    main()
