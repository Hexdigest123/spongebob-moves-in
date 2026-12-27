"""Rebuild the ghost ship's sheet from the supplied picture (Pillow + NumPy).

Usage: python tools/ghost_ship.py [--check FOLDER]

There is one supplied view, assets/moves-in/shared/frames/obj_portraits/GhostShip.png,
with the glow and the lit panes painted in. The sheet takes it apart so that the night
can shade the ship but not its light, and so that the paddle wheel can turn. Draw from
the bottom up, all in the frame of the ship:

    x  552  the light: the picture's glow, and the lit panes behind holes in the ship
    x 1104  the wheel, 12 steps of 5 degrees in 3 columns: first its glow,
    x 1506  then the paddles
    x    0  the ship

The hull, the house, the wheel's ring and its hub are the supplied pixels. Only the
paddles behind the ring are redrawn. Step 0 has them where the picture has them.
"""
import argparse
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

ASSETS = Path(__file__).resolve().parents[1] / "assets"
SOURCE = ASSETS / "moves-in/shared/frames/obj_portraits/GhostShip.png"
RIM = 8                       # Clear pixels added around the picture.
W, H = 536 + 2*RIM, 571 + 2*RIM
STEPS, COLUMNS = 12, 3        # Paddle frames.
LEFT, TOP, CW, CH = 2, 222, 134, 208  # Where such a frame lies in the picture.
FINE = 8                      # Drawing scale for smooth edges.

# The wheel in the picture: its middle, the paddle pointing up, and one a quarter turn
# on. Fitted to the five paddle ends in view, which are 60 degrees apart to a pixel.
MIDDLE, UP, ON = np.array([60. + RIM, 344 + RIM]), np.array([-14.4, -62.7]), np.array([47.2, -9.2])
AXLE = np.array([98., -49])   # From a paddle's near end to its far one, behind the house.
THICK, ROOT = .125, .2
INK, GLOW = (34, 51, 68), (34, 255, 119)
FALLOFF = [255, 210, 157, 125, 95, 60, 35, 16, 7, 3, 0]  # Measured, by distance from the outline.
# Colors from the picture by the turn of the paddle in degrees: broad side, outer edge, near end.
PAINT = {0: ((119, 153, 153), (138, 166, 189), (68, 85, 102)), 60: ((51, 68, 85), (136, 153, 170), (68, 85, 102)),
         120: ((68, 85, 102), (85, 102, 119), (60, 77, 94)), 180: ((34, 34, 68), (51, 68, 85), (68, 85, 102)),
         240: ((34, 68, 68), (51, 68, 85), (51, 68, 85)), 300: ((136, 153, 170), (136, 153, 170), (68, 85, 102))}

# Everything left of the hull, the wall and the eaves.
OPEN = [(x + RIM, y + RIM) for x, y in [
    (124.5, 196), (124.3, 240), (121.5, 250), (118, 260), (110, 274), (109.6, 279.2), (121, 284.5), (121, 332.2),
    (100, 342.6), (79, 353.2), (74.8, 357.5), (78, 367), (80.4, 377), (82.4, 385), (84.2, 392), (86.4, 401),
    (88, 408), (90, 417), (92, 424), (-RIM, 424), (-RIM, 196)]]


def cover(polygon):
    mask = Image.new("L", (W*FINE, H*FINE))
    ImageDraw.Draw(mask).polygon([(x*FINE, y*FINE) for x, y in polygon], fill=255)
    return np.asarray(mask.resize((W, H), Image.Resampling.BOX)) / 255


def rim(ink, middle, near, far):
    """Outline of a black-edged shape: along each ray, the first and the last ink of a range."""
    turns = np.linspace(0, 2*np.pi, 180, endpoint=False)
    ring = []
    for turn in turns:
        way = np.array([np.cos(turn), np.sin(turn)])
        radii = np.arange(near(turn), far(turn), .25)
        x, y = (middle[:, None] + way[:, None]*radii).astype(int)
        hit = radii[ink[y, x]]
        ring.append((hit.min(), hit.max()+.5) if len(hit) else (np.nan, np.nan))
    outline = []
    for side in np.array(ring).T:
        good = np.isfinite(side)
        side = np.interp(turns, turns[good], side[good], period=2*np.pi)
        # A ray can catch the outline of a paddle too. The median takes such notches out.
        side = np.median([np.roll(side, k) for k in range(-4, 5)], axis=0)
        outline.append([tuple(middle + r*np.array([np.cos(t), np.sin(t)])) for r, t in zip(side, turns)])
    return outline


def distance(inside, reach):
    """Distance in pixels to the nearest pixel of a shape, up to reach."""
    best = np.where(inside, 0., reach + 1.)
    wide = np.pad(inside, reach)
    for dy in range(-reach, reach+1):
        for dx in range(-reach, reach+1):
            d = np.hypot(dx, dy)
            if 0 < d <= reach:
                hit = wide[reach+dy:reach+dy+inside.shape[0], reach+dx:reach+dx+inside.shape[1]]
                best = np.where(hit & (d < best), d, best)
    return best


def tone(turn, part):
    at = (turn % 360) / 60
    a, b = PAINT[int(at) % 6 * 60][part], PAINT[(int(at)+1) % 6 * 60][part]
    return tuple(int(round(p + (at % 1)*(q-p))) for p, q in zip(a, b))


def paddles(turn):
    """Six boards around an axle, seen like the ship, on a page of its size."""
    k, corner = 6, np.array([LEFT, TOP])
    page = Image.new("RGBA", (CW*k, CH*k))
    draw = ImageDraw.Draw(page)

    def face(points, color):
        points = [tuple((p + MIDDLE - corner)*k) for p in points]
        if color:
            draw.polygon(points, fill=(*color, 255))
        draw.line(points + points[:2], fill=(*INK, 255), width=round(1.5*k), joint="curve")

    across = AXLE/np.hypot(*AXLE)
    upright = np.array([-across[1], across[0]])
    face([11*upright, 11*upright+AXLE, -11*upright+AXLE, -11*upright], (34, 34, 68))
    boards = []
    for i in range(6):
        angle = np.deg2rad(turn + 60*i)
        end = np.cos(angle)*UP + np.sin(angle)*ON
        side = THICK/2*(np.cos(angle)*ON - np.sin(angle)*UP)
        # The broad side in view is the one from which the axle leads away.
        normal = np.array([-end[1], end[0]])
        if (normal @ side)*(normal @ across) < 0:
            side = -side
        boards.append((end @ across/max(abs(end @ upright), 1e-6), turn + 60*i, end, side))
    # On any line along the axle, the board whose near end lies farther along it is in front.
    for _, angle, end, side in sorted(boards, key=lambda b: b[0]):
        root = ROOT*end
        broad = [root+side, end+side, end+side+AXLE, root+side+AXLE]
        face(broad, tone(angle, 0))
        if end @ across > 0:
            # The picture gives the outer edge a wide light rim.
            strip = [.925*end+side, end+side, end+side+AXLE, .925*end+side+AXLE]
            draw.polygon([tuple((p + MIDDLE - corner)*k) for p in strip], fill=(*tone(angle, 1), 255))
            face([end-side, end+side, end+side+AXLE, end-side+AXLE], tone(angle, 1))
            face(broad, None)
        face([root-side, end-side, end+side, root+side], tone(angle, 2))
    full = np.zeros((H, W, 4))
    full[TOP:TOP+CH, LEFT:LEFT+CW] = np.asarray(page.resize((CW, CH), Image.Resampling.BOX))
    return full


def bleed(color, solid, rounds=6):
    """Carry the colors of a shape past its edge, so that filtering never mixes in black."""
    color, known = color.astype(float).copy(), solid.copy()
    for _ in range(rounds):
        total, count = np.zeros_like(color), np.zeros(known.shape)
        for dy in (-1, 0, 1):
            for dx in (-1, 0, 1):
                near = np.roll(known, (dy, dx), (0, 1))
                total += np.roll(color, (dy, dx), (0, 1))*near[..., None]
                count += near
        fresh = ~known & (count > 0)
        color[fresh] = total[fresh]/count[fresh][:, None]
        known |= fresh
    return color


def layer(color, alpha):
    return np.dstack([np.broadcast_to(np.asarray(color, float), (H, W, 3)), 255*alpha])


def build():
    source = np.pad(np.asarray(Image.open(SOURCE).convert("RGBA")).astype(float), ((RIM, RIM), (RIM, RIM), (0, 0)))
    assert source.shape == (H, W, 4)
    color, alpha = source[..., :3].copy(), source[..., 3]/255
    luma = color @ (.299, .587, .114)
    light = color[..., 1] - np.maximum(color[..., 0], color[..., 2])
    ink = (alpha == 1) & (luma < 24)

    # Ring and hub, traced along their own black outline.
    def tilt(turn):  # Radius of the wheel in this direction, for the search range.
        return 1/np.hypot(*np.linalg.solve(np.c_[UP, ON], [np.cos(turn), np.sin(turn)]))
    inner, outer = rim(ink, np.array([62.+RIM, 344+RIM]), lambda t: .52*tilt(t), lambda t: .92*tilt(t))
    _, hub = rim(ink, np.array([59.+RIM, 350+RIM]), lambda t: 6, lambda t: 17)
    wheel = np.maximum(cover(outer) - cover(inner), cover(hub))
    space = cover(OPEN)
    ship = np.maximum((alpha == 1)*(1-space), np.minimum(space, wheel))
    # Where the wheel's edge was mixed with a paddle or the glow, use its ink.
    edge = (space > .5) & (wheel > 0) & (wheel < 1)
    color[edge] = np.minimum(color[edge], 12)

    house = np.zeros((H, W), bool)
    house[190:420, 130:350] = True
    panes = house & (alpha == 1) & (light >= 70)
    ship[panes] = 0

    # The picture's own glow with its soft edges, and a little of it under the outline.
    outside = (alpha < 1) & (space < .5)
    glow = np.where(outside, alpha, 0)
    for _ in range(2):
        near = np.max([np.roll(glow, (dy, dx), (0, 1)) for dy in (-1, 0, 1) for dx in (-1, 0, 1)], axis=0)
        glow = np.where((alpha == 1) & (space < .5) & (glow == 0), near, glow)
    lit = layer(GLOW, glow)
    lit[outside & (alpha > 0), :3] = source[outside & (alpha > 0), :3]
    behind = distance(panes, 2) <= 2  # They reach a little under their frames, against gaps.
    lit[behind] = source[behind]

    page = np.zeros((max(H, STEPS//COLUMNS*CH), 2*W + 2*COLUMNS*CW, 4))
    page[:H, :W] = layer(bleed(color, ship > .5), ship)
    page[:H, W:2*W] = lit
    under = distance(space >= .5, 2) <= 2  # The paddles reach a little under the hull and the wall.
    for i in range(STEPS):
        boards = paddles(5.*i)
        solid = boards[..., 3]/255*under
        d = distance(np.maximum(ship, solid*(space >= .5)) > .5, len(FALLOFF)-1)
        haze = np.interp(d, range(len(FALLOFF)), np.array(FALLOFF)/255)*(space >= .5)
        frames = (layer(GLOW, haze), layer(bleed(boards[..., :3], boards[..., 3] > 128), solid))
        for part, image in enumerate(frames):
            x, y = 2*W + (part*COLUMNS + i % COLUMNS)*CW, i//COLUMNS*CH
            page[y:y+CH, x:x+CW] = image[TOP:TOP+CH, LEFT:LEFT+CW]
    return Image.fromarray(page.round().clip(0, 255).astype("uint8"))


def compose(sheet, step, back=(52, 68, 96), shade=(1, 1, 1)):
    """The layers as the game stacks them, for checking."""
    def part(box, tint=(1, 1, 1)):
        a = np.asarray(sheet.crop(box)).astype(float)
        a[..., :3] *= tint
        return Image.fromarray(a.round().astype("uint8"))
    out = Image.new("RGBA", (W, H), (*back, 255))
    out.alpha_composite(part((W, 0, 2*W, H)))
    for half, tint in ((0, (1, 1, 1)), (1, shade)):
        x, y = 2*W + (half*COLUMNS + step % COLUMNS)*CW, step//COLUMNS*CH
        out.alpha_composite(part((x, y, x+CW, y+CH), tint), (LEFT, TOP))
    out.alpha_composite(part((0, 0, W, H), shade))
    return out.convert("RGB")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--check", type=Path, help="write comparison pictures to this folder")
    args = parser.parse_args()
    sheet = build()
    sheet.save(ASSETS / "desktop/ghost-ship.png", optimize=True)
    print(f"ghost-ship.png {sheet.size}")
    if args.check:
        back = Image.new("RGBA", (W, H), (52, 68, 96, 255))
        back.alpha_composite(Image.open(SOURCE).convert("RGBA"), (RIM, RIM))
        step = compose(sheet, 0)
        pair = Image.new("RGB", (2*W+10, H))
        pair.paste(back.convert("RGB"), (0, 0))
        pair.paste(step, (W+10, 0))
        pair.save(args.check / "ship-pair.png")
        off = np.abs(np.asarray(back.convert("RGB")).astype(int) - np.asarray(step)).max(2)
        off[:, :140] = 0
        print("outside the wheel: largest difference", off.max(), "and", (off > 24).sum(), "pixels over 24")
        wheel = Image.new("RGB", (6*260, 2*412))
        for i in range(STEPS):
            tile = compose(sheet, i).crop((0, 224, 130, 430)).resize((260, 412), Image.Resampling.NEAREST)
            wheel.paste(tile, (i % 6*260, i//6*412))
        wheel.save(args.check / "ship-wheel.png")
        for name, box in (("zoom", (0, 222, 140, 432)), ("roof", (120, 100, 410, 410)), ("flag", (440, 430, 552, 587))):
            k = 5 if name != "roof" else 3
            w, h = (box[2]-box[0])*k, (box[3]-box[1])*k
            zoom = Image.new("RGB", (2*w+10, h))
            for i, image in enumerate((back.convert("RGB"), step)):
                zoom.paste(image.crop(box).resize((w, h), Image.Resampling.NEAREST), (i*(w+10), 0))
            zoom.save(args.check / f"ship-{name}.png")
