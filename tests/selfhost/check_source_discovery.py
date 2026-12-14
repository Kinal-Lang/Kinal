"""BOM, open Unit, reachability and source snapshot reuse contracts."""
from __future__ import annotations

import os
import subprocess
from pathlib import Path


def check_source_discovery(compiler: Path, stage0: Path, root: Path, out: Path,
                           *, stage0_reference: bool = True) -> dict:
    out.mkdir(parents=True, exist_ok=True)
    source = out / "src"
    source.mkdir(exist_ok=True)
    (source / "nested").mkdir(exist_ok=True)
    (source / "Main.kn").write_text(
        "Unit Tests.Discovery; Get Tests.Dependency; "
        "Static Function Response Make() { Return New Response(); } "
        "Static Function int Main() { Response value = Make(); "
        "Return value.Value + Tests.Dependency.DependencyValue(); }\n", encoding="utf-8-sig")
    (source / "Response.kn").write_text(
        "Unit Tests.Discovery; Class Response { Public int Value; "
        "Public Constructor() { Value = 3; } }\n", encoding="utf-8-sig")
    (source / "nested/Dependency.kn").write_text(
        "Unit Tests.Dependency; Static Function int DependencyValue() { Return 4; }\n",
        encoding="utf-8-sig")
    # A broken unrelated body cannot poison discovery or hide the reachable Units.
    (source / "Unused.kn").write_text(
        "Unit Tests.Unused; Static Function void Broken( {\n", encoding="utf-8-sig")
    manifest = out / "kinal.knproj"

    def project(explicit: bool = False, mode: str = "ReachableUnits") -> None:
        sets = 'SourceSet "main" { Roots = ["src"]; RequireUnit = true; } ' if explicit else ""
        selection = f'Mode = {mode}; ' if explicit else ""
        manifest.write_text(
            'Project Discovery { DefaultProfile = "test"; ' + sets +
            'Profile "test" { Source { Entry = "src/Main.kn"; AutoDiscovery = true; ' +
            selection + '} } }\n', encoding="utf-8")

    tools = [("stage0", stage0)] if stage0_reference else []
    tools.append(("selfhost", compiler))
    checks = 0
    for label, tool in tools:
        def invoke(name: str, arguments: list[str], success: bool = True) -> subprocess.CompletedProcess:
            nonlocal checks
            result = subprocess.run([str(tool), "build", *arguments], cwd=root,
                                    capture_output=True, text=True, encoding="utf-8", timeout=180)
            (out / f"{label}-{name}.log").write_text(result.stdout + result.stderr, encoding="utf-8")
            assert (result.returncode == 0) == success, (label, name, result.stdout, result.stderr)
            checks += 1
            return result

        for explicit in (False, True):
            project(explicit)
            invoke("explicit" if explicit else "implicit",
                   ["--project", str(manifest), "--emit", "check", "-o", str(out / f"{label}.kcheck")])
        project(explicit=True)
        escaped = manifest.read_text(encoding="utf-8").replace('"test"', r'"test\b\f\0\t\\\""')
        manifest.write_text(escaped, encoding="utf-8")
        invoke("escaped-profile", ["--project", str(manifest), "--profile", 'test\b\f0\t\\"',
                                   "--emit", "check", "-o", str(out / f"{label}.kcheck")])
        invoke("direct", [str(source / "Main.kn"), "--emit", "check", "-o", str(out / f"{label}.kcheck")])
        project()
        binary = out / (label + (".exe" if os.name == "nt" else ""))
        invoke("build", ["--project", str(manifest), "-o", str(binary)])
        execution = subprocess.run([str(binary)], cwd=out, capture_output=True, timeout=30)
        assert execution.returncode == 7, (label, execution.returncode, execution.stdout, execution.stderr)
        checks += 1
        for mode in ("FileOnly", "EntryUnit"):
            project(True, mode)
            invoke(mode, ["--project", str(manifest), "--emit", "check", "-o", str(out / f"{label}.kcheck")], False)
        project(True)
        broken = source / "Broken.kn"
        broken.write_text("Unit Tests.Discovery; Static Function void Broken( {\n", encoding="utf-8-sig")
        failure = invoke("reachable-error", ["--project", str(manifest), "--emit", "check",
                                             "-o", str(out / f"{label}.kcheck")], False)
        assert "[Parser]" in failure.stdout + failure.stderr, (label, failure.stdout, failure.stderr)
        broken.unlink()
    # A dotted import can select several open Units. One sibling closes a cycle,
    # another brings in its own dependency. A second, unitless entry adds a new branch.
    # A project syntax error can precede lexical errors later in the stream.
    malformed = out / "bad-lex.knproj"
    malformed.write_text("BadProject { Unknown =; } 'ab' 'xy'", encoding="utf-8")
    failed = subprocess.run([compiler, "project", malformed], cwd=root, capture_output=True, timeout=30)
    diagnostics = failed.stdout + failed.stderr
    assert failed.returncode == 1 and diagnostics.count(b"E-SEM-00051") == 2, diagnostics
    assert b"Expected Project" not in diagnostics, diagnostics
    checks += 1
    graph = out / "graph"
    graph.mkdir(exist_ok=True)
    for filename, header in {
        "Main": "Unit App; Get Tree.Leaf.Member;",
        "Sibling": "Unit App; Get Side;",
        "Parent": "Unit Tree; Get App;",
        "Leaf": "Unit Tree.Leaf;",
        "Side": "Unit Side;",
        "Second": "Get Extra;",
        "Extra": "Unit Extra;",
        "Unrelated": "Unit Tree.Leaflet; Function void Broken( {",
    }.items():
        (graph / f"{filename}.kn").write_text(header, encoding="utf-8")
    graph_project = graph / "kinal.knproj"
    graph_project.write_text(
        'Project Graph { DefaultProfile="test"; SourceSet "all" { Roots=["."]; RequireUnit=false; } '
        'Profile "test" { Source { Entry="Main.kn"; Sets=["all"]; Mode=ReachableUnits; } } }',
        encoding="utf-8")
    project_ast = subprocess.run([compiler, "project-ast", graph_project, "test"], cwd=root,
                                 capture_output=True, text=True, check=True, timeout=60)
    assert "sources=5" in project_ast.stdout.splitlines(), project_ast.stdout
    direct_ast = graph / "direct.kast"
    subprocess.run([compiler, "build", graph / "Main.kn", graph / "Second.kn",
                    "--emit", "ast", "-o", direct_ast], cwd=root, capture_output=True,
                   check=True, timeout=60)
    assert "sources=7" in direct_ast.read_text(encoding="utf-8").splitlines()
    # An entry with a parser error has still been selected. Its diagnostics belong to the source.
    (graph / "Main.kn").write_text("Unit App; Function int Main(){ int x = ; Return 0; }", encoding="utf-8")
    manifest_text = graph_project.read_text(encoding="utf-8")
    for mode in ("FileOnly", "AllSources", "EntryUnit", "ReachableUnits"):
        graph_project.write_text(manifest_text.replace("Mode=ReachableUnits", f"Mode={mode}"), encoding="utf-8")
        failure = subprocess.run([compiler, "build", "--project", graph_project,
                                  "--emit", "ast", "-o", graph / "error.kast"],
                                 cwd=root, capture_output=True, timeout=60)
        message = failure.stdout + failure.stderr
        assert failure.returncode != 0 and b"[Parser]" in message and b"E-ENT-00006" not in message, (mode, message)
        checks += 1
    # Different active profiles can own the same unitless file under different rules.
    (graph / "Second.kn").write_text("Function int Main(){ Return 0; }", encoding="utf-8")
    graph_project.write_text(
        'Project Rules { SourceSet "optional" { Files=["./Second.kn"]; RequireUnit=false; } '
        'SourceSet "required" { Roots=["."]; Include=["Second.kn"]; RequireUnit=true; } '
        'Profile "first" { Source { Entry="Second.kn"; Sets=["optional","required"]; Mode=FileOnly; } } '
        'Profile "second" { Source { Entry="Second.kn"; Sets=["required","optional"]; Mode=FileOnly; } } }',
        encoding="utf-8")
    for profile, required in (("first", False), ("second", True)):
        result = subprocess.run([compiler, "build", "--project", graph_project, "--profile", profile,
                                 "--emit", "ast", "-o", graph / "profile.kast"],
                                cwd=root, capture_output=True, timeout=60)
        assert (result.returncode != 0) == required and (b"Unit required" in result.stderr + result.stdout) == required
        checks += 1
    checks += 2
    return {"name": "source_discovery", "ok": True, "checks": checks,
            "bom": True, "same_unit_class": True, "transitive_import": True,
            "unreachable_error_isolated": True, "reachable_error_reported": True}
