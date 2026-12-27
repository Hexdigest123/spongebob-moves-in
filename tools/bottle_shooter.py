"""Draw the bottle shooter at rest from its rig (Pillow + NumPy).

Usage: python tools/bottle_shooter.py

The supplied sheet only has the parts. This picture serves the Build cards, the click
mask and the shadow. In town the game poses the rig in the same frame, so SIZE, ORIGIN
and SCALE have to agree with src/render/winter.c.
"""
import struct
from pathlib import Path

import numpy as np
from PIL import Image

ASSETS = Path(__file__).resolve().parents[1] / "assets"
RIG = ASSETS / "desktop/rigs/bottle-shooter.rig"
SHEET = ASSETS / "moves-in/shared/obb/events/XmasListShooter.png"
SIZE, ORIGIN, SCALE = (256, 284), (162, 222), 72.4  # Pixels, and pixels per unit of the model.
FINE = 4  # Samples per pixel and axis.


def body():
    """Corners of the shooter's triangles in the first frame, without its bottle: x, y, z, u, v."""
    data = RIG.read_bytes()
    joints, count, solid, faces, _ = struct.unpack_from("<5H", data, 4)
    at = 16 + 24*joints
    point = np.dtype([("uv", "<f4", 2), ("joint", "u1", 4), ("local", "<f4", (4, 4))])
    points = np.frombuffer(data, point, count, at)
    at += point.itemsize*count
    index = np.frombuffer(data, "<u2", 3*solid, at)
    pose = np.frombuffer(data, "<f4", 12*joints, at + 6*faces + 4).reshape(joints, 3, 4)
    where = np.einsum("nkij,nkj->ni", pose[points["joint"]], points["local"])
    return np.hstack([where, points["uv"]])[index].reshape(-1, 3, 5)


sheet = np.asarray(Image.open(SHEET).convert("RGBA")).astype(float)
wide, high = SIZE[0]*FINE, SIZE[1]*FINE
picture, near = np.zeros((high, wide, 4)), np.full((high, wide), -np.inf)
for corners in body():
    x, y = ORIGIN[0] + SCALE*corners[:, 0], ORIGIN[1] - SCALE*corners[:, 1]
    x, y = x*FINE, y*FINE
    left, right, top, bottom = int(x.min()), int(x.max()) + 1, int(y.min()), int(y.max()) + 1
    across, down = np.meshgrid(np.arange(left, right) + .5, np.arange(top, bottom) + .5)
    area = (x[1]-x[0])*(y[2]-y[0]) - (x[2]-x[0])*(y[1]-y[0])
    b = ((across-x[0])*(y[2]-y[0]) - (x[2]-x[0])*(down-y[0])) / area
    c = ((x[1]-x[0])*(down-y[0]) - (across-x[0])*(y[1]-y[0])) / area
    z, u, v = (((1-b-c)[..., None]*corners[0] + b[..., None]*corners[1] + c[..., None]*corners[2])[..., 2:]
               .transpose(2, 0, 1))
    # Bilinear, as the graphics card reads the sheet.
    u, v = np.clip(u*sheet.shape[1]-.5, 0, sheet.shape[1]-1.001), np.clip(v*sheet.shape[0]-.5, 0, sheet.shape[0]-1.001)
    i, j = u.astype(int), v.astype(int)
    p, q = (u-i)[..., None], (v-j)[..., None]
    color = (sheet[j, i]*(1-p) + sheet[j, i+1]*p)*(1-q) + (sheet[j+1, i]*(1-p) + sheet[j+1, i+1]*p)*q
    part = np.s_[top:bottom, left:right]
    shown = (b >= 0) & (c >= 0) & (b+c <= 1) & (color[..., 3] >= .46*255) & (z > near[part])
    near[part][shown] = z[shown]
    picture[part][shown] = np.c_[color[shown][:, :3], np.full(shown.sum(), 255)]
picture = picture.reshape(SIZE[1], FINE, SIZE[0], FINE, 4)
alpha = picture[..., 3].mean((1, 3))
color = picture[..., :3].sum((1, 3)) / np.maximum(1, (picture[..., 3] > 0).sum((1, 3)))[..., None]
out = ASSETS / "desktop/bottle-shooter.png"
Image.fromarray(np.dstack([color, alpha]).round().astype(np.uint8)).save(out, optimize=True)
print(out.relative_to(ASSETS.parent), SIZE)
