"""Color the Flying Dutchman's statue like the ghost and take it off its base (Pillow + NumPy).

Usage: python tools/flying_dutchman.py [--check FOLDER]

The upload has no other picture of him: no model, no clip and no portrait in color.
The statue, assets/moves-in/shared/frames/obj_portraits/FlyingDutchmanStatue.png, is a
complete drawing of him down to the tail. Outlines, shading and pose stay as supplied.
Each area between the outlines gets a ramp of greens in place of the greys. That he
glows green all over and has yellow eyes with black irises is documented; which green
goes where is a choice made here.
"""
import argparse
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

ASSETS = Path(__file__).resolve().parents[1] / "assets"
SOURCE = ASSETS / "moves-in/shared/frames/obj_portraits/FlyingDutchmanStatue.png"
BOX = (28, 20, 260, 318)  # Kept part of the picture, with room for the glow.
FINE = 4
INK, GLOW = (10, 40, 26), (34, 255, 119)
FALLOFF = [255, 210, 157, 125, 95, 60, 35, 16, 7, 3, 0]  # The ship's, by distance from the outline.

# Shadow, light and highlight. The statue has the same three greys everywhere.
GREENS = {
    "coat": ((20, 74, 62), (38, 112, 88), (84, 164, 122)),
    "cuff": ((44, 106, 80), (74, 148, 106), (120, 190, 136)),
    "tail": ((52, 128, 70), (98, 184, 88), (158, 228, 122)),
    "shirt": ((92, 142, 98), (140, 190, 126), (186, 224, 160)),
    "belt": ((30, 48, 30), (52, 70, 38), (92, 108, 58)),
    "buckle": ((150, 142, 54), (218, 204, 86), (246, 238, 150)),
    "hair": ((32, 92, 44), (58, 134, 56), (104, 178, 82)),
    "bow": ((112, 150, 88), (172, 204, 116), (220, 238, 168)),
    "skin": ((90, 164, 58), (150, 218, 82), (202, 246, 132)),
    "teeth": ((150, 176, 100), (222, 234, 160), (246, 250, 206)),
    "hat": ((52, 68, 32), (90, 108, 42), (142, 156, 70)),
    "trim": ((92, 104, 46), (150, 158, 72), (196, 200, 110)),
}
# Areas in the order they are laid on, each cut along the drawn outlines.
AREAS = [
    ("tail", [(94.5, 254), (110, 254), (124, 246), (140, 240), (140, 310), (40, 310), (40, 246), (66, 246), (77, 253),
              (81, 262), (82, 271.5), (96, 272), (95.5, 264)]),
    ("shirt", [(91, 176), (104, 146), (122, 150), (134, 190), (134, 243), (90.5, 243), (90.5, 210), (93, 194)]),
    ("shirt", [(91.5, 146), (106, 142), (106, 163), (92, 196)]),
    ("belt", [(90, 243), (110, 243), (128, 238), (126, 250), (111, 255), (94, 255)]),
    ("buckle", [(108.5, 237), (121, 234), (124.5, 246), (127, 250), (113, 259), (110, 258)]),
    ("cuff", [(78.5, 201), (94, 199), (97, 188), (110, 186.5), (111, 197), (107, 210), (95, 220), (80, 221), (77, 212)]),
    ("skin", [(107, 191.5), (124, 189), (130, 197), (130, 220), (144, 232), (142, 243), (134, 239), (127, 227), (127, 246),
              (119, 246), (118, 233), (108, 239), (101.5, 235), (103, 228), (113, 224), (117, 214), (117, 200), (108, 199)]),
    ("skin", [(212, 143), (220, 143), (228, 154), (229, 170), (244, 170), (248, 178), (244, 197), (232, 196), (229, 186),
              (228, 198), (213, 199), (216, 176), (205, 160)]),
    ("hair", [(113.5, 120), (133, 120), (127, 135), (133, 150), (188, 134), (203, 129), (213, 144), (213, 158), (218, 170),
              (216, 194), (209, 205), (176, 215), (141, 203), (122.5, 192), (119, 181), (116.5, 168.5), (111.5, 184),
              (108, 172.5), (105.7, 155), (107.5, 140)]),
    ("hair", [(77, 145), (90, 140), (104, 134), (120, 133), (120, 139), (106, 143), (88, 148), (82, 153)]),
    ("hair", [(186, 106), (200, 102), (214, 97), (215, 103), (200, 110), (188, 114)]),
    ("skin", [(131.5, 119), (188, 100), (194, 132), (176, 148), (163, 150.5), (148, 151), (137, 149), (128, 142), (126, 134)]),
    ("skin", [(125, 160), (128, 154.5), (134, 152.5), (150, 153), (165, 150), (180, 146), (192, 138.5), (199, 138), (201, 146),
              (198, 158), (190, 169), (178, 177), (162, 180.5), (146, 178), (133, 171)]),
    ("teeth", [(132, 160), (150, 160), (168, 157), (184, 151), (197, 144), (197, 152), (192, 163), (182, 170), (170, 174),
               (155, 174), (142, 169)]),
    ("skin", [(156, 136), (165, 130), (172, 134), (176, 148), (182, 160), (191, 168), (186, 171), (174, 168), (166, 156),
              (164, 145), (157, 141)]),
    ("hat", [(68, 86), (107, 82), (113, 81), (121, 77), (130, 71), (147, 65), (150, 74), (158, 79.5), (168, 76), (173, 66),
             (171, 55), (209, 33), (214, 45), (211, 70), (203, 91), (191, 106), (176, 114.5), (158, 121.5), (144, 124.5),
             (118, 124), (98, 119), (80, 109), (70, 96)]),
    ("trim", [(68, 86), (108, 82), (106, 88.5), (71, 95.5)]),
    ("trim", [(129, 71), (147, 65), (147, 73), (127, 80)]),
    ("trim", [(171, 55), (209, 33), (212, 42), (174, 61.5)]),
]
# The two bows, by a pixel in each of their loops and ends.
BOWS = [(80, 142), (73, 151), (82, 156), (81, 149), (213, 93), (221, 96), (217, 106), (216, 100)]
# The tail's own outline inside the base's rim, and the cobweb between braid and beard.
FIGURE = [(28, 20), (260, 20), (260, 240), (136, 240), (135.2, 262), (134.6, 272), (133, 280.4), (130.2, 288.2), (126, 294.8),
          (119.8, 300.2), (111, 303.8), (99, 304.8), (87, 302.8), (76.6, 298), (68.6, 291.6), (64.4, 285), (63.6, 276), (62, 266),
          (44, 262), (28, 262)]
RIM = [(133, 270), (131.6, 279.6), (128.8, 287.2), (124.8, 293.4), (118.8, 298.6), (110.6, 302), (99, 303.2), (87.4, 301.2), (77, 296.6)]
WEB = [(190.8, 114.4), (200, 111.4), (207, 107.6), (212.6, 110.6), (219, 110), (217, 122), (207, 129.4), (193, 129.4), (191, 122)]


def cover(polygon, size):
    mask = Image.new("L", (size[0]*FINE, size[1]*FINE))
    ImageDraw.Draw(mask).polygon([(x*FINE, y*FINE) for x, y in polygon], fill=255)
    return np.asarray(mask.resize(size, Image.Resampling.BOX)) / 255


def patch(fill, seed):
    """The area around a pixel up to the drawn outline, and one pixel into that."""
    found, todo = np.zeros(fill.shape), [seed]
    while todo:
        x, y = todo.pop()
        if fill[y, x] and not found[y, x]:
            found[y, x] = 1
            todo += [(x+1, y), (x-1, y), (x, y+1), (x, y-1)]
    return np.max([np.roll(found, move, (0, 1)) for move in ((0, 0), (1, 0), (-1, 0), (0, 1), (0, -1))], axis=0)


def ramp(luma, greens):
    """The statue's greys lie at luma 65, 99 and 118; its outlines below 20."""
    stops = np.array([INK, INK, *greens, np.array(greens[2])*.4 + 153], float)
    return np.stack([np.interp(luma, [0, 20, 65, 99, 118, 200], stops[:, i]) for i in range(3)], -1)


def build(source):
    size = (source.shape[1], source.shape[0])
    alpha, luma = source[..., 3]/255, source[..., :3] @ (.299, .587, .114)
    color = ramp(luma, GREENS["coat"])
    for name, outline in AREAS:
        share = cover(outline, size)[..., None]
        color = color*(1-share) + ramp(luma, GREENS[name])*share

    for seed in BOWS:
        share = patch((alpha == 1) & (luma > 40), seed)[..., None]
        color = color*(1-share) + ramp(luma, GREENS["bow"])*share

    # The eyes are lit already. Keep their yellow, with darker irises in it.
    eyes = np.maximum(cover([(134, 118), (161, 118), (161, 141), (134, 141)], size),
                      cover([(161, 110), (187, 110), (187, 134), (161, 134)], size))
    yellow = np.clip((source[..., 0] - source[..., 2] - 24)/70, 0, 1)*eyes
    iris = np.clip((150 - luma)/60, 0, 1)
    color = color*(1-yellow[..., None]) + source[..., :3]*(1 - .75*iris)[..., None]*yellow[..., None]

    # Close the thin outline where he stood in the base.
    line = Image.new("L", (size[0]*FINE, size[1]*FINE))
    ImageDraw.Draw(line).line([(x*FINE, y*FINE) for x, y in RIM], fill=255, width=9, joint="curve")
    line = (np.asarray(line.resize(size, Image.Resampling.BOX))/255)[..., None]
    color = color*(1-line) + np.array(INK)*line

    shape = np.where(alpha == 1, 1., 0)*cover(FIGURE, size)*(1 - cover(WEB, size))
    best = np.full(shape.shape, 99.)
    solid, reach = np.pad(shape > .5, 11), 10
    for dy in range(-reach, reach+1):
        for dx in range(-reach, reach+1):
            hit = solid[11+dy:11+dy+size[1], 11+dx:11+dx+size[0]]
            best = np.where(hit, np.minimum(best, np.hypot(dx, dy)), best)
    glow = np.interp(best, range(len(FALLOFF)), np.array(FALLOFF)/255)
    page = np.empty((*shape.shape, 4))
    # The light starts right at the outline. Under it, it has the figure's own alpha.
    page[..., :3] = color*shape[..., None] + np.array(GLOW)*(1-shape[..., None])
    page[..., 3] = 255*np.maximum(shape, glow)
    return Image.fromarray(page.round().clip(0, 255).astype("uint8")).crop(BOX)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--check", type=Path, help="write a comparison picture to this folder")
    args = parser.parse_args()
    statue = Image.open(SOURCE).convert("RGBA")
    ghost = build(np.asarray(statue).astype(float))
    ghost.save(ASSETS / "desktop/flying-dutchman.png", optimize=True)
    print(f"flying-dutchman.png {ghost.size}")
    if args.check:
        k = 4
        pair = Image.new("RGB", (2*k*ghost.width+10, k*ghost.height), (52, 68, 96))
        for i, image in enumerate((statue.crop(BOX), ghost)):
            back = Image.new("RGBA", ghost.size, (52, 68, 96, 255))
            back.alpha_composite(image)
            pair.paste(back.convert("RGB").resize((k*ghost.width, k*ghost.height), Image.Resampling.LANCZOS), (i*(k*ghost.width+10), 0))
        pair.save(args.check / "dutchman-pair.png")
