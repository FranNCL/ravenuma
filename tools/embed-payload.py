"""Embed the byte-for-byte test subject in a separate EFI test launcher."""

from pathlib import Path
import sys


def main():
    app, header = map(Path, sys.argv[1:])
    payload = app.read_bytes()
    rows = [
        "    " + ", ".join(f"0x{byte:02x}" for byte in payload[start:start + 16]) + ","
        for start in range(0, len(payload), 16)
    ]
    declaration = "static const unsigned char payload[] __attribute__((aligned(16)))"
    header.write_text(declaration + " = {\n" + "\n".join(rows) + "\n};\n", encoding="ascii")


if __name__ == "__main__":
    main()
