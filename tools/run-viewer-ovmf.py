"""Exercise RavenUMA with the native OVMF browser and a synthetic FormSet."""

import argparse
import re
from selectors import DefaultSelector, EVENT_READ
import time
from pathlib import Path

from importlib import import_module

ovmf = import_module("run-ovmf")


def interact(process, raw_path):
    deadline = time.monotonic() + 70
    with DefaultSelector() as serial, raw_path.open("wb") as output:
        serial.register(process.stdout, EVENT_READ)
        data = bytearray()
        cursor = 0

        def read_until(pattern):
            nonlocal cursor
            while process.poll() is None and time.monotonic() < deadline:
                clean = ovmf.ANSI.sub("", data.decode("utf-8", errors="replace"))
                match = re.search(pattern, clean[cursor:])
                if match:
                    cursor += match.end()
                    return
                if not serial.select(timeout=0.15):
                    continue
                chunk = process.stdout.read(32768)
                if not chunk:
                    break
                data.extend(chunk)
                output.write(chunk)
                output.flush()
            raise RuntimeError(f"Missing serial marker {pattern!r}. See {raw_path}")

        def key(code):
            time.sleep(0.30)
            process.stdin.write(code)

        def subpage(case, entry="Lab checkbox"):
            read_until(f"OVMFVIEW: CASE {case}")
            read_until("Open LAB subpage")
            key(b"\r")
            read_until("RavenUMA LAB subpage")
            read_until(entry)

        for case in ("navigate", "open-hook"):
            subpage(case)
            key(b"\x1b")
            read_until("Open LAB subpage")
            key(b"\x1b")
        subpage("apply")
        key(b" ")
        key(b"\x1b[B")
        key(b"\r")
        key(b"\x1b")
        read_until("Open LAB subpage")
        key(b"\x1b")
        subpage("reset", "Request lab reset")
        key(b"\r")
        read_until("OVMFVIEW: DONE")
        read_until(r'BdsDxe: starting Boot[0-9A-Fa-f]{4} "UiApp"')


def check_results(transcript):
    expected = {
        "no-publisher": (0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x800000000000000E),
        "wrong-guid": (0, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x800000000000000E),
        "ambiguous": (0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x8000000000000021),
        "navigate": (1, 1, 2, 0, 1, 0, 0, 1, 1, 1, 0, 0, 0, 0, 0, 0),
        "open-hook": (1, 1, 2, 0, 1, 0, 0, 1, 1, 1, 0, 0, 0, 1, 0, 0),
        "apply": (1, 1, 2, 0, 1, 1, 1, 2, 2, 3, 2, 2, 0, 0, 0, 0),
        "reset": (1, 1, 2, 0, 0, 0, 0, 1, 1, 2, 1, 1, 1, 1, 0, 0),
    }
    parts = re.split(r"^OVMFVIEW: CASE (\S+)\n", transcript, flags=re.MULTILINE)
    if parts[1::2] != list(expected) or "OVMFVIEW: DONE." not in transcript:
        raise RuntimeError("Missing, duplicated or misordered native browser cases")
    for name, section in zip(parts[1::2], parts[2::2]):
        counters = re.findall(r"^OVMFVIEW: send/[^ ]+ ([0-9 ]+)$", section, re.MULTILINE)
        actual = tuple(map(int, counters[0].split())) if len(counters) == 1 else ()
        if actual != expected[name]:
            raise RuntimeError(f"{name}: unexpected call counts and status {actual}")
        actions = re.findall(r"^VIEWER: ActionRequest (\S+)$", section, re.MULTILINE)
        expected_actions = (["1"] if name == "reset" else
                            ["0"] if name in ("navigate", "open-hook", "apply") else [])
        if actions != expected_actions or "VIEWER: Returning to caller." not in section:
            raise RuntimeError(f"{name}: unexpected browser action or missing return")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("code", "vars", "fixture", "logs"):
        parser.add_argument(f"--{name}", required=True, type=Path)
    args = parser.parse_args()
    code, template, fixture = map(ovmf.regular_file, (args.code, args.vars, args.fixture))
    if (code.stat().st_size, template.stat().st_size) != (3653632, 540672):
        raise ValueError("Use split 4 MiB x64 OVMF CODE and VARS images")
    args.logs.mkdir(parents=True, exist_ok=True)
    transcript = ovmf.run_vm(code, template, fixture, "viewer", args.logs,
                             ("BdsDxe:", "OVMFVIEW:", "VIEWER:"), interact)
    check_results(transcript)
    print(transcript, end="")
    print("PASS: native OVMF browser, instrumented callbacks, write guards and firmware return.")


if __name__ == "__main__":
    main()
