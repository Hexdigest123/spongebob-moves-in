"""Turn the supplied Patchy town into src/core/patchy_town.c and assets/desktop/patchy-town.png.

source/obb/assets/PatchyTown/game.json lists what stands where, the spreadsheets
give names and sizes. Both supplied axes point away from the viewer, so the town
is turned by 180 degrees to fit the game's grid; nothing is mirrored.
Things the game draws already use their kind from src/catalog.h. Everything else
gets its supplied town picture, cropped and scaled to twice its size in town.
Needs the full library, and Pillow. The same input always gives the same output.
"""
import argparse
import csv
import html
import json
from pathlib import Path
import re

from PIL import Image

UNIT = 20            # Supplied position units per cell
SECTOR = 6           # Cells per side of a supplied parcel
SCALE = .36          # Town pixels per picture pixel, the median of src/catalog.c
DETAIL = 2           # Atlas pixels per town pixel, for the closest zoom
ATLAS = 2048, 4096    # Widest and tallest
TABLES = "CharacterBuildings", "RentOnlyBuildings", "Shops", "Trees", "Decorations", "Annexes"
FRAMES = "shared/frames/"
FISH = FRAMES + "building_accents/FishHouse"

# Town pictures whose file isn't named after the shop icon.
PICTURES = {
    1003: "characters/mrs-puff/frames/building/MrsPuffsHouse.png",
    1012: "characters/kevin/frames/building/JellySpottersStand.png",
    1013: "characters/pearl/frames/building/MrKrabsHouse.png",
    1016: "characters/squidward/frames/building/EasterIslandHouse.png",
    1017: "characters/patrick/frames/building/PatricksRock.png",
    1019: "characters/sandy/frames/building/Treedome.png",
    1023: FISH + "1_Rust.png", 1025: "characters/squilliam/frames/building/SquilliamsHouse.png",
    1027: FRAMES + "debrisdeco/GardenPlot_Blank.png", 1031: FISH + "2_Green.png",
    1050: FISH + "3_Yellow.png", 1051: FISH + "5_Purple.png", 1102: FRAMES + "building/SeedShop.png",
    9035: FRAMES + "building/RibEyeShack.png", 9036: FRAMES + "building/FortuneTellerTent.png",
    9000: FISH + "5_Yellow.png", 9001: FISH + "3_LightBlue.png", 9002: FISH + "4_Green.png",
    9003: FISH + "3_Orange.png", 9004: FISH + "4_LightBlue.png", 9005: FISH + "2_Red.png",
    9006: FISH + "1_Mustard.png", 9009: FISH + "2_Purple.png",
    9043: FRAMES + "building/sbmi_holiday_ToyFactory_Snowy.png",
    9045: FRAMES + "building/sbmi_holiday_SpiceShackSnowy_4.png",
    9046: FRAMES + "building/sbmi_holiday_TreatShop_3.png",
    9047: FRAMES + "building/LoadingDock&Vechicle_Origin.png",
    20070: FRAMES + "debrisdeco/HolidayCandleInBellJar.png",
    20409: "characters/larry/frames/building/LarrysFloatingSwimmingPool.png",
}
# Kinds with a drawing of their own instead of a supplied town picture.
KINDS = {
    1022: "DAVE_HOME", 20046: "JACK_LANTERN", 20202: "THE_MITTEN", 20212: "SAUCER_RIDE", 20213: "MERRY_GO_ROUND",
    20216: "HEART_A_WHIRL", 20401: "CLIMBING_WALL", 20402: "KARATE_DOJO", 20403: "COLISEUM", 20404: "TETHERBALL",
    20405: "VOLLEYBALL_COURT", 20406: "SPIN_CLASS", 20407: "HALF_PIPE", 20408: "DANCE_STUDIO", 20409: "SWIMMING_POOL",
}
# The two rides of the boardwalk aren't in the catalog.
RIDES = {20214: "FERRIS_WHEEL", 20217: "ROLLERCOASTER"}
# Slivers of the neighboring picture that the supplied crops include.
ERASE = {20052: [(172, 0, 203, 4)], 20093: [(0, 0, 74, 1), (0, 0, 29, 4)]}
# Town width in pixels and how far the picture reaches below the footprint's
# center, where the common scale or the rule in stand() doesn't fit.
FIT = {}
# Supplied unit numbers of residents the game has. The heroes stay at home.
RESIDENTS = {
    3005: "KRABS", 1: "SPONGEBOB", 23: "DAVE", 2: "PATRICK", 3016: "SQUIDWARD", 3006: "SANDY", 3020: "JUDY",
    3019: "HARRY", 3013: "LARRY", 3014: "PUFF", 3003: "OFFICER_TALL", 3001: "NEPTUNE", 3004: "PEARL",
    3011: "GENE", 3010: "MAN_RAY", 3033: "FRANK", 3032: "MARTHA", 3030: "TOMMY", 3034: "BILL",
    3017: "SQUILLIAM", 3012: "KEVIN", 3015: "REG", 30321: "JOHN", 3031: "SUSIE", 231: "TYLER",
    30201: "SOPHIE", 30341: "LENNY", 30301: "BOB",
}
CHESTS = 12

# Speakers and expressions for the supplied quest lines. 2401 skips IDs 7 and 8.
PATCHY = "Patchy the Pirate", "PATCHY_EXCITED"
POTTY = "Potty the Parrot", "POTTY_EXCITED"
BORED = "Potty the Parrot", "POTTY_BORED"
TALKS = {
    "invitation": (2400, [(1, PATCHY), (2, POTTY), (3, PATCHY), (4, POTTY), (5, PATCHY)]),
    "arrival": (2401, [(1, PATCHY), (2, POTTY), (3, PATCHY), (4, POTTY), (5, PATCHY), (6, BORED), (9, PATCHY)]),
    "homecoming": (2402, [(1, PATCHY)]),
}


def conversation(texts, quest, lines):
    for n, (speaker, face) in lines:
        text = texts[f"!!QUEST_ID{quest}_TEXT{n}"].replace("||", " ").replace("tap the Home", "click the Home")
        # Keep the last invitation's two paragraphs on separate pages.
        pages = text.splitlines() if (quest, n) == (2400, 5) else [text]
        for page in pages:
            if page.strip():
                yield speaker, face, " ".join(page.split())


def rows(path):
    with path.open(newline="", encoding="utf-8-sig") as f:
        return list(csv.DictReader(f))


def number(text):
    return int(text) if (text or "").isdigit() else None


class Supplied:
    def __init__(self, library):
        self.library = library
        sheets = library / "source/obb/assets/Spreadsheets/export"
        self.farm = json.loads((library / "source/obb/assets/PatchyTown/game.json").read_text(encoding="utf-8"))["farm"]
        self.info = {}
        for table in TABLES:
            for r in rows(sheets / f"{table}.csv"):
                did = number(r["i:DID"])
                if did is not None:
                    self.info.setdefault(did, (r["s:Name"], int(r["i:Width"]) // UNIT, int(r["i:Height"]) // UNIT, r["s:Portrait"]))
        self.parcels = {}
        for r in rows(sheets / "TerrainSlots.csv"):
            did = number(r["i:DID"])
            if did is not None and number(r["i:Sector Row"]) is not None:
                self.parcels.setdefault(did, []).append((int(r["i:Sector Column"]), int(r["i:Sector Row"]), r["i:Is Boardwalk"] == "1"))
        texts = (library / "data/localization-data/EN_Sheet1.xml").read_text(encoding="utf-8")
        self.texts = {k.strip(): html.unescape(v) for k, v in re.findall(r'<entry name="([^"]*)">([^<]*)<', texts)}
        self.files = {}
        for p in sorted(library.glob("**/frames/**/*.png")):
            self.files.setdefault(p.name.lower(), p.relative_to(library).as_posix())

    def name(self, did):
        text = self.texts[self.info[did][0].strip()]
        text = re.sub(r"\s+", " ", text.replace("|", " ")).strip()
        return re.sub(r"\s*~\d+(?:\.\d+)?$", "", text)  # Label scale in the source UI

    def picture(self, did):
        if did in PICTURES:
            return PICTURES[did]
        stem = re.sub(r"(_portrait|_icon|_origin)?\.png$", "", self.info[did][3].lower())
        stem = re.sub(r"^icon_", "", stem)
        return self.files.get(stem + ".png") or self.files.get(self.info[did][3].lower())


def catalog(root):
    """Kinds by the picture they use, and the names of all kinds and residents."""
    source = (root / "src/catalog.c").read_text(encoding="utf-8")
    kinds = {}
    for kind, picture in re.findall(r'\[(\w+)\] = \{"[^"]+", "([^"]+)"', source):
        kinds.setdefault(picture, kind)
    names = set(re.findall(r"\b[A-Z][A-Z_0-9]+\b", re.search(r"typedef enum \{(.*?)\} Kind;", (root / "src/catalog.h").read_text(encoding="utf-8"), re.S)[1]))
    cast = re.search(r"typedef enum \{ (KRABS.*?)RESIDENT_COUNT", (root / "src/core/day.h").read_text(encoding="utf-8"), re.S)[1]
    return kinds, names, re.findall(r"\w+", cast)


def stand(image):
    """Where the picture touches the ground: left and right end of its lowest band."""
    alpha = image.getchannel("A").point(lambda v: 255 if v > 60 else 0)
    w, h = image.size
    box = alpha.crop((0, max(0, int(h - w * .18)), w, h)).getbbox()
    return (box[0], box[2]) if box else (0, w)


def behind(a, b):
    back = a["x"] + a["w"] <= b["x"] or a["y"] + a["h"] <= b["y"]
    return back and not (b["x"] + b["w"] <= a["x"] or b["y"] + b["h"] <= a["y"])


def back_to_front(things):
    todo, out = list(things), []
    while todo:
        # Something with nothing behind it; the one farthest away first. A cycle
        # can't be drawn correctly anyway, so it gives way to the distance too.
        far = min(todo, key=lambda t: (sum(behind(o, t) for o in todo if o is not t), 2 * (t["x"] + t["y"]) + t["w"] + t["h"], t["x"]))
        todo.remove(far)
        out.append(far)
    return out


def pack(pictures):
    """Shelves by height. Every picture keeps two clear pixels around it."""
    x = y = shelf = 0
    for p in sorted(pictures, key=lambda p: (-p["image"].height, p["did"])):
        w, h = p["image"].width + 4, p["image"].height + 4
        if x + w > ATLAS[0]:
            x, y, shelf = 0, y + shelf, 0
        p["at"] = (x + 2, y + 2)
        x, shelf = x + w, max(shelf, h)
    height = y + shelf
    assert height <= ATLAS[1], f"The pictures need {height} rows"
    atlas = Image.new("RGBA", (ATLAS[0], height))
    for p in pictures:
        atlas.paste(p["image"], p["at"])
    return atlas


def open_cells(town, char):
    taken = {(t["x"] + i, t["y"] + j) for t in town["things"] for i in range(t["w"]) for j in range(t["h"])}
    return {(x, y) for y, row in enumerate(town["ground"]) for x, c in enumerate(row) if c == char} - taken, taken


def district(cells, start):
    seen, todo = {start}, [start]
    for x, y in todo:
        for c in ((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)):
            if c in cells and c not in seen:
                seen.add(c)
                todo.append(c)
    return seen


def convert(root, library):
    supplied = Supplied(library)
    kinds, kind_names, cast = catalog(root)
    farm = supplied.farm
    sand, deck = set(), set()
    for did in farm["expansions"]:
        for a, b, boardwalk in supplied.parcels[did]:
            cells = {(a * SECTOR + i, b * SECTOR + j) for i in range(SECTOR) for j in range(SECTOR)}
            (deck if boardwalk else sand).update(cells)
    road = {(p["col"], p["row"]) for p in farm["pavement"]}
    land = sand | deck
    right, bottom = max(c[0] for c in land), max(c[1] for c in land)
    width, height = right - min(c[0] for c in land) + 1, bottom - min(c[1] for c in land) + 1

    def ground(x, y):
        c = right - x, bottom - y
        return "=" if c in deck else "#" if c in road else "." if c in sand else " "

    town = {"width": width, "height": height, "ground": ["".join(ground(x, y) for x in range(width)) for y in range(height)]}
    pictures, things, places, left_out = {}, [], {}, []
    for b in farm["buildings"]:
        if b.get("x") is None:
            continue  # In storage
        did = b["did"]
        w, h = supplied.info[did][1:3]
        if b.get("flip"):
            w, h = h, w
        path = supplied.picture(did)
        kind = KINDS.get(did) if KINDS.get(did) in kind_names else kinds.get(path)
        thing = {"did": did, "x": right - (b["x"] // UNIT + w - 1), "y": bottom - (b["y"] // UNIT + h - 1), "w": w, "h": h,
                 "flipped": bool(b.get("flip")), "name": supplied.name(did), "kind": kind if kind in kind_names else None,
                 "ride": RIDES.get(did)}
        if not thing["kind"] and not thing["ride"]:
            if path.lower().endswith("_icon.png"):
                left_out.append(thing["name"])  # Animated, so it needs a kind of its own
                continue
            if did not in pictures:
                image = Image.open(library / path).convert("RGBA")
                image = image.crop(image.getbbox())
                if did in ERASE:
                    for box in ERASE[did]:
                        image.paste((0, 0, 0, 0), box)
                    image = image.crop(image.getbbox())
                left, right_end = stand(image)
                size, below = FIT.get(did, (image.width * SCALE, None))
                if below is None:
                    below = (right_end - left) * size / image.width / 4
                k = min(1, DETAIL * size / image.width)
                small = image.resize((max(1, round(image.width * k)), max(1, round(image.height * k))), Image.Resampling.LANCZOS)
                tall = size * image.height / image.width
                pictures[did] = {"did": did, "image": small, "width": size, "anchor": 1 - below / tall, "path": path,
                                 "shadow": min(.46, (right_end - left) / image.width * .5),
                                 # The base belongs in the middle of its cells. On an oblong lot its front
                                 # corner lies off the middle anyway, so the picture stays where it is.
                                 "foot": (left + right_end) / 2 / image.width - .5 if w == h else 0}
            thing["picture"] = did
        things.append(thing)
        places[b["label"]] = thing
    town["left out"] = left_out
    town["things"] = back_to_front(things)
    town["pictures"] = [pictures[d] for d in sorted(pictures)]
    town["atlas"] = pack(town["pictures"])

    streets, taken = open_cells(town, "#")
    main = max((district(streets, c) for c in sorted(streets)), key=len)
    town["walkers"], used = [], set()
    for u in farm["units"]:
        who, home = RESIDENTS.get(u["did"]), places.get(u.get("residence"))
        if who not in cast or not home:
            continue
        cx, cy = home["x"] + home["w"] / 2, home["y"] + home["h"] / 2
        cell = min(main - used, key=lambda c: ((c[0] + .5 - cx) ** 2 + (c[1] + .5 - cy) ** 2, c))
        used.add(cell)
        town["walkers"].append((who, cell))

    # Chests lie on open sand with nothing in front that could cover them, far apart.
    free = open_cells(town, ".")[0]
    clear = sorted(c for c in free if not any((c[0] + i, c[1] + j) in taken for i in range(4) for j in range(4)))
    chosen = [clear[0]]
    while len(chosen) < CHESTS:
        chosen.append(max(clear, key=lambda c: (min((c[0] - o[0]) ** 2 + (c[1] - o[1]) ** 2 for o in chosen), c)))
    town["chests"] = sorted(chosen)
    texts = supplied.texts
    town["title"] = texts["!!PATCHY_TITLE_LABEL"]
    town["loading"], town["enter"] = texts["!!PATCHY_ENTER"].split("||")
    loading, town["leave"] = texts["!!PATCHY_EXIT"].split("||")
    assert loading == town["loading"]
    for name, (quest, lines) in TALKS.items():
        town[name] = list(conversation(texts, quest, lines))
    return town


def source(town):
    order = {p["did"]: i for i, p in enumerate(town["pictures"])}
    out = ["// Written by tools/patchy_town.py from the supplied town. Don't edit it by hand.",
           '#include "core/patchy_town.h"', "", '#include "catalog.h"', '#include "core/rides.h"', "", "static const char *const ground[] = {"]
    out += [f'    "{row}",' for row in town["ground"]]
    out += ["};", "", "static const PatchyPicture pictures[] = {"]
    for p in town["pictures"]:
        (x, y), i = p["at"], p["image"]
        out.append(f'    {{{x},{y},{i.width},{i.height}, {p["width"]:.1f}f,{p["anchor"]:.3f}f,{p["shadow"]:.2f}f,{p["foot"]:.3f}f}}, // {Path(p["path"]).stem}')
    out += ["};", "", "static const PatchyThing things[] = {"]
    for t in town["things"]:
        name = t["name"].replace('"', '\\"')
        what = (f'{t["kind"]},0' if t["kind"] else f'PATCHY_RIDE,{t["ride"]}' if t["ride"] else
                f'PATCHY_PICTURE,{order[t["picture"]]}')
        out.append(f'    {{{what}, {t["x"]},{t["y"]},{t["w"]},{t["h"]}, {str(t["flipped"]).lower()}, "{name}"}},')
    out += ["};", "", "static const PatchyWalker walkers[] = {"]
    out += [f"    {{{who}, {{{x},{y}}}}}," for who, (x, y) in town["walkers"]]
    out += ["};", "", "static const Cell chests[] = {"]
    out += [f"    {{{x},{y}}}," for x, y in town["chests"]]
    for name in TALKS:
        out += ["};", "", f"static const PatchyLine {name}[] = {{"]
        for speaker, face, text in town[name]:
            out.append(f'    {{"{speaker}",{face},{json.dumps(text)}}},')
    out += ["};", "", "#define COUNT(a) ((int)(sizeof (a)/sizeof *(a)))", "const PatchyTown patchy_town = {",
            f'    .width = {town["width"]}, .height = {town["height"]}, .ground = ground,',
            "    .pictures = pictures, .picture_count = COUNT(pictures),",
            "    .things = things, .thing_count = COUNT(things),",
            "    .walkers = walkers, .walker_count = COUNT(walkers),",
            "    .chests = chests, .chest_count = COUNT(chests),"]
    out += [f"    .{key} = {json.dumps(town[key])}," for key in ("title", "loading", "enter", "leave")]
    out += [f"    .{name} = {name}, .{name}_count = COUNT({name})," for name in TALKS]
    out += ["};", ""]
    return "\n".join(out)


def main():
    root = Path(__file__).resolve().parents[1]
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--root", type=Path, default=root, help="game sources")
    parser.add_argument("--library", type=Path, help="the full assets/moves-in")
    parser.add_argument("--out", type=Path, help="write below this folder instead of the sources")
    a = parser.parse_args()
    town = convert(a.root, a.library or a.root / "assets/moves-in")
    out = a.out or a.root
    for folder in "src/core", "assets/desktop":
        (out / folder).mkdir(parents=True, exist_ok=True)
    (out / "src/core/patchy_town.c").write_text(source(town), encoding="utf-8")
    town["atlas"].save(out / "assets/desktop/patchy-town.png", optimize=True)
    drawn = sum(1 for t in town["things"] if t["kind"] or t["ride"])
    print(f'{len(town["things"])} things, {drawn} drawn by the game, {len(town["pictures"])} pictures in {town["atlas"].size}, '
          f'{len(town["walkers"])} walkers, {len(town["chests"])} places for chests')
    if town["left out"]:
        print("Left out, as the game doesn't draw them yet:", ", ".join(town["left out"]))


if __name__ == "__main__":
    main()
