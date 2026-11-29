"""Generate small, synthetic HII lists for the native guest browser."""

from pathlib import Path
import struct
import sys
from uuid import UUID

CBS = UUID("b04535e3-3004-4946-9eb7-149428983053")
STORAGE = UUID("b55da42b-8097-46eb-a5c6-026645ed50a5")
STRINGS = (
    "RavenUMA LAB start", "Synthetic and confined to this VM",
    "Open LAB subpage", "RavenUMA LAB subpage", "Lab checkbox",
    "Apply lab value", "Request lab reset", "English",
)


def u16(*values):
    return struct.pack("<" + "H" * len(values), *values)


def package(kind, content):
    return struct.pack("<I", (kind << 24) | (len(content) + 4)) + content


def opcode(kind, payload=b"", scope=False):
    return bytes([kind, (len(payload) + 2) | (0x80 if scope else 0)]) + payload


def question(title, number, storage=0, flags=0):
    return u16(title, 2, number, storage, 0) + bytes([flags])


def forms(guid, mode):
    end = opcode(0x29)
    items = opcode(0x0e, guid.bytes_le + u16(1, 2) + bytes([0]), scope=True)
    items += opcode(0x24, STORAGE.bytes_le + u16(1, 1) + b"RavenViewerLab\x00")
    items += opcode(0x01, u16(0x7000, 1), scope=True)
    items += opcode(0x0f, question(3, 1) + u16(0x7001)) + end
    items += opcode(0x01, u16(0x7001, 4), scope=True)
    if mode != "reset":
        items += opcode(0x06, question(5, 2, storage=1, flags=4) + bytes([0]))
    if mode == "apply":
        items += opcode(0x0c, question(6, 3, flags=4))
    if mode == "reset":
        items += opcode(0x0c, question(7, 4, flags=4))
    return package(2, items + end + end)


def strings():
    language = b"en-US\x00"
    header_size = 46 + len(language)
    header = struct.pack("<II", header_size, header_size) + bytes(32) + u16(8) + language
    texts = b"".join(b"\x14" + text.encode("utf-16-le") + b"\x00\x00" for text in STRINGS)
    return package(4, header + texts + bytes([0]))


def package_list(mode, unique, guid=CBS):
    contents = forms(guid, mode) + strings() + package(0xdf, b"")
    list_guid = UUID(int=unique)
    return list_guid.bytes_le + struct.pack("<I", 20 + len(contents)) + contents


def main():
    cases = (
        ("navigation", package_list("normal", 1)),
        ("apply", package_list("apply", 2)),
        ("reset", package_list("reset", 3)),
        ("different", package_list("normal", 4, guid=UUID(int=5))),
    )
    with Path(sys.argv[1]).open("w", encoding="ascii") as output:
        for name, data in cases:
            print(f"static const uint8_t {name}_list[] = {{", file=output)
            for start in range(0, len(data), 12):
                print("    " + ", ".join(f"0x{x:02x}" for x in data[start:start+12]) + ",", file=output)
            print("};", file=output)


if __name__ == "__main__":
    main()
