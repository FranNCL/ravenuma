"""Run the x64 enumerator and its independent HII fixture under stock OVMF."""

import argparse
import re
from pathlib import Path
import shutil
import stat
import subprocess
import tempfile
import time

ANSI = re.compile(r"\x1b\[[0-?]*[ -/]*[@-~]")
RETURN_TO_FIRMWARE = re.compile(rb'BdsDxe: starting Boot[0-9A-Fa-f]{4} "UiApp"')
CONSOLE_PREFIXES = (
    "BdsDxe:", "FIXTURE:", "DLMVA", "HII lists", "Matches:",
    "Expected FormSet", "B04535", "Returning", "AMD CBS",
)


def regular_file(path):
    path = Path(path).resolve(strict=True)
    if not stat.S_ISREG(path.stat().st_mode) or "," in str(path):
        raise ValueError(f"Expected an ordinary file without commas: {path}")
    return path


def run_vm(code, template, application, name, logs, prefixes=CONSOLE_PREFIXES, interact=None):
    # Fixed local files keep QEMU away from device nodes and host EFI state.
    with tempfile.TemporaryDirectory(prefix="raven-uma-", dir="/tmp") as directory:
        scratch = Path(directory)
        nvram = scratch / "vars.fd"
        disk = scratch / "boot.img"
        console = scratch / "serial.raw"
        shutil.copyfile(template, nvram)
        with disk.open("xb") as image:
            image.truncate(16 * 1024 * 1024)
        subprocess.run(["mformat", "-i", disk, "::"], check=True)
        subprocess.run(["mmd", "-i", disk, "::/EFI", "::/EFI/BOOT"], check=True)
        subprocess.run(["mcopy", "-i", disk, application, "::/EFI/BOOT/BOOTX64.EFI"], check=True)
        command = [
            "qemu-system-x86_64", "-machine", "q35,usb=off", "-accel", "tcg,thread=single",
            "-smp", "1", "-m", "128", "-no-user-config", "-nodefaults", "-display", "none",
            "-monitor", "none", "-nic", "none", "-no-reboot",
            "-drive", f"if=pflash,format=raw,unit=0,file={code},readonly=on",
            "-drive", f"if=pflash,format=raw,unit=1,file={nvram},readonly=on",
            "-drive", f"if=none,format=raw,file={disk},readonly=on,id=testdisk",
            "-device", "virtio-blk-pci,drive=testdisk,bootindex=1",
        ]
        if interact is None:
            command += ["-serial", f"file:{console}"]
        else:
            command += ["-serial", "stdio"]
        with (logs / f"{name}.qemu.txt").open("wb") as errors:
            io = ({"stdin": subprocess.PIPE, "stdout": subprocess.PIPE, "stderr": errors,
                   "bufsize": 0} if interact is not None else
                  {"stdout": errors, "stderr": subprocess.STDOUT})
            process = subprocess.Popen(command, **io)
            try:
                if interact is not None:
                    interact(process, logs / f"{name}.serial.raw")
                    console = logs / f"{name}.serial.raw"
                deadline = time.monotonic() + 65
                while process.poll() is None and time.monotonic() < deadline:
                    if console.exists() and RETURN_TO_FIRMWARE.search(console.read_bytes()):
                        break
                    time.sleep(0.2)
            finally:
                if process.poll() is None:
                    process.terminate()
                    try:
                        process.wait(timeout=3)
                    except subprocess.TimeoutExpired:
                        process.kill()
                        process.wait()
                if interact is not None:
                    process.stdin.close()
                    process.stdout.close()
        raw = console.read_text(encoding="utf-8", errors="replace") if console.exists() else ""
        clean = ANSI.sub("", raw)
        lines = [line.strip() for line in clean.splitlines()
                 if line.strip().startswith(prefixes)]
        transcript = "\n".join(lines) + "\n"
        (logs / f"{name}.txt").write_text(transcript, encoding="utf-8")
        if not re.search(r'BdsDxe: starting Boot[0-9A-Fa-f]{4} "UiApp"', transcript):
            raise RuntimeError(f"{name} did not return to UiApp; see {logs}")
        if nvram.read_bytes() != template.read_bytes():
            raise RuntimeError(f"{name} modified its read-only virtual variable image")
        return transcript


def result(transcript):
    lists = re.search(r"HII lists with forms: (\d+)", transcript)
    matches = re.search(r"Matches: (\d+)  Lists without inspectable owner path: (\d+)", transcript)
    if not lists or not matches:
        raise RuntimeError("The transcript has no complete enumerator result")
    return int(lists[1]), int(matches[1]), int(matches[2])


def check_results(direct, instrumented):
    baseline, separator, positive = instrumented.partition("FIXTURE: POSITIVE START")
    direct_count, direct_matches, direct_unresolved = result(direct)
    if not separator or direct_matches or result(baseline) != result(direct):
        raise RuntimeError("The direct and instrumented baseline results differ or match CBS")
    if result(positive) != (direct_count + 3, 1, direct_unresolved + 1):
        raise RuntimeError("Unexpected result for the three synthetic HII lists")
    for case in (baseline, positive):
        if not all(marker in case for marker in (
            "FIXTURE: four guard slots calibrated", "FIXTURE: StartImage returned status=0",
            "counts 0 0 0 0 0 0 0",
        )):
            raise RuntimeError("A fixture run failed, or a forbidden callback was invoked")
    if "FIXTURE: DONE" not in positive:
        raise RuntimeError("The fixture did not finish and restore its controls")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("code", "vars", "app", "fixture", "logs"):
        parser.add_argument(f"--{name}", required=True, type=Path)
    args = parser.parse_args()
    code, template, app, fixture = map(regular_file, (args.code, args.vars, args.app, args.fixture))
    if (code.stat().st_size, template.stat().st_size) != (3653632, 540672):
        raise ValueError("Use the distribution's split 4 MiB x64 OVMF CODE and VARS images")
    args.logs.mkdir(parents=True, exist_ok=True)
    direct = run_vm(code, template, app, "direct", args.logs)
    instrumented = run_vm(code, template, fixture, "instrumented", args.logs)
    check_results(direct, instrumented)
    print("PASS: OVMF baseline, synthetic publisher, ownerless list, return and call guards.")


if __name__ == "__main__":
    main()
