"""Rebuild the food page's pictures from the local import with Pillow.

docs/food.html looks its pictures up by position: first every supplied ID in
its tables in ascending order, then the residents' names from A to Z. Run this
again after adding a line to one of the tables. Changing or moving lines is fine.
"""
import argparse
import csv
import re
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
PITCH, COLUMNS = 132, 16  # the largest dish is 128 pixels wide
HEAD = 104
XP = 5
# Ketchup, Peppermint and The Apple Fancyson: cut off a strip of the neighboring frame.
CROPS = {94: (0, 0, 120, 128), 9116: (8, 0, 128, 128), 80016: (0, 0, 128, 120)}

# Portrait, then the left edge, top edge and side of the square around the head.
HEADS = {
    "SpongeBob": ("spongebob/SpongeBob", 10, 18, 104),
    "Patrick": ("patrick/Patrick_Neutral", 16, 38, 104),
    "Squidward": ("squidward/Squidward", -8, 0, 80),
    "Mr. Krabs": ("mr-krabs/MrKrabs", 14, 48, 104),
    "Sandy": ("sandy/Sandy", 28, 0, 104),
    "Plankton": ("plankton/Plankton_Neutral", 14, 82, 104),
    "Pearl": ("pearl/PearlKrabs", 62, 0, 194),
    "Mrs. Puff": ("mrs-puff/MrsPuff", 12, 22, 104),
    "Larry": ("larry/Larry", 60, 0, 170),
    "King Neptune": ("king-neptune/Neptune", 26, 0, 104),
    "Man Ray": ("man-ray/ManRay", 10, 2, 104),
    "Gene Scallops": ("gene/GeneScallops", 8, 10, 104),
    "Squilliam": ("squilliam/Squilliam", -8, 0, 80),
    "Officer Sage": ("desktop/officer-sage-portrait.png", 0, 2, 104),
    "Officer Coral": ("desktop/officer-coral-portrait.png", 8, 6, 104),
    "Dave": ("dave/Dave", 18, 6, 104),
    "Judy": ("judy/Judy", 18, 0, 104),
    "Harry": ("harry/Harry", 20, 4, 104),
    "Frank": ("frank/Frank", 20, 0, 104),
    "Martha": ("martha/Martha", 18, 0, 104),
    "Tommy": ("tommy/Tommy", 20, 6, 104),
    "Bill": ("bill/Bill", -10, 0, 84),
    "Red T119C": ("characters/toasterbot-red/portraits/Portrait_RobotMinion_Red.png", 0, 0, 256),
    "Green T119A": ("characters/toasterbot-green/portraits/Portrait_RobotMinion_Green.png", 0, 0, 256),
    "Blue T119B": ("characters/toasterbot-blue/portraits/Portrait_RobotMinion_Blue.png", 0, 0, 256),
    "Kevin": ("kevin/Kevin", -20, 20, 104),
    "Reg": ("reg/Reg", 18, 0, 104),
    "John": ("john/John", 20, 0, 104),
    "Susie": ("susie/Susie", 18, 0, 104),
    "Tyler": ("tyler/Tyler", 18, 6, 104),
    "Sophie": ("sophie/Sophie", 18, 0, 104),
    "Lenny": ("lenny/Lenny", -10, 0, 84),
    "Bob": ("bob/Bob", 20, 6, 104),
    "Old Man Jenkins": ("hillbilly-fish/HillBilly", 18, 4, 104),
    "Angler Fish": ("angler-fish/AnglerFish", 10, 32, 104),
    "Slasher McGee": ("characters/slasher-mcgee/obb/portraits/PortraitSlasherMcGee.png", 24, 0, 104),
}


def head(name, source):
    key, left, top, side = HEADS[name]
    if key.startswith("desktop/"):
        path = ROOT / "assets" / key
    elif key.endswith(".png"):
        path = source / key
    else:
        folder, file = key.split("/")
        path = source / f"characters/{folder}/obb/portraits/Portrait_{file}.png"
    with Image.open(path) as image:
        image = image.convert("RGBA").crop((left, top, left + side, top + side))
    # Most heads are cut out at their own size, which also compresses best.
    return image if side == HEAD else image.resize((HEAD, HEAD), Image.Resampling.LANCZOS)


def pictures(source):
    """Supplied ID to picture file, from Resources.csv and the catalog."""
    with (source / "catalog/files.tsv").open(encoding="utf-8") as file:
        frames = {}
        for row in csv.DictReader(file, delimiter="\t"):
            if "/frames/" in row["path"] and "/obb/" not in row["path"]:
                frames.setdefault(row["path"].rsplit("/", 1)[1], row["path"])
    sheet = source / "source/obb/assets/Spreadsheets/export/Resources.csv"
    with sheet.open(encoding="utf-8-sig", newline="") as file:
        rows = list(csv.reader(file))
    # Line 1 reads type:Header, line 2 holds the internal field names.
    names = [cell.split(":")[-1].strip() for cell in rows[0]]
    did, texture = names.index("DID"), names.index("Texture")
    return {int(row[did]): source / frames[row[texture]] for row in rows[2:]
            if row[did].strip() and row[texture] in frames}


def food(number, path):
    with Image.open(path) as image:
        image = image.convert("RGBA").crop(CROPS.get(number, (0, 0, *image.size)))
    return image.crop(image.getbbox())


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--source", type=Path, default=ROOT / "assets/moves-in", help="the full local import")
    source = parser.parse_args().source
    page = (ROOT / "docs/food.html").read_text(encoding="utf-8")
    ids = [int(n) for n in re.findall(r"^  \['(?:yes|part|no)',(\d+),", page, re.M)]
    names = re.findall(r"^  \['(?:here|soon)','([^']+)'", page, re.M)
    if len(set(ids)) != len(ids) or set(names) != set(HEADS):
        raise SystemExit(f"Check the tables in docs/food.html: {len(ids)} IDs, {set(names) ^ set(HEADS)}")
    files = pictures(source)
    cells = [food(n, files[n]) for n in sorted([*ids, XP])] + [head(name, source) for name in sorted(names)]
    sheet = Image.new("RGBA", (COLUMNS * PITCH, -(-len(cells) // COLUMNS) * PITCH))
    for slot, image in enumerate(cells):
        sheet.alpha_composite(image, (slot % COLUMNS * PITCH + (PITCH - image.width) // 2,
                                      slot // COLUMNS * PITCH + (PITCH - image.height) // 2))
    sheet.save(ROOT / "docs/food-icons.png", optimize=True)
    print(f"{len(cells)} pictures, {sheet.width}x{sheet.height}")
