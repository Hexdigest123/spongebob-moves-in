"""Draw the parts of King Jellyfish for HEX-93 (Pillow, NumPy + rsvg-convert).

Usage: python tools/king_jelly.py [LIBRARY]

He belongs to the jellyfish the game already has. Shape, crescent, spots and colors come from
the three on the supplied stand of the jellyfish spotters, ink and violet from the small
swimmers in src/render/jelly_art.c. Version A is the pink one with Kevin's crown, version B
tall, violet and see-through with King Neptune's. Both crowns and the star of the flash are cut
from supplied pictures. LIBRARY is assets/moves-in and defaults to the one in this tree. The
bones are for everybody who gets zapped and has no skeleton costume.

It also writes tests/king_jelly_fish.inc, the eyes of the small fish, from tools/street.

The parts lie flat and still. The renderer bends the bells and tentacles and puts the
spots on the dome, so that it can pulse and turn. One unit is a pixel at 100% zoom, three
in assets/desktop/king-jelly.png. PARTS lists the cells in pixels, and the same table is
at the top of tests/king_jelly_art.c.
"""
from io import BytesIO
from math import cos, radians, sin
from pathlib import Path
import subprocess
import sys

import numpy as np
from PIL import Image, ImageChops

ASSETS = Path(__file__).resolve().parents[1] / "assets"
UNIT = 3
# Left, top, width and height in the sheet.
PARTS = {
    "pink bell": (8, 8, 432, 384), "glass bell": (448, 8, 420, 396),
    "pink arm": (880, 8, 78, 270), "glass arm": (968, 8, 48, 336),
    "pink spot": (880, 288, 72, 72), "glass spot": (952, 352, 66, 66),
    "pink shine": (1032, 160, 90, 135), "glass shine": (1032, 8, 84, 144), "glow": (1032, 303, 96, 96),
    "kevin crown": (392, 408, 216, 180), "neptune crown": (192, 408, 192, 168),
    "star": (1000, 424, 128, 128), "glass frill": (640, 424, 72, 270),
    "bone": (8, 506, 36, 96), "hand": (52, 506, 54, 54), "foot": (114, 506, 66, 36),
    "socket": (52, 568, 51, 57), "nose": (111, 550, 27, 27), "teeth": (8, 633, 102, 39),
    "ribs": (193, 584, 90, 108), "fish skull": (8, 680, 132, 96), "fish bones": (291, 584, 93, 126),
}


def draw(part, x, y, shapes):
    """One cell of the sheet. x and y are the units at its top left corner."""
    w, h = (n/UNIT for n in PARTS[part][2:])
    svg = f'''<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" viewBox="{x} {y} {w} {h}"
        fill="none" stroke-linecap="round" stroke-linejoin="round">{shapes}</svg>'''
    png = subprocess.check_output(["rsvg-convert", "-z", str(4*UNIT)], input=svg.encode())
    return Image.open(BytesIO(png)).convert("RGBA").reduce(4)


def outline(side, hem):
    """A bell from its right side, given as cubic curves from the top down, and its hem."""
    d, back, at = "M0,0", "", (0, 0)
    for a, b, c in side:
        d += "C{},{} {},{} {},{}".format(*a, *b, *c)
        back = "C{},{} {},{} {},{}".format(-b[0], b[1], -a[0], a[1], -at[0], at[1]) + back
        at = c
    return d + hem + back + "Z"


def scalloped(half, top, drop, lobes, sag):
    """The near side of a ring seen from above, hanging in lobes, from right to left."""
    def at(angle, extra=0):
        return half*sin(radians(angle)), top+drop*cos(radians(angle))+extra
    step = 180/lobes
    return "".join("Q{:.1f},{:.1f} {:.1f},{:.1f}".format(*at(90-(i+.5)*step, 2*sag), *at(90-(i+1)*step))
                   for i in range(lobes))


# Dome, waist and brim, like the supplied ones. The King's brim ends in a ruffled hem.
PINK_SIDE = (((33, 0), (60, 20), (60, 53)), ((60, 58), (59, 61), (57, 64)), ((61, 68), (68, 70), (68, 78)))
PINK_HEM = scalloped(68, 78, 15, 7, 6)
GLASS_SIDE = (((15, 0), (25.5, 8.5), (29, 24)), ((32.5, 39.5), (35, 60), (42, 76)), ((45.5, 84), (58, 88), (60, 98)))
GLASS_HEM = scalloped(60, 98, 13, 9, 5)
PINK_INK, GLASS_INK = "#871c66", "#4d2482"


def pink_bell():
    """Two flat tones that meet in a crescent, and the pale edge as a trim."""
    shape = outline(PINK_SIDE, PINK_HEM)
    return draw("pink bell", -72, -8, f'''
        <clipPath id="in"><path d="{shape}"/></clipPath>
        <path d="{shape}" stroke="{PINK_INK}" stroke-width="6"/>
        <g clip-path="url(#in)"><path d="{shape}" fill="#ff77bb"/>
        <path d="M-2,-4 C-26,8 -36,28 -33,46 C-30,64 -12,76 8,83 L11,112 L-90,112 L-90,-10Z" fill="#cc4499"/>
        <path d="M27,3 C47,13 56,31 56.6,52" stroke="#ffa3d2" stroke-width="3.6"/>
        <path d="M-57,64 C-38,81 38,81 57,64" stroke="{PINK_INK}" stroke-width="3" opacity=".30"/>
        <path d="M68,78{PINK_HEM}" stroke="#ffccee" stroke-width="6.4"/></g>''')


def glass_bell():
    """See-through in the middle and denser toward the hem. Inside are the four rings of a moon jelly."""
    shape = outline(GLASS_SIDE, GLASS_HEM)
    ribs = "".join("M0,1" + "".join("C{},{} {},{} {},{}".format(*(n for x, y in curve for n in (round(x*s, 1), y)))
                                    for curve in GLASS_SIDE[:2]) for s in (-.8, -.42, 0, .42, .8))
    folds = "".join("M{:.1f},{:.1f} L{:.1f},{:.1f}".format(43*sin(a), 78+10*cos(a), 60*sin(a), 97+13*cos(a))
                    for a in (radians(20*i-80) for i in range(9)))
    rings = "".join(f'<ellipse cx="{x}" cy="{y}" rx="{rx}" ry="{ry}"/>'
                    for x, y, rx, ry in ((-10, 56, 8, 6.4), (10, 56, 8, 6.4), (0, 49, 7, 4.4), (0, 64.5, 9, 6)))
    return draw("glass bell", -70, -4, f'''
        <clipPath id="in"><path d="{shape}"/></clipPath>
        <radialGradient id="light" cx="7" cy="50" r="68" gradientUnits="userSpaceOnUse">
            <stop offset="0" stop-color="#f3d4ff" stop-opacity=".50"/>
            <stop offset=".55" stop-color="#c788fa" stop-opacity=".66"/>
            <stop offset="1" stop-color="#8848ce" stop-opacity=".92"/></radialGradient>
        <path d="{shape}" stroke="{GLASS_INK}" stroke-width="5.6"/>
        <g clip-path="url(#in)"><rect x="-80" y="-10" width="160" height="150" fill="url(#light)"/>
        <path d="M-2,-4 C-17,12 -21,34 -20,52 C-19,72 -8,88 6,98 L9,120 L-90,120 L-90,-10Z" fill="#6a2fb8" opacity=".34"/>
        <g stroke="#ff5fae" stroke-width="3.4" fill="#ff5fae" fill-opacity=".28">{rings}</g>
        <path d="{ribs}{folds}" stroke="#6a2fb8" stroke-width="1.5" opacity=".55"/>
        <path d="M-42,76 C-28,89 28,89 42,76" stroke="#6a2fb8" stroke-width="2.6" opacity=".7"/>
        <path d="M60,98{GLASS_HEM}" stroke="#f6dcff" stroke-width="5.4"/></g>''')


def frill():
    """An arm of the mouth: a soft ribbon with a ruffled edge, for the middle of version B."""
    _, _, w, h = PARTS["glass frill"]
    w, h = w/UNIT, h/UNIT
    n = 9
    step = (h-10)/n
    def edge(side):
        """Lobes from the top down on the right, from the bottom up on the left."""
        rows = range(n) if side > 0 else range(n-1, -1, -1)
        d = ""
        for i in rows:
            wide = (w/2-3)*(1-.55*(i/n)**1.5)*(1 if (i % 2 == 0) == (side > 0) else .74)
            y0, y1 = (i*step, (i+1)*step) if side > 0 else ((i+1)*step, i*step)
            d += f"C{side*wide*1.25},{y0+(y1-y0)*.12} {side*wide*1.25},{y0+(y1-y0)*.88} {side*wide*.42},{y1} "
        return d
    shape = f"M{(w/2-3)*.42},0 {edge(1)} Q0,{h-3} {-(w/2-3)*.42*.6},{h-10} {edge(-1)}Z"
    folds = "".join(f'<path d="M0,{(i+.5)*step} L{(1 if i % 2 == 0 else -1)*(w/2-5)*(1-.55*(i/n)**1.5)*.8},{(i+.35)*step}"/>'
                    for i in range(n))
    return draw("glass frill", -w/2, 0, f'''<path d="{shape}" stroke="{GLASS_INK}" stroke-width="4"/>
        <path d="{shape}" fill="#f3ccff"/><g stroke="#c77be6" stroke-width="1.6"><path d="M0,0 L0,{h-9}"/>{folds}</g>''')


def arm(part, width, end_width, edge, ink, dark, light, tip_color):
    """A straight tentacle hanging from the top edge, two tones wide. The renderer adds the waves."""
    _, _, w, h = PARTS[part]
    w, h = w/UNIT, h/UNIT
    end, tip = h-2-edge, end_width/2
    side = f"M{-width/2},-9 C{-width/2},{h*.55} {-tip},{h*.7} {-tip},{end-tip}"
    shape = side + f" A{tip},{tip} 0 0 0 {tip},{end-tip} C{tip},{h*.7} {width/2},{h*.55} {width/2},-9Z"
    half = side + f" A{tip},{tip} 0 0 0 {-tip*.1},{end-1} C{-tip*.3},{h*.72} {width*.02},{h*.5} {width*.02},-9Z"
    return draw(part, -w/2, 0, f'''<clipPath id="in"><path d="{shape}"/></clipPath>
        <path d="{shape}" stroke="{ink}" stroke-width="{2*edge}"/><path d="{shape}" fill="{light}"/>
        <path d="{half}" fill="{dark}"/><linearGradient id="tip" gradientUnits="userSpaceOnUse" x1="0" x2="0" y1="{h*.62}"
        y2="{end}"><stop offset="0" stop-color="{tip_color}" stop-opacity="0"/><stop offset="1" stop-color="{tip_color}"/>
        </linearGradient><rect x="{-w}" y="{h*.62}" width="{2*w}" height="{h}" fill="url(#tip)" clip-path="url(#in)"/>''')


# In pixels of the two portraits: where the crown is and along which line it's cut out.
KEVIN_CROWN = (38, 0, 210, 91), ("M38,0 H210 V62 H178.4 L178,78.4 L176.6,80.2 Q122,100 67.8,80.2 L66.4,78.4 L66,62 H38Z",)
NEPTUNE_CROWN = (111, 0, 197, 76), (
    # The shell, and the band behind it. That is open at the back, where the hair hid it.
    "M153,66.6 L153.4,59.4 L141.3,26 C140.9,20 143.9,16.6 148.6,14.6 C151.6,13.2 153.2,11.2 154.2,8 C156.6,2.4 161.4,-.4 167,-.3"
    " C172.6,-.2 176.4,3 178.4,6.8 C184,6.2 190.2,8.6 193.4,12.8 C195.8,16.4 195.4,22 194,28.4 L189.4,54 L190,63 L186.6,65.4"
    " L157.6,70 C154.6,70.2 153,69 153,66.6Z",
    "M127.8,37.2 C121,37.6 113,41 112,48 L112,58.8 C112.6,69 132,75.4 153,75.4 C172,75.4 190.6,71 193.8,62.8 L196.8,58"
    " L195.2,45 L188,40 L188,56 L152,55.4 C140,55.2 122.4,52.8 121.4,47.6 C121.4,44 124.8,40.8 128.8,39Z")


def crown(part, picture, cut, width, height):
    """A supplied crown at the bottom of its cell. The portraits were squeezed into squares,
    so its width and height in units give it its true shape back."""
    (left, top, right, bottom), lines = cut
    edges = "".join(f'<path d="{line}"/>' for line in lines)
    _, _, w, h = PARTS[part]
    size = round(width*UNIT), round(height*UNIT)
    svg = f'''<svg xmlns="http://www.w3.org/2000/svg" width="{size[0]}" height="{size[1]}" preserveAspectRatio="none"
        viewBox="{left} {top} {right-left} {bottom-top}">{edges}</svg>'''
    png = subprocess.check_output(["rsvg-convert", "-z", "4"], input=svg.encode())
    mask = Image.open(BytesIO(png)).convert("RGBA").getchannel("A").reduce(4)
    # Filter premultiplied colors, or the transparent surroundings would bleed in.
    art = picture.convert("RGBa").resize(size, Image.LANCZOS, (left, top, right, bottom)).convert("RGBA")
    art.putalpha(ImageChops.multiply(art.getchannel("A"), mask))
    cell = Image.new("RGBA", (w, h))
    cell.paste(art, ((w-size[0])//2, h-size[1]-UNIT))
    return cell


def glow():
    """The soft light the renderer adds over spots and tips."""
    w, h = PARTS["glow"][2:]
    y, x = np.mgrid[0:h, 0:w]
    t = np.clip(1-((2*x+1-w)/w)**2-((2*y+1-h)/h)**2, 0, 1)
    level = np.uint8(np.round(255*t**2.2))
    return Image.fromarray(np.dstack([np.full((h, w, 3), 255, np.uint8), level]), "RGBA")


BONE, SHADE = "#f2f2f2", "#a6a6ae"


def bones(part, x, y, *shapes, line=1.5, extra=""):
    """White shapes with a common black outline, and the shadows on top."""
    return draw(part, x, y, f'''<g stroke="#000" stroke-width="{2*line}">{"".join(shapes)}</g>
        <g>{"".join(shapes)}</g>{extra}''')


def capsule(x, y, u, v, r, fill=BONE):
    """A finger, toe or shaft from one point to another."""
    l = ((u-x)**2+(v-y)**2)**.5
    a, b = (v-y)/l*r, -(u-x)/l*r
    return (f'<path fill="{fill}" d="M{x+a},{y+b} L{u+a},{v+b} A{r},{r} 0 0 1 {u-a},{v-b}'
            f' L{x-a},{y-b} A{r},{r} 0 0 1 {x+a},{y+b}Z"/>')


def limb():
    knobs = [f'<circle cx="{x}" cy="{y}" r="2.7" fill="{BONE}"/>' for y in (3.9, 28.1) for x in (-2, 2)]
    return bones("bone", -6, 0, *knobs, f'<rect x="-1.9" y="4" width="3.8" height="24" fill="{BONE}"/>', line=1.3,
                 extra=f'''<path d="M1.9,7.2 L1.9,24.9 L.5,24.9 L.5,7.2Z M4.6,4.4 A2.7,2.7 0 0 1 1.3,6.5 A3.4,3.4 0 0 0 4.6,4.4Z
                     M4.7,28.1 A2.7,2.7 0 0 1 .9,30.5 A3.6,3.6 0 0 0 4.7,28.1Z" fill="{SHADE}"/>''')


def hand():
    """Every finger stretched out, pointing down from the wrist."""
    fingers = [capsule(x*.35, 6.2, x, y, 1.35) for x, y in ((-6.3, 10.4), (-2.7, 14.6), (1.6, 15.1), (5.6, 12.3))]
    knuckles = "".join(f'<path d="M{x*.62-1.1},{y*.72+1} l2.2,{.3*x/4}" stroke="#000" stroke-width=".7"/>'
                       for x, y in ((-6.3, 10.4), (-2.7, 14.6), (1.6, 15.1), (5.6, 12.3)))
    return bones("hand", -9, 0, *fingers, f'<ellipse cx="0" cy="4.6" rx="3.7" ry="3.1" fill="{BONE}"/>', line=1.2,
                 extra=f'{knuckles}<path d="M3.7,4.6 A3.7,3.1 0 0 1 -1.6,7.4 A4.6,4 0 0 0 3.7,4.6Z" fill="{SHADE}"/>')


def foot():
    toes = [capsule(8, 5.4+i*.7, 15.5-i*1.2, 4.3+i*2.1, 1.3) for i in range(3)]
    return bones("foot", -1, 0, *toes, capsule(4, 5.2, 9, 6, 2.5), f'<circle cx="3.6" cy="5" r="2.9" fill="{BONE}"/>',
                 line=1.2, extra=f'<path d="M1.3,6.6 C2.2,8.3 6,8 9.6,8.4 L10.6,7.3 C7,7.3 4,7.3 1.3,6.6Z" fill="{SHADE}"/>')


def socket():
    return draw("socket", -8.5, -9.5, f'''<ellipse rx="7.2" ry="8.2" fill="{SHADE}" stroke="#000" stroke-width="1.5"/>
        <ellipse cx="1.3" cy="-.8" rx="6.3" ry="7.6" fill="#000"/>''')


def teeth():
    """Two rows, clenched."""
    row = "".join(f'<rect x="{-13.1+i*4.4}" y="{y}" width="3.9" height="3.9" rx=".8" fill="{BONE if i < 4 else SHADE}"/>'
                  for i in range(6) for y in (-4.2, .3))
    return draw("teeth", -17, -6.5, f'<rect x="-15.6" y="-5.6" width="31.2" height="11.2" rx="4.6" fill="#000"/>{row}')


def ribs():
    """A spine with four pairs of ribs and the hips."""
    pairs = "".join(f'<path d="M0,{y} C{-w*1.2},{y-3.5} {-w*1.25},{y+6} {-w*.32},{y+6.3}'
                    f' M0,{y} C{w*1.2},{y-3.5} {w*1.25},{y+6} {w*.32},{y+6.3}" stroke="%s" stroke-width="%s"/>'
                    for y, w in ((5, 11.5), (10.2, 12), (15.4, 10.4), (20.4, 7.6)))
    spine = "".join(f'<rect x="-2" y="{1.6+i*3.5}" width="4" height="2.9" rx="1" fill="%s" stroke="%s" stroke-width="%s"/>'
                    for i in range(8))
    hips = '<path d="M0,29 C-4,25.5 -10.5,25 -10.6,28.6 C-10.4,32.6 -4,33.6 0,31.4 C4,33.6 10.4,32.6 10.6,28.6 C10.5,25 4,25.5 0,29Z"'
    return draw("ribs", -15, 0, pairs % (("#000", 4.8)*4) + spine % (("#000", "#000", 2.6)*8)
                + f'{hips} fill="#000" stroke="#000" stroke-width="2.6"/>' + pairs % ((BONE, 2.3)*4)
                + spine % ((BONE, BONE, 0)*8) + f'{hips} fill="{BONE}"/>'
                + f'<path d="M10.6,28.6 C10.4,32.6 4,33.6 0,31.4 C4,32 8.6,31.6 10.6,28.6Z" fill="{SHADE}"/>')


def fish_skull():
    """In profile, for the townsfolk. The tip of the snout is at 41, 20 in the cell."""
    head = "M3,17 C2,6 11,1.6 20,2 C29,2.4 34,8.4 36,13.6 L41.5,17 C42.6,18.2 42,19.4 40.4,19.6 L25,22 C15,24.6 5,25.4 3,17Z"
    jaw = "M17,24 L38.4,21.4 C40,21.4 40.2,23 39,24.2 C35,28.6 24,31 18,29 C14,27.6 14,24.8 17,24Z"
    teeth_ = "".join(f'<path d="M{38-i*3},{19.6+i*.42} l-1,2.7 l-1.6,-2.4Z M{36.6-i*3},{22.4+i*.38} l-.5,-2.3 l-1.7,2.5Z" fill="{BONE}"/>'
                     for i in range(5))
    return bones("fish skull", 0, 0, f'<path d="{head}" fill="{BONE}"/><path d="{jaw}" fill="{BONE}"/>', line=1.5,
                 extra=f'''<path d="M3,17 C4,24.6 15,24.2 25,22 L40,19.7 L25,19.9 C14,21.6 6,21 3,17Z M16,28 C22,30.4 34,29 39,24.2
                     C33,27 24,28 16,26.6Z" fill="{SHADE}"/><path d="M11.4,7 C8,12 8.6,17.4 12,21.4 M7.6,9.4 C5.6,13 6,16.6 8,19.6"
                     stroke="#000" stroke-width="1.1"/><ellipse cx="23.4" cy="11.4" rx="6.3" ry="6.9" fill="{SHADE}" stroke="#000"
                     stroke-width="1.2"/><ellipse cx="24.4" cy="10.8" rx="5.4" ry="6.3" fill="#000"/>
                     <ellipse cx="34.6" cy="14.8" rx="1.2" ry=".8" fill="#000" transform="rotate(35 34.6 14.8)"/>{teeth_}''')


def fish_bones():
    """A spine with straight ribs that get shorter, like the one on a cat's plate."""
    pairs = "".join(f'<path d="M0,{y} L{-w},{y+w*.42} M0,{y} L{w},{y+w*.42}" stroke="%s" stroke-width="%s"/>'
                    for y, w in ((6, 12), (12, 11.5), (18, 9.8), (24, 7.4), (29.6, 5)))
    spine = '<path d="M0,2 L0,36" stroke="%s" stroke-width="%s"/>'
    end = "M0,34 L-5.6,39.6 C-2,38.6 2,38.6 5.6,39.6Z"
    return draw("fish bones", -15.5, 0, pairs % (("#000", 4.6)*5) + spine % ("#000", 5.4)
                + f'<path d="{end}" fill="#000" stroke="#000" stroke-width="2.6"/>'
                + pairs % ((BONE, 2.1)*5) + spine % (BONE, 2.9) + f'<path d="{end}" fill="{BONE}"/>'
                + f'<path d="M.8,2 L.8,36" stroke="{SHADE}" stroke-width="1"/>')


# Eyes of the four fish that were drawn by hand, in cell pixels like the crowd's designs.
FIRST_FISH = {
    "fred": ((71.1, 24, 5.3, 7.2), (58.2, 24, 6.6, 7.2)), "yellow": ((72.3, 23.8, 6.7, 7.5), (55.9, 23.8, 8.1, 7.5)),
    "spotted": ((83.3, 18.6, 4.5, 5.2), (61.2, 17.9, 5.5, 5.2)), "salmon": ((86.5, 31.8, 5.7, 7.2), (64.6, 34.7, 9.3, 10)),
}


def fish_faces():
    """Where the small fish have their eyes, for the bones and the soot."""
    sys.path.insert(0, str(Path(__file__).resolve().parent/"street"))
    from bake import ORDER, assets
    designs = assets(["surf", "bathers", "beach", "neighbors", "downtown"])
    left, top, width, height = 3, 2, 106, 156  # The crop in src/render/civilian.c.
    looks = [(name, eyes, 0, f"civilian-{name}.png", 0) for name, eyes in FIRST_FISH.items()]
    looks += [(key, designs[key].eyes, designs[key].lids, f"civilian-crowd-{i//5}.png", i % 5*640)
              for i, key in enumerate(ORDER)]
    rows = ["// Written by tools/king_jelly.py: two eyes and the back of the head for every look.\n"]
    for key, eyes, lids, sheet, row in looks:
        cells = []
        for x, y, rx, ry in eyes:
            # Lowered lids hide the upper part.
            y, ry = y+ry*lids, ry*(1-lids)
            cells.append("{" + ",".join(f"{n:.4f}f" for n in ((x-left)/width, (y-top)/height, rx/width, ry/height)) + "}")
        with Image.open(ASSETS/"desktop"/sheet) as image:
            level = row+round(max(y+ry for x, y, rx, ry in eyes))+3
            back = next(x for x in range(left, 112) if image.getpixel((x, level))[3] >= 128)
        rows.append(f"    {{{{{','.join(cells)}}},{(back-left)/width:.4f}f}}, // {key}\n")
    (ASSETS.parent/"tests/king_jelly_fish.inc").write_text("".join(rows), encoding="utf-8")


def main():
    library = Path(sys.argv[1]) if len(sys.argv) > 1 else ASSETS/"moves-in"

    def supplied(name):
        return Image.open(library/name).convert("RGBA")

    parts = {
        "pink bell": pink_bell(), "glass bell": glass_bell(), "glass frill": frill(),
        "pink arm": arm("pink arm", 13, 11.6, 2.6, PINK_INK, "#cc4499", "#ff66aa", "#ff9fd0"),
        "glass arm": arm("glass arm", 7.6, 5.6, 2, GLASS_INK, "#8848ce", "#c788fa", "#ff8fd6"),
        "pink spot": draw("pink spot", -12, -12, '<circle r="10" fill="#dd0055"/>'),
        "glass spot": draw("glass spot", -11, -11, '''<circle r="9.2" fill="#ff4fae" fill-opacity=".82"
            stroke="#a81f86" stroke-width="1.6"/>'''),
        "pink shine": draw("pink shine", 11, 9, '''<g fill="#fbfbdc"><circle cx="21" cy="19" r="6.2"/>
            <circle cx="33.4" cy="26" r="2.3"/></g>'''),
        "glass shine": draw("glass shine", 0, 14, '''<g fill="#fffaff"><circle cx="13" cy="28" r="4.2"/>
            <circle cx="20.4" cy="35" r="1.7"/></g>'''),
        "kevin crown": crown("kevin crown", supplied("characters/kevin/portraits/KevinPortrait.png"),
                             KEVIN_CROWN, 54, 51),
        "neptune crown": crown("neptune crown", supplied("characters/king-neptune/portraits/KingNeptunePortrait.png"),
                               NEPTUNE_CROWN, 50, 46),
        "glow": glow(), "star": supplied("shared/effects/Fx_SlimStar.png"),
        "bone": limb(), "hand": hand(), "foot": foot(), "socket": socket(), "teeth": teeth(), "ribs": ribs(),
        "nose": draw("nose", -4.5, -4.5, '''<path d="M-.3,-3 C-3.4,-1 -3.8,3 -2.2,3.2 C-1.2,3.2 -.6,2.2 -.3,1.4Z
            M.5,-3 C3.4,-1 3.8,3 2.2,3.2 C1.4,3.2 .8,2.2 .5,1.4Z" fill="#000"/>'''),
        "fish skull": fish_skull(), "fish bones": fish_bones(),
    }
    sheet = Image.new("RGBA", (1152, 784))
    for name, image in parts.items():
        x, y, w, h = PARTS[name]
        assert image.size == (w, h), (name, image.size)
        sheet.paste(image, (x, y))
    sheet.save(ASSETS/"desktop/king-jelly.png", optimize=True)
    fish_faces()


if __name__ == "__main__":
    main()
