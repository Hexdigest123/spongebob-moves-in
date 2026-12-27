"""Draw Old Man Jenkins' boat for src/render/jenkins.c (Pillow + rsvg-convert).

The front is the supplied Boat2. There is no supplied rear view, so it's drawn
here from the same measurements, as are the turn signal and the shadow. Himself
is the supplied model, posed in src/render/actors.c.

Atlas: 300x240 cells, both wheelbases centered on (150,160). Rows: driving
toward the viewer (down-left), driving away (up-right). Columns: the boat, its
parts in front of the driver, the lit turn signal.
"""
import argparse
from io import BytesIO
from pathlib import Path
import subprocess
import sys

from PIL import Image, ImageChops, ImageDraw, ImageFilter

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT/'tools/street'))
from design import line, oval, path, turn  # noqa: E402

BOAT = 'shared/frames/debrisdeco/Boat2.png'
W, H, CENTER = 300, 240, (150, 160)
FRONT = (10, 34)  # Boat2's own origin in its cell
SIGNAL = (123, 160), (99, 163)

# Sampled from Boat2.
INK, DECK, SIDE, KEEL = '#222200', '#887733', '#666622', '#554411'
RUST, RUST_INK, CHROME, CHROME_INK = '#884422', '#552211', '#888888', '#333333'
GLASS, GLASS_INK = '#44bbaa', '#337777'
SEAT, SEAT_TOP, SEAM = '#772222', '#883333', '#331111'
COWL, COWL_DARK, COWL_INK = '#6699aa', '#225577', '#223344'


def svg(art, scale=3):
    """Rasterize one cell, supersampled like the crowd sheets."""
    page = (f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" '
            f'stroke-linecap="round" stroke-linejoin="round">{art}</svg>')
    data = subprocess.check_output(['rsvg-convert', '-z', str(scale)], input=page.encode())
    return Image.open(BytesIO(data)).convert('RGBA').resize((W, H), Image.Resampling.LANCZOS)


def rear(a, b, h):
    """Map bow (+a), port (+b) and height to the rear view, in Boat2 pixels."""
    return CENTER[0]+a-b, CENTER[1]-.47*(a+b)-h


def front(a, b, h):
    """The same for Boat2 itself, whose bow points down and left."""
    return CENTER[0]-a+b, CENTER[1]+.47*(a+b)-h


def contact(view):
    """A soft shadow on the ground under the hull."""
    outline = [(-97, 18), (-60, 32), (30, 33), (92, 25), (120, 9), (120, -9), (92, -25), (30, -33), (-60, -32),
               (-97, -18)]
    mask = Image.new('L', (W, H))
    ImageDraw.Draw(mask).polygon([view(a, b, 0) for a, b in outline], fill=125)
    shade = Image.new('RGBA', (W, H), '#10193d')
    shade.putalpha(mask.filter(ImageFilter.GaussianBlur(5)))
    return shade


def curve(points, start=True):
    """A Catmull-Rom path, so the gunwales bend as softly as the original's."""
    p = [points[0]]+list(points)+[points[-1]]
    d = f'M{p[1][0]:.1f} {p[1][1]:.1f}' if start else f'L{p[1][0]:.1f} {p[1][1]:.1f}'
    for i in range(1, len(p)-2):
        c = [p[i][k]+(p[i+1][k]-p[i-1][k])/6 for k in (0, 1)]
        e = [p[i+1][k]-(p[i+2][k]-p[i][k])/6 for k in (0, 1)]
        d += f'C{c[0]:.1f} {c[1]:.1f} {e[0]:.1f} {e[1]:.1f} {p[i+1][0]:.1f} {p[i+1][1]:.1f}'
    return d


BEAM = ((-97, 20), (-78, 28), (-50, 34), (-10, 37), (30, 36), (66, 32), (98, 26), (119, 17), (129, 8), (131, 0))


def sheer(a):
    return 52+15*((a+97)/228)**2


def rail(inset, side, drop=0):
    stern, bow = -97+inset*.9, 131-inset*1.7
    points = []
    for a, b in BEAM:
        a = stern+(a+97)*(bow-stern)/228
        points.append(rear(a, side*max(0, b-inset), sheer(a)-drop))
    return points


def poly(*points):
    return 'M'+'L'.join(f'{x:.1f} {y:.1f}' for x, y in points)+'Z'


def wheel_arch(a):
    x, y = rear(a, -31, 0)
    tire = oval(x-9, y-9, 12, 11, '#000000')
    guard = f'M{x-21} {y-3} L{x-21} {y-22} Q{x-15} {y-43} {x+4} {y-46} Q{x+17} {y-44} {x+17} {y-24} ' \
            f'L{x+16} {y-13} L{x-14} {y+2}Z'
    return tire+path(guard, RUST, RUST_INK, 3)+line(f'M{x-13} {y-24} Q{x-8} {y-36} {x+4} {y-38}', '#a65c33', 3)


def rear_boat():
    outer = curve(rail(0, 1))+curve(rail(0, -1)[::-1], False)+'Z'
    inner = curve(rail(6, 1))+curve(rail(6, -1)[::-1], False)+'Z'
    deck = path(outer, KEEL, INK, 4)+path(inner, DECK, INK, 3)
    deck += line(curve([rear(a, 0, sheer(a)) for a in (72, 92, 112)]), '#665522', 2.4)
    deck += line(curve([rear(a, 0, sheer(a)) for a in (-86, -60, -34)]), '#665522', 2.4)

    # Cockpit: the far wall, the dashboard and the back of the windshield.
    def deckside(a, b, up=0):
        return rear(a, b, sheer(a)+up)
    well = path(poly(deckside(-18, 30), deckside(50, 29), deckside(50, -29), deckside(-18, -30)),
                '#4a3c10', INK, 2.5)
    well += path(poly(deckside(-18, 30), deckside(50, 29), rear(50, 29, 40), deckside(-18, 12)), SIDE)
    shield = poly(deckside(50, 35), deckside(50, 35, 28), deckside(50, -34, 28), deckside(50, -34))
    well += path(shield, GLASS, GLASS_INK, 3.4)
    a, b = deckside(50, 24, 22), deckside(50, 12, 5)
    c, d = deckside(50, 12, 22), deckside(50, 0, 5)
    well += path(poly(a, c, d, b), '#7fd9cc')

    # Starboard, with the same bands, door and guards as the port side.
    side = rail(0, -1)[:-2]
    low = [rear(a, -b, h) for a, b, h in
           ((-97, 17, 14), (-60, 30, 13), (0, 32, 13), (60, 30, 15), (96, 25, 19), (117, 17, 22))]
    hull = path(curve(side)+curve(low[::-1], False)+'Z', KEEL, INK, 4)
    band = [rear(a, -b, h) for a, b, h in
            ((-97, 19, 33), (-50, 33, 32), (0, 35, 33), (50, 32, 36), (90, 26, 41), (118, 17, 45))]
    hull += path(curve(side)+curve(band[::-1], False)+'Z', SIDE, INK, 2.8)
    for a in (-16, 36):
        x, y = rear(a, -36, sheer(a)-2)
        hull += line(f'M{x:.1f} {y:.1f}L{x:.1f} {y+20:.1f}', INK, 2.6)
    x, y = rear(-2, -36, 43)
    hull += turn(oval(x, y, 5.5, 2.4, '#a0a0a0', '#555544', 1), -24, x, y)
    hull += line(curve(rail(3, -1)), KEEL, 6)+line(curve(side), INK, 3.4)+line(curve(rail(6, -1)), INK, 2.6)
    hull += wheel_arch(67)+wheel_arch(-67)

    # The stern: transom, lamps, tailpipe and the old outboard.
    p, s = rear(-97, 20, 52), rear(-97, -20, 52)
    pl, sl = rear(-97, 17, 14), rear(-97, -17, 14)
    stern = path(poly(p, s, sl, pl), SIDE, INK, 3.6)
    stern += path(poly(rear(-97, 18, 32), rear(-97, -18, 32), sl, pl), KEEL, INK, 2.6)
    stern += path(poly(p, s, rear(-97, -20, 46), rear(-97, 20, 46)), KEEL, INK, 2.2)
    for b in (15, -15):
        x, y = rear(-98, b, 39)
        stern += oval(x, y, 3.6, 4.6, '#c83a2c', '#4a1713', 1.8)+oval(x-1, y-1.6, 1.1, 1.2, '#ff9a80')
    x, y = rear(-99, -12, 11)
    stern += path(f'M{x+5} {y-6} L{x-8} {y} Q{x-12} {y+5} {x-7} {y+7} L{x+8} {y+1}Z', CHROME, CHROME_INK, 2.2)
    stern += oval(x-8.5, y+3.5, 2.7, 3.6, '#1c1c1c', CHROME_INK, 1.4)
    x, y = rear(-108, 0, 60)
    stern += path(f'M{x-5} {y+8} L{x+7} {y+8} L{x+5} {y+42} Q{x+7} {y+52} {x-3} {y+53} L{x-4} {y+42}Z',
                  COWL_DARK, COWL_INK, 2.6)
    stern += oval(x-7, y+45, 3.2, 8, '#9fb4bb', COWL_INK, 2)
    stern += path(f'M{x-17} {y+6} Q{x-19} {y-15} {x-1} {y-19} Q{x+17} {y-17} {x+17} {y+7} '
                  f'L{x+15} {y+14} Q{x} {y+20} {x-15} {y+12}Z', COWL, COWL_INK, 2.8)
    stern += path(f'M{x-17} {y+5} Q{x} {y+13} {x+17} {y+6} L{x+15} {y+14} Q{x} {y+20} {x-15} {y+12}Z',
                  COWL_DARK, COWL_INK, 2)
    stern += line(f'M{x-11} {y-3} Q{x-9} {y-11} {x-2} {y-13}', '#a5cbd6', 3)
    return deck+well+hull+stern


def rear_bench():
    """The back of the seat hides everything below his collar."""
    a, b = rear(-13, 33, 81), rear(-13, -33, 81)
    c, d = rear(-18, -32, 54), rear(-18, 32, 54)
    art = path(f'M{d[0]:.1f} {d[1]:.1f}L{a[0]:.1f} {a[1]+6:.1f}Q{a[0]+1:.1f} {a[1]-1:.1f} {a[0]+8:.1f} {a[1]+2:.1f}'
               f'L{b[0]-5:.1f} {b[1]-3:.1f}Q{b[0]+3:.1f} {b[1]+1:.1f} {b[0]+2:.1f} {b[1]+8:.1f}'
               f'L{c[0]:.1f} {c[1]:.1f}Z', SEAT, SEAM, 3.2)
    art += path(poly((a[0]+3, a[1]+3), (b[0]-2, b[1]), (b[0]-2, b[1]+8), (a[0]+2, a[1]+11)), SEAT_TOP)
    for t in (.25, .5, .75):
        x, y = a[0]+(b[0]-a[0])*t, a[1]+(b[1]-a[1])*t
        u, v = d[0]+(c[0]-d[0])*t, d[1]+(c[1]-d[1])*t
        art += line(f'M{x:.1f} {y+2:.1f}L{u:.1f} {v:.1f}', SEAM, 2.6)
    return art


def in_front(boat, outline):
    """The parts of the boat inside an outline, to go over the driver."""
    mask = Image.new('L', (W*4, H*4))
    ImageDraw.Draw(mask).polygon([(x*4, y*4) for x, y in outline], fill=255)
    part = boat.copy()
    part.putalpha(ImageChops.multiply(boat.getchannel('A'), mask.resize(boat.size, Image.Resampling.BOX)))
    return part


def front_cover(boat):
    """The windshield, the hood and the near gunwale."""
    edge = ((40, 38), (54.5, 44.5), (125.5, 77), (125.5, 103), (141, 97), (161, 88.5), (181, 79.5), (196, 73),
            (214, 64), (230, 56.5), (240, 50.5), (247, 44), (264, 44))
    return in_front(boat, [(x+FRONT[0], y+FRONT[1]) for x, y in edge]+[(274, H), (50, H)])


def rear_cover(boat):
    """The deck behind the seat, the near gunwale and the seat itself."""
    edge = [rear(-18, 40, 54), rear(-18, -30, 58)]+[p for p in rail(6, -1) if p[0] > rear(-18, -30, 0)[0]]
    cover = in_front(boat, edge+[(W, 0), (W, H), (0, H), (0, edge[0][1])])
    cover.alpha_composite(svg(rear_bench()))
    return cover


def signal(x, y, lit):
    """The amber lamp on the fender. The halo is only in the lit cell."""
    lens = oval(x, y, 6.6, 6.2, '#ffb52e' if lit else '#a8611c', '#4a2a12', 2.2)
    if not lit:
        return line(f'M{x} {y+5}L{x+1} {y+13}', CHROME_INK, 5)+line(f'M{x} {y+5}L{x+1} {y+13}', CHROME, 2.4)+lens \
            + oval(x-2, y-2.2, 1.7, 1.4, '#d99a58')
    halo = ('<radialGradient id="halo"><stop offset="0" stop-color="#ffd56a" stop-opacity=".85"/>'
            '<stop offset=".35" stop-color="#ffb638" stop-opacity=".34"/>'
            '<stop offset="1" stop-color="#ffa51e" stop-opacity="0"/></radialGradient>')
    return halo+oval(x, y, 23, 23, 'url(#halo)')+lens+oval(x-1.4, y-1.6, 2.9, 2.5, '#fff6c8')


def atlas(library):
    boat = Image.open(library/BOAT).convert('RGBA')
    toward, away = Image.new('RGBA', (W, H)), svg(rear_boat())
    toward.paste(boat, FRONT)
    sheet = Image.new('RGBA', (3*W, 2*H))
    for row, (hull, cover, view) in enumerate(((toward, front_cover, front), (away, rear_cover, rear))):
        under = contact(view)
        under.alpha_composite(hull)
        over = cover(hull)
        over.alpha_composite(svg(signal(*SIGNAL[row], False)))
        for column, image in enumerate((under, over, svg(signal(*SIGNAL[row], True)))):
            sheet.paste(image, (column*W, row*H))
    return sheet


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument('output', nargs='?', type=Path, default=ROOT/'assets/desktop/jenkins-boat.png')
    parser.add_argument('--library', type=Path, default=ROOT/'assets/moves-in', help='the full local import')
    options = parser.parse_args()
    atlas(options.library).save(options.output, optimize=True)
    print(options.output)


if __name__ == '__main__':
    main()
