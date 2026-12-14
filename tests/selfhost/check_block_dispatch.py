"""Compare Block entry and Jump behavior, including dispatch past the old KNC size limit."""
from __future__ import annotations

import os
from pathlib import Path

from check_targets import function_body, invoke


def dispatch_source(records: int) -> str:
    labels = "\n".join(f"        Record R{i}; count++; If (count == 1) Jump target;"
                       for i in range(1, records + 1))
    return f"""Unit Tests.BlockDispatch;
Get IO.Console;
int Calls = 0;
Function int Next(int target) {{ Calls = Calls + 1; Return target; }}
Static Function int Main()
{{
    int count = 0;
    int target = {records};
    Block route </
{labels}
    />;
    route.Run();
    route.Jump(-1);
    route.Jump({records + 1});
    If (count != 2) Return 1;

    int sum = 0;
    int[] items = {{2, 3, 5}};
    Unsafe Block loop </
        Foreach (int n In items) {{
            int dest = Resume;
            Jump Next(dest);
            sum += 1000;
            Record Resume;
            sum += n;
        }}
        Record End;
        sum += 20;
    />;
    loop.Run();
    loop.JumpAndRunUntil(loop.End, loop.End);
    If (sum != 30 || Calls != 3) Return 2;

    int seen = 0;
    Block repeated </ Record A; seen += 1; Record A; seen += 10; />;
    repeated.Run();
    repeated.Jump(repeated.A);
    repeated.Jump(2);
    If (repeated.A != 1 || seen != 32) Return 3;
    IO.Console.PrintLine("ok");
    Return 0;
}}
"""


def check_block_dispatch(compiler: Path, stage0: Path, vm: Path, out: Path,
                         *, stage0_reference: bool) -> dict:
    out.mkdir(parents=True, exist_ok=True)
    for records in (4, 96):
        source = out / f"dispatch{records}.kn"
        source.write_text(dispatch_source(records), encoding="utf-8")
        compilers = [("selfhost", compiler)]
        if records == 4 and stage0_reference:
            compilers.append(("stage0", stage0))
        for label, tool in compilers:
            prefix = out / f"{label}-{records}"
            native = prefix.with_suffix(".exe") if os.name == "nt" else prefix
            bytecode = prefix.with_suffix(".knc")
            args = ["build", "--no-module-discovery", str(source)]
            invoke([str(tool), *args, "-o", str(native)], out)
            assert invoke([str(native)], out) == "ok\n"
            invoke([str(tool), "vm", *args, "-o", str(bytecode)], out)
            assert invoke([str(vm), str(bytecode)], out) == "ok\n"
        if records == 96:
            ir = source.with_suffix(".ll")
            invoke([str(compiler), "build", "--no-module-discovery", str(source),
                    "--emit", "ir", "-o", str(ir)], out)
            body = function_body(ir.read_text(encoding="utf-8"), "__local_block_1")
            assert body.count("icmp eq i64") < 5 * records, "each dynamic Jump emitted another label chain"
    print("[OK] Native/KNC Block dispatch, duplicate labels and loop temporaries", flush=True)
    return {"name": "block_dispatch", "ok": True}
