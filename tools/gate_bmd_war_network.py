#!/usr/bin/env python3
"""Writes the portals of the territorial war (step G1) into the client's gate table, src/bin/Data/gate.bmd.

The client decides by itself that the hero walks into a portal: it reads Data/Gate.bmd and sends the *index*
of the entry to the server (SendEnterGateRequest in CheckGate, ZzzInterface.cpp). The server only accepts the index
if it has an EnterGate with the same Number (OpenMU: WarGateHandlerPlugIn). So every portal of the server's
WarGateNetwork.cs needs an entry with the same index here, and the four old portals which the server closes
(Elbeland <-> Devias / Atlans) are switched off here so the client does not even try them.

The server file is the single source of truth: this script reads the table `Portals` and `ClosedEnterGateNumbers`
from WarGateNetwork.cs. Run it again after changing that file; it is idempotent.

    python tools/gate_bmd_war_network.py --server-file <OpenMU>/src/Persistence/Initialization/WarGateNetwork.cs
    python tools/gate_bmd_war_network.py --server-file ... --check     (only verifies, writes nothing; exit 1 if it differs)

Record layout (14 bytes, every record XOR-ed with FC CF AB repeating, see BuxConvert):
    Flag u8, Map u8, x1 u8, y1 u8, x2 u8, y2 u8, Target u16, Angle u8, pad u8, Level u16, MaxLevel u16
"""
import argparse
import re
import struct
import sys
from pathlib import Path

RECORD = 14
COUNT = 512  # MAX_GATES
KEY = (0xFC, 0xCF, 0xAB)
DEFAULT_GATE = Path(__file__).resolve().parent.parent / "src" / "bin" / "Data" / "gate.bmd"


def bux(record: bytes) -> bytes:
    return bytes(b ^ KEY[i % 3] for i, b in enumerate(record))


def read_table(path: Path):
    raw = path.read_bytes()
    if len(raw) != RECORD * COUNT:
        sys.exit(f"{path}: unexpected size {len(raw)} (expected {RECORD * COUNT})")
    entries = []
    for i in range(COUNT):
        flag, map_, x1, y1, x2, y2, target, angle, _pad, level, max_level = struct.unpack(
            "<BBBBBBHBBHH", bux(raw[i * RECORD:(i + 1) * RECORD]))
        entries.append(dict(flag=flag, map=map_, x1=x1, y1=y1, x2=x2, y2=y2, target=target, angle=angle, level=level, max=max_level))
    return entries


def write_table(path: Path, entries) -> None:
    out = bytearray()
    for e in entries:
        out += bux(struct.pack("<BBBBBBHBBHH", e["flag"], e["map"], e["x1"], e["y1"], e["x2"], e["y2"], e["target"], e["angle"], 0, e["level"], e["max"]))
    path.write_bytes(bytes(out))


def read_server_table(path: Path):
    text = path.read_text(encoding="utf-8")
    portals = []
    pattern = re.compile(r"new\((\d+), (\d+), new\((\d+), (\d+), (\d+), (\d+)\), (\d+), new\((\d+), (\d+), (\d+), (\d+)\), (\d+)\)")
    for m in pattern.finditer(text):
        n, from_map, ex1, ey1, ex2, ey2, to_map, ax1, ay1, ax2, ay2, level = map(int, m.groups())
        portals.append(dict(number=n, from_map=from_map, entrance=(ex1, ey1, ex2, ey2), to_map=to_map, arrival=(ax1, ay1, ax2, ay2), level=level))
    closed_match = re.search(r"ClosedEnterGateNumbers\s*=\s*\[([^\]]*)\]", text)
    closed = [int(x) for x in re.findall(r"\d+", closed_match.group(1))] if closed_match else []
    first_match = re.search(r"FirstNewEnterGateNumber\s*=\s*(\d+)", text)
    if not portals or not closed or not first_match:
        sys.exit(f"{path}: could not read the portal table (Portals / ClosedEnterGateNumbers / FirstNewEnterGateNumber)")
    return portals, closed, int(first_match.group(1))


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--server-file", required=True, type=Path, help="OpenMU WarGateNetwork.cs")
    ap.add_argument("--gate-bmd", type=Path, default=DEFAULT_GATE, help="the client's gate.bmd")
    ap.add_argument("--check", action="store_true", help="only verify")
    args = ap.parse_args()

    portals, closed, first_new = read_server_table(args.server_file)
    table = read_table(args.gate_bmd)
    wanted = [dict(e) for e in table]

    # the original table ends at 344: everything from the first new number must be free, or already be exactly our entry
    for p in portals:
        i = p["number"]
        if i < first_new or i >= COUNT:
            sys.exit(f"portal {i} is outside {first_new}..{COUNT - 1}")
        # Exit gates are flag 0 (spawn gate) or 2; the original table has some with y1 > y2, so compare the normalized rectangle.
        arrival_index = next((j for j, e in enumerate(table)
                              if e["flag"] in (0, 2) and e["map"] == p["to_map"]
                              and (min(e["x1"], e["x2"]), min(e["y1"], e["y2"]), max(e["x1"], e["x2"]), max(e["y1"], e["y2"])) == p["arrival"]), None)
        if arrival_index is None:
            sys.exit(f"portal {i}: no arrival entry on map {p['to_map']} with rectangle {p['arrival']} in {args.gate_bmd}")
        new = dict(flag=1, map=p["from_map"], x1=p["entrance"][0], y1=p["entrance"][1], x2=p["entrance"][2], y2=p["entrance"][3],
                   target=arrival_index, angle=0, level=p["level"], max=400)
        old = table[i]
        # an entry we wrote before (flag 1, same map and rectangle) may be updated, e.g. a new level\r\n        ours = old["flag"] == 1 and old["map"] == new["map"] and (old["x1"], old["y1"], old["x2"], old["y2"]) == (new["x1"], new["y1"], new["x2"], new["y2"])\r\n        if old != new and not ours and (old["flag"] != 0 or old["map"] != 0 or old["x1"] or old["y1"] or old["x2"] or old["y2"]):
            sys.exit(f"entry {i} of {args.gate_bmd} is already used by something else: {old}")
        wanted[i] = new

    for i in closed:
        wanted[i]["flag"] = 0

    if wanted == table:
        print("gate.bmd already has the war portal network.")
        return 0
    if args.check:
        changed = [i for i in range(COUNT) if wanted[i] != table[i]]
        print(f"gate.bmd differs from the server table at entries {changed}")
        return 1
    write_table(args.gate_bmd, wanted)
    changed = [i for i in range(COUNT) if wanted[i] != table[i]]
    print(f"gate.bmd updated: entries {changed} written to {args.gate_bmd}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
