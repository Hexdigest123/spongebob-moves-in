"""Rebuild the offline gallery's stills from the local import with Pillow."""
import csv
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / "assets/moves-in"
with (SOURCE / "catalog/files.tsv").open(encoding="utf-8") as file:
    catalog = {row["path"] for row in csv.DictReader(file, delimiter="\t")}

# Each slot corresponds to a card in docs/fish.html. Prefer the actual
# in-game proportions over the square texture previews in the bonus dump.
portraits = [
    "dave/Dave", "judy/Judy", "harry/Harry", "mrs-puff/MrsPuff",
    "desktop/officer-sage-portrait.png", "desktop/officer-coral-portrait.png",
    "gene/GeneScallops", "sophie/Sophie", "tyler/Tyler", "martha/Martha",
    "bill/Bill", "frank/Frank", "tommy/Tommy", "susie/Susie", "police-fish/PoliceFish",
    "reg/Reg", "hillbilly-fish/HillBilly", "angler-fish/AnglerFish",
    "characters/slasher-mcgee/obb/portraits/PortraitSlasherMcGee.png",
    "iron-eye/IronEye", "torpedo-belly/TorpedoBelly", "talking-tuna/TalkingTunaFish",
    "customer/Customer_Neutral", "characters/realtor/obb/portraits/realtorportrait_happy.png",
    "characters/cook-citizen/obb/portraits/CookCitizen_Happy.png",
    "shared/frames/debrisdeco/FishPersonPortrait.png", "shared/shared-models/EditMode_FishPerson.png",
    "characters/smitty/portraits/SmittyPortrait.png",
    "mr-krabs/MrKrabs", "spongebob/SpongeBob", "patrick/Patrick_Neutral",
    "characters/squidward/obb/portraits/Squidward_Annoyed.png", "sandy/Sandy",
    "plankton/Plankton_Neutral", "larry/Larry",
    "king-neptune/Neptune", "pearl/PearlKrabs", "man-ray/ManRay",
    "characters/toasterbot-red/portraits/Portrait_RobotMinion_Red.png",
    "characters/toasterbot-green/portraits/Portrait_RobotMinion_Green.png",
    "characters/toasterbot-blue/portraits/Portrait_RobotMinion_Blue.png",
    "characters/gary/portraits/Gary_Portrait.png", "karen/Karen",
]


def portrait(key):
    if key.startswith("desktop/"):
        path = ROOT / "assets" / key
    else:
        if not key.endswith(".png"):
            folder, name = key.split("/")
            key = f"characters/{folder}/obb/portraits/Portrait_{name}.png"
        if key not in catalog:
            raise ValueError(f"Uncatalogued portrait: {key}")
        path = SOURCE / key
    with Image.open(path) as source:
        image = source.convert("RGBA")
    image = image.crop(image.getbbox())
    image.thumbnail((244, 244), Image.Resampling.LANCZOS)
    return image


if __name__ == "__main__":
    sheet = Image.new("RGBA", (8 * 256, 6 * 256))
    for slot, key in enumerate(portraits):
        body = portrait(key)
        sheet.paste(body, (slot % 8 * 256 + (256-body.width)//2,
                           slot // 8 * 256 + (256-body.height)//2))
    sheet.save(ROOT / "docs/fish-portraits.png", optimize=True)
