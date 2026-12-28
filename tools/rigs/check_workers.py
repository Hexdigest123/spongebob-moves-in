"""Re-export both worker pairs from the full supplied catalog without replacing any assets."""
import argparse
from pathlib import Path
import sys
import tempfile

# Like export.py, use only these sibling tools when running with Python -I.
sys.path.insert(0, str(Path(__file__).resolve().parent))
import export
import model


def check(assets):
    # The normal female mesh has "Jerk" in its name. Follow the renderer's
    # material reference instead, and check both the skin and the motion.
    materials = {
        "elf-worker": "ChristmasElfJerk",
        "elf-worker-jerk": "ChristmasElfJerk_Jerk",
        "elf-worker-female": "ChristmasFemaleElf_Origin",
        "elf-worker-female-jerk": "ChristmasFemaleElfJerk_Origin",
    }
    for slug, material in materials.items():
        root, prefix, _, _ = export.CAST[slug]
        skin, = model.Skeleton(root).skins
        folder = slug.removesuffix("-jerk")
        path = f"characters/{folder}/obb/parts/{material}.png"
        if skin.texture != path or (model.SOURCE/path).read_bytes() != (assets/"moves-in"/path).read_bytes():
            raise ValueError(f"{slug}: expected the supplied {path}, got {skin.texture}")
        for action in ("Idle", "Walk", "Cheer", "Wish", "Eating", "Gimmie", "Deny"):
            if model.clip(prefix+action)["m_SampleRate"] != 24:
                raise ValueError(f"{slug}: unexpected sample rate for {action}")
        export.export(slug)
        rig = Path("desktop/rigs") / (slug+".rig")
        if (export.ROOT/rig).read_bytes() != (assets/rig).read_bytes():
            raise ValueError(f"{slug}: export differs from {assets/rig}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--against", type=Path, default=model.ROOT, help="desktop assets directory")
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as output:
        export.ROOT = Path(output)
        check(args.against)
