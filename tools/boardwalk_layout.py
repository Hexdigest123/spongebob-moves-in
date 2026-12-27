"""Derive the debris maps in src/core/boardwalk.c from the supplied spreadsheets.

Debris.csv names the ten pieces (DID 2300-2309) and DebrisPlacement.csv puts 118
of them on slots 42-47, one 120x120 square per section. X runs from the shore to
the water, Y along the strip. A piece takes the cell under its center or, if that
is gone, the closest free one. The middle cell of every edge stays clear.
Exits with 1 if the maps in the source differ.
"""
import argparse
import csv
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[1]
SHEETS = ROOT / "assets/moves-in/source/obb/assets/Spreadsheets/export"
SIDE, SQUARE = 9, 120
CELLS = [(x, y) for y in range(SIDE) for x in range(SIDE)]
GATES = {(4, 0), (0, 4), (8, 4), (4, 8)}


def rows(path, key, first, last):
    with path.open(newline="", encoding="utf-8") as f:
        return [r for r in csv.DictReader(f) if r[key].isdigit() and first <= int(r[key]) <= last]


def connected(pieces):
    seen, todo = set(), [(0, 4)]
    while todo:
        x, y = cell = todo.pop()
        if cell in seen or cell in pieces or cell not in CELLS:
            continue
        seen.add(cell)
        todo += [(x+1, y), (x-1, y), (x, y+1), (x, y-1)]
    return GATES <= seen


def sections(sheets):
    size = {int(r["i:DID"]): (int(r["i:Width"]), int(r["i:Height"]))
            for r in rows(sheets / "Debris.csv", "i:DID", 2300, 2309)}
    result = [{} for _ in range(6)]
    placed = rows(sheets / "DebrisPlacement.csv", "i:Slot DID", 42, 47)
    for r in sorted(placed, key=lambda r: (int(r["i:Slot DID"]), int(r["i:ID"]))):
        section, did = int(r["i:Slot DID"])-42, int(r["i:Debris DID"])
        width, height = size[did]
        x = (int(r["i:Position X"])+width/2-1200)*SIDE/SQUARE
        y = (int(r["i:Position Y"])+height/2-240-SQUARE*section)*SIDE/SQUARE
        pieces = result[section]
        free = [c for c in CELLS if c not in pieces and c not in GATES]
        cell = min(free, key=lambda c: ((c[0]+.5-x)**2+(c[1]+.5-y)**2, c[1], c[0]))
        pieces[cell] = did-2300
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("sheets", nargs="?", type=Path, default=SHEETS, help="folder with the two CSV files")
    lines = []
    for number, pieces in enumerate(sections(parser.parse_args().sheets), 1):
        if not connected(pieces):
            sys.exit(f"Section {number} can't be crossed")
        print(f"Section {number}: {len(pieces)} pieces")
        for y in range(SIDE):
            lines.append("".join(str(pieces.get((x, y), ".")) for x in range(SIDE)))
            print("  " + lines[-1])
    source = (ROOT / "src/core/boardwalk.c").read_text(encoding="utf-8")
    if re.findall(r'^ +"([.0-9]{9})"', source, re.M) != lines:
        sys.exit("src/core/boardwalk.c has different maps")


main()
