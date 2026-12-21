"""Drawing primitives and registration of the civilian cast.

All positions are cell coordinates. Fish face right. Body art is drawn at
rest; the motion pass supplies the spine, fin and leg poses at each key.
"""
from dataclasses import dataclass


def path(d, fill='none', stroke='none', width=2):
    return f'<path d="{d}" fill="{fill}" stroke="{stroke}" stroke-width="{width}"/>'


def line(d, stroke, width=2):
    return path(d, 'none', stroke, width)


def oval(x, y, rx, ry, fill, stroke='none', width=2):
    return (f'<ellipse cx="{x}" cy="{y}" rx="{rx}" ry="{ry}" fill="{fill}" '
            f'stroke="{stroke}" stroke-width="{width}"/>')


def transform(art, op):
    return f'<g transform="{op}">{art}</g>'


def turn(art, degrees, x, y):
    return transform(art, f'rotate({degrees} {x} {y})')


def tint(color, amount):
    """Interpolate toward white for positive amount, black for negative."""
    toward = 255 if amount > 0 else 0
    rgb = bytes.fromhex(color[1:])
    return '#' + bytes(round(v+(toward-v)*abs(amount)) for v in rgb).hex()


@dataclass(frozen=True)
class Fish:
    key: str
    skin: str                      # Hex RGB
    ink: str                       # Limb outline
    body: str                      # SVG: main silhouette + costume, no limbs or face
    eyes: tuple                    # (x,y,rx,ry) tuples, far eye first
    mouth: tuple                   # (x,y,half-width) of lips
    near: tuple                    # (x,y) near shoulder
    far: tuple                     # (x,y) far shoulder
    hips: tuple                    # (x_center,y,half-spacing) of leg roots, inside garment
    back: str = ''                 # SVG: dorsal fin, tail or hair, behind body
    detail: str = ''               # SVG: front details, drawn over eyes (e.g. spectacle frames)
    lips: str = ''                 # Lip color; empty = simple ink smile or frown
    expression: str = 'frown'      # frown, grin, smile, flat, open, pursed
    whites: str = '#fffefa'
    lashes: bool = False
    lids: float = 0                # 0..0.6 permanently lowered lids
    pupil: float = .39             # Fraction of eye width
    arm: str = ''                  # Fin color defaults to skin
    fin: str = 'long'              # long, paddle, fan, muscle, tiny
    length: float = 33             # Resting fin length (from shoulder to tip)
    sleeve: str = ''               # Optional sleeve color
    legs: str = ''                 # Leg color defaults to skin
    leg_width: float = 6           # Total stroke width before outline
    knee: float = 3                # Forward bend
    shoes: str = ''                # Optional shoe color
    foot: str = ''                 # Foot color defaults to skin
    step: float = 1                # Stride scale .7..1.15
    width: int = 53                # Street width at 78 high (wider for squat fish)
