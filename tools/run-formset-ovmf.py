"""Check the independent directed export diagnostic under stock x64 OVMF."""

import argparse
import re
from importlib.machinery import SourceFileLoader
from importlib.util import module_from_spec, spec_from_loader
from pathlib import Path

loader = SourceFileLoader("_raven_ovmf", str(Path(__file__).with_name("run-ovmf.py")))
runner = module_from_spec(spec_from_loader(loader.name, loader))
loader.exec_module(runner)


def check_fixture(transcript):
    compromised = (1 << 63) | 33
    larger = (1 << 63) | 5
    expected = {
        "baseline": ("No publisher candidate", 0, 0, 0, 0),
        "stock-target": ("Confirmed B04535E3", 1, 1, 0, 0),
        "unchanged-capacity": ("Confirmed B04535E3", 1, 1, 0, 0),
        "indirect-denied": ("Confirmed B04535E3", 1, 1, 2, 0),
        "invalid-opcode": ("Export or validation failed", 1, 1, 0, compromised),
        "larger-than-cap": ("Export or validation failed", 1, 0, 0, larger),
        "ambiguous-publisher": ("Publisher selection inconclusive", 0, 0, 0, compromised),
        "wrong-guid": ("Expected GUID absent", 1, 1, 0, 0),
        "duplicate-guid": ("Repeated expected GUID", 1, 1, 0, compromised),
    }
    parts = re.split(r"^FIXTURE: CASE ([a-z-]+)$", transcript, flags=re.M)
    cases = dict(zip(parts[1::2], parts[2::2]))
    if len(parts) != 1 + 2 * len(expected) or cases.keys() != expected.keys():
        raise RuntimeError("Incomplete or duplicated OVMF cases")
    counters = re.compile(
        r"FIXTURE: calls/notifications/forbidden-outside/forbidden-nested/unexpected/status ([\d ]+)"
    )
    for name, (observation, calls, notes, nested, status) in expected.items():
        body = cases[name]
        match = counters.search(body)
        values = tuple(map(int, match[1].split())) if match else ()
        if (f"FORMSET: {observation}" not in body or "FORMSET: Returning to caller." not in body
                or values != (calls, notes, 0, nested, 0, status)):
            raise RuntimeError(f"Unexpected observation or counters in {name}: {values}")
    if "FIXTURE: DONE; controls restored and lists removed." not in transcript:
        raise RuntimeError("Fixture did not restore its controls or remove its synthetic lists")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for item in ("code", "vars", "app", "fixture", "logs"):
        parser.add_argument(f"--{item}", required=True, type=Path)
    args = parser.parse_args()
    code, template, app, fixture = map(runner.regular_file, (args.code, args.vars, args.app, args.fixture))
    if (code.stat().st_size, template.stat().st_size) != (3653632, 540672):
        raise ValueError("Use split 4 MiB x64 OVMF CODE and VARS images")
    args.logs.mkdir(parents=True, exist_ok=True)
    prefixes = (*runner.CONSOLE_PREFIXES, "FORMSET:")
    direct = runner.run_vm(code, template, app, "direct", args.logs, prefixes)
    if "FORMSET: No publisher candidate; no export." not in direct or "FORMSET: Returning to caller." not in direct:
        raise RuntimeError("Unexpected stock OVMF baseline")
    check_fixture(runner.run_vm(code, template, fixture, "instrumented", args.logs, prefixes))
    print("PASS: uninstrumented OVMF and nine fixture cases with target, return, and call checks.")


if __name__ == "__main__":
    main()
