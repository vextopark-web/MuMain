#!/usr/bin/env python3
"""Writes the option jewels of the war (step G7) into the client's item tables, src/bin/Data/Local/<language>/item.bmd.

The server (OpenMU, src/DataModel/Configuration/Items/WarJewelCatalog.cs) creates 33 new items in the group 14, numbers 120 to 161 (7 basic, 24 excellent,
2 ancient option jewels). The client has to know them, or it draws nothing for the item and shows no name: every item needs a record in item.bmd at the index
group * 512 + number. The record of each new jewel is a copy of the Jewel of Bless (1x1, no requirements), with the name of the jewel in plain ASCII (the files of the other languages keep their own names for the old items); the model and the icon are the
ones of the Jewel of Bless as well (the item index is the one of the model), so the new jewels look like it until someone draws their own.

The server file is the single source of truth: this script reads the catalog from WarJewelCatalog.cs. Run it again after the catalog changes; it is idempotent.

    python tools/item_bmd_war_jewels.py --server-file <OpenMU>/src/DataModel/Configuration/Items/WarJewelCatalog.cs
    python tools/item_bmd_war_jewels.py --server-file ... --check     (only verifies, writes nothing; exit 1 if it differs)

File layout (see ItemDataLoader.cpp, DataFileIO.cpp, ItemStructs.h): MAX_ITEM (8192) records, then a DWORD checksum. The record is a name (30 bytes in the S6E3 format, 50 in the
current one) followed by the fields of the item; every record is XOR-ed with FC CF AB repeating (BuxConvert), and the checksum (key 0xE2F1) is made over the encrypted buffer.
"""
import argparse
import re
import struct
import sys
from pathlib import Path

MAX_ITEM = 16 * 512
KEY = (0xFC, 0xCF, 0xAB)
CHECKSUM_KEY = 0xE2F1
GROUP = 14
TEMPLATE_INDEX = GROUP * 512 + 13
ROMAN = ["I", "II", "III", "IV", "V", "VI"]
DATA = Path(__file__).resolve().parent.parent / "src" / "bin" / "Data" / "Local"


def bux(data):
    """BuxConvert: XOR with FC CF AB repeating, the same call encrypts and decrypts."""
    return bytes(b ^ KEY[i % 3] for i, b in enumerate(data))


def checksum(buffer, key=CHECKSUM_KEY):
    """GenerateCheckSum2 of the client."""
    result = (key << 9) & 0xFFFFFFFF
    size = len(buffer)
    checked = 0
    while checked <= size - 4:
        temp = struct.unpack_from("<I", buffer, checked)[0]
        if (checked // 4 + key) % 2 == 0:
            result ^= temp
        else:
            result = (result + temp) & 0xFFFFFFFF
        if checked % 16 == 0:
            result ^= ((key + result) & 0xFFFFFFFF) >> ((checked // 4) % 8 + 1)
        checked += 4
    return result & 0xFFFFFFFF


def read_catalog(server_file):
    """The jewels of the server catalog: [(item number, name)]."""
    text = Path(server_file).read_text(encoding="utf-8-sig")
    jewels = []
    for m in re.finditer(r'new\((\d+), "([^"]+)", WarJewelKind\.(?:Basic|Ancient)', text):
        jewels.append((int(m.group(1)), m.group(2)))
    for m in re.finditer(r'AddExcellent\(list, (\d+), "(\w+)"', text):
        for i in range(6):
            jewels.append((int(m.group(1)) + i, f"Excellent {m.group(2)} {ROMAN[i]}"))
    jewels.sort()
    if len(jewels) != 33 or len({n for n, _ in jewels}) != 33:
        sys.exit(f"the catalog should have 33 jewels, found {len(jewels)}")
    return jewels


def process(path, jewels, check):
    raw = path.read_bytes()
    body = len(raw) - 4
    if body <= 0 or body % MAX_ITEM:
        sys.exit(f"{path}: the size {len(raw)} does not fit {MAX_ITEM} records and a checksum")
    size = body // MAX_ITEM
    name_len = 30 if size == 84 else 50 if size == 104 else None
    if name_len is None:
        sys.exit(f"{path}: unknown record size {size}")
    buffer = bytearray(raw[:body])
    stored = struct.unpack_from("<I", raw, body)[0]
    if checksum(bytes(buffer)) != stored:
        sys.exit(f"{path}: the checksum of the file is wrong before any change")

    def record(index):
        return bytearray(bux(bytes(buffer[index * size:(index + 1) * size])))

    template = record(TEMPLATE_INDEX)
    template_name = bytes(template[:name_len]).split(b"\0")[0].decode("latin-1")
    if template[name_len + 0:name_len + 1] is None or all(b == 0 for b in template[:name_len]):
        sys.exit(f"{path}: the template record {TEMPLATE_INDEX} (the Jewel of Bless) is empty")

    changed = 0
    for number, name in jewels:
        index = GROUP * 512 + number
        new = bytearray(template)
        new[:name_len] = name.encode("latin-1").ljust(name_len, b"\0")[:name_len]
        encrypted = bux(bytes(new))
        if bytes(buffer[index * size:(index + 1) * size]) != encrypted:
            changed += 1
            buffer[index * size:(index + 1) * size] = encrypted

    if check:
        return changed
    if changed:
        path.write_bytes(bytes(buffer) + struct.pack("<I", checksum(bytes(buffer))))
    return changed


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--server-file", required=True)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    jewels = read_catalog(args.server_file)
    files = sorted(set(DATA.glob("*/item.bmd")) | set(DATA.glob("*/Item.bmd")) | set(DATA.glob("Item.bmd")) | set(DATA.glob("item.bmd")))
    if not files:
        sys.exit(f"no item.bmd under {DATA}")
    differs = 0
    for path in files:
        changed = process(path, jewels, args.check)
        print(f"{path.relative_to(DATA.parent.parent.parent.parent)}: {changed} of {len(jewels)} records {'differ' if args.check else 'written'}")
        differs += changed
    if args.check and differs:
        sys.exit(1)


if __name__ == "__main__":
    main()
