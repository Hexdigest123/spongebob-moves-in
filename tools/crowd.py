"""Bake the player's crowd cutouts and per-pose lip positions (NumPy + OpenCV).

Export civilian-crowd.aseprite with seven columns, no trimming or padding.
Each tagged frame is one resident, in save order. From the project root:

    aseprite -b assets/desktop/civilian-crowd.aseprite --sheet-columns 7 --sheet poses.png
    python tools/crowd.py poses.png

The renderer uses a shared texture for all 49 designs. Every resident gets
four rows of four poses: rest, breath, blink, eight steps, then five meal
poses. Positions below refer to the untrimmed 96 x 136 Aseprite cells.
"""
import argparse
from pathlib import Path

import cv2
import numpy as np

ROOT = Path(__file__).resolve().parents[1]
W, H = 96, 136
Y, X = np.indices((H, W), dtype=np.float32)

# Incidental ID, mouth, eye region, split between the feet, hip line.
# Never reorder: the position in this list plus four is the saved look.
CAST = [
    ('37B', 62, 67, 48, 42, 71, 60, 46, 114),
    ('38', 61, 50, 39, 26, 64, 44, 50, 111),
    ('38A', 63, 50, 42, 27, 67, 45, 53, 112),
    ('39', 60, 57, 48, 27, 64, 44, 40, 108),
    ('40', 55, 50, 46, 18, 67, 31, 50, 109),
    ('37A', 51, 65, 30, 35, 53, 54, 35, 115),
    ('25', 52, 45, 37, 25, 56, 35, 46, 105),
    ('26', 53, 49, 39, 27, 57, 43, 48, 103),
    ('27', 56, 56, 58, 32, 78, 50, 48, 114),
    ('28', 82, 99, 50, 61, 66, 77, 48, 115),
    ('29', 85, 98, 64, 72, 77, 87, 44, 117),
    ('22', 69, 56, 46, 34, 76, 54, 58, 107),
    ('23', 82, 61, 53, 44, 69, 55, 51, 119),
    ('23A', 82, 62, 52, 45, 68, 56, 50, 120),
    ('24', 66, 82, 42, 68, 72, 78, 48, 121),
    ('24A', 75, 77, 83, 60, 87, 65, 39, 114),
    ('12', 76, 35, 48, 23, 61, 36, 52, 108),
    ('13', 73, 32, 43, 18, 60, 32, 53, 104),
    ('14', 62, 44, 42, 20, 71, 36, 52, 112),
    ('15', 81, 89, 66, 74, 85, 84, 40, 118),
    ('16', 70, 84, 48, 46, 69, 66, 48, 122),
    ('17', 70, 59, 39, 44, 66, 61, 44, 117),
    ('18', 74, 100, 40, 68, 82, 85, 51, 113),
    ('7', 62, 57, 58, 35, 75, 47, 48, 110),
    ('7A', 62, 56, 59, 34, 75, 48, 47, 109),
    ('8', 63, 51, 51, 21, 77, 37, 47, 105),
    ('9', 73, 66, 46, 45, 63, 62, 48, 107),
    ('10', 82, 94, 52, 66, 89, 86, 42, 116),
    ('66', 52, 35, 38, 15, 61, 32, 54, 112),
    ('68', 68, 27, 43, 9, 58, 24, 43, 98),
    ('69', 80, 54, 46, 29, 70, 47, 64, 116),
    ('70', 56, 57, 48, 29, 78, 53, 55, 114),
    ('71', 47, 57, 26, 35, 69, 51, 50, 108),
    ('83', 77, 58, 0, 0, 0, 0, 50, 116),
    ('85', 76, 50, 63, 29, 85, 42, 50, 100),
    ('96', 57, 41, 35, 13, 56, 28, 46, 120),
    ('97', 49, 31, 26, 5, 50, 22, 44, 90),
    ('98', 55, 30, 37, 10, 58, 23, 47, 98),
    ('99', 53, 31, 38, 12, 56, 25, 46, 108),
    ('100', 52, 35, 29, 10, 51, 26, 47, 103),
    ('101', 49, 23, 33, 7, 50, 17, 45, 98),
    ('102', 51, 71, 38, 56, 54, 67, 49, 103),
    ('106', 54, 26, 38, 7, 56, 19, 52, 97),
    ('107', 54, 39, 36, 15, 54, 34, 49, 95),
    ('107B', 54, 38, 35, 14, 55, 34, 50, 95),
    ('107C', 54, 38, 35, 14, 55, 34, 50, 94),
    ('108', 58, 38, 39, 7, 62, 25, 51, 92),
    ('109', 45, 71, 33, 56, 49, 69, 45, 117),
    ('110', 52, 43, 40, 20, 60, 38, 49, 110),
]

# Eyelids are drawn inside the eye outlines. Each ellipse is relative to
# the center of the eye region. Some figures are in profile or wear glasses.
LIDS = [
    [(-3,0,6,7),(9,4,4,5)], [(-3,0,6,6),(6,-2,4,5)], [(-3,0,6,6),(6,-2,4,5)],
    [(-3,0,4,7),(5,0,4,6)], [(-3,0,6,6),(7,1,4,5)], [(-3,1,7,8),(7,-2,5,6)],
    [(-5,5,4,4),(7,4,4,4)], [(-6,3,4,3),(7,1,4,3)], [(-1,1,5,8),(7,1,3,6)],
    [(0,0,6,5)], [(0,2,5,5)], [(-8,1,4,7),(11,0,4,6)],
    [(-8,1,4,4)], [(-6,0,4,4)], [], [],
    [(2,1,4,4)], [(0,1,4,3)], [(-9,2,6,7),(7,0,5,6)],
    [], [(0,2,9,8)], [(-5,1,5,5),(14,-2,4,4)],
    [], [(-3,-1,3,4),(4,-2,3,3)], [(-4,-2,3,4),(4,-2,3,3)],
    [(-2,-1,5,5),(9,-1,5,4)], [(2,0,7,7)], [(-11,2,7,7),(11,1,5,5)],
    [(-3,-1,5,5),(6,1,5,5)], [(-3,2,5,8),(10,-1,4,6)], [(-4,1,6,4),(5,-2,4,4)],
    [(-6,-1,8,7),(6,0,5,6)], [(-11,1,6,6),(12,0,7,5)], [], [(-6,2,4,4),(6,1,4,4)],
    [(-2,1,6,6),(7,1,4,5)], [(-6,-1,5,6),(3,-1,5,5)], [(-3,-1,5,5),(6,-1,4,4)],
    [(-3,0,5,5),(5,0,4,4)], [(-4,0,6,6),(5,0,4,5)], [(-3,1,4,4),(5,1,4,4)],
    [(-3,1,4,4),(5,0,3,4)], [(-4,1,4,4),(3,1,3,3)], [(-4,1,6,6),(5,1,4,5)],
    [(-4,1,6,6),(5,1,4,5)], [(-4,1,6,6),(5,1,4,5)], [(-4,1,5,7),(5,2,4,5)],
    [(-3,1,5,5),(4,0,4,5)], [(-6,1,6,6),(4,-1,4,5)],
]


def close_eyes(image, marks, eyes):
    _, _, _, x0, y0, x1, y1, _, _ = marks
    result = image.copy()
    # Sample the head color near each eye, avoiding the white of the eye,
    # pupil and outlines. Work in premultiplied BGR throughout.
    area = image[max(0, y0-3):y1+5, max(0, x0-4):x1+4]
    color = area[(area[:, :, 3] > .94) & (np.ptp(area[:, :, :3], axis=2) > .14) &
                 (area[:, :, :3].mean(axis=2) > .4)]
    tint = np.median(color[:, :3], axis=0)*.89 if color.size else [.76, .68, .68]
    for dx, dy, rx, ry in eyes:
        x, y = (x0+x1)//2+dx, (y0+y1)//2+dy
        # Keep the whites and outer contour under a shaded lid.
        u, v = (X-x)/rx, (Y-y)/ry
        r = np.sqrt(u*u+v*v)
        edge = np.clip((r-.78)*5, 0, 1)
        lash = np.clip(1.45-abs(v-.31+.5*u*u)*ry, 0, 1)
        shade = np.maximum(edge, lash)
        paint = (1-shade[:, :, None])*tint + shade[:, :, None]*[.16, .11, .13]
        a = np.clip((1.08-r)*9, 0, 1)[:, :, None]
        result[:, :, :3] = result[:, :, :3]*(1-a) + paint*image[:, :, 3:]*a
    return result

# Progress through a stride: foot separation, height of the passing foot
# (sign selects the side), knee compression, shoulder lead.
WALK = [(1, 0, 1, 1), (.72, .62, 3, .7), (0, 1, 1.8, 0), (-.68, .68, 0, -.7),
        (-1, 0, 1, -1), (-.72, -.62, 3, -.7), (0, -1, 1.8, 0), (.68, -.68, 0, .7)]

# Head tilt in degrees, shoulder drop, vertical mouth opening, lid closure.
FACE = [(0, 0, 1, 0), (-.6, 1.6, 1, 0), (-.35, 1.3, 1, 1)]
MEAL = [(1.8, 1, 1.18, 0), (3.4, 3, 1.55, 0), (1.3, 2, .75, .9),
        (1.4, 1, .84, 0), (-1.6, 0, .76, 1)]


def sample(image, u, v):
    return cv2.remap(image, u.astype(np.float32), v.astype(np.float32), cv2.INTER_LINEAR)


# On these poses the feet overlap or the hem touches one leg. Follow a
# hand-cut seam (row, column) instead of cutting through the forward shoe.
SEAMS = {
    '39': [(114, 39)],
    '26': [(111, 49), (127, 48), (130, 51), (132, 65)],
    '27': [(119, 47), (126, 46), (129, 55)],
    '22': [(111, 60), (125, 59), (128, 62), (130, 84)],
    '12': [(112, 52), (122, 53), (127, 57), (131, 62)],
    '18': [(118, 55)],
    '7': [(115, 46), (120, 46), (126, 43), (128, 60)],
    '7A': [(114, 46), (120, 46), (125, 43), (127, 60)],
    '9': [(111, 44)],
    '68': [(105, 46), (126, 44), (130, 47), (131, 64)],
    '98': [(113, 49)],
    '106': [(102, 51), (125, 50), (131, 59)],
    '108': [(98, 50), (127, 49), (130, 51), (132, 64)],
}


def split_feet(image, key, hip):
    """Keep the entire foot on the same side as its ankle, including toes."""
    far = image.copy()
    near = image.copy()
    if key in SEAMS:
        rows, columns = zip(*SEAMS[key])
        row = rows[0]
        cut = np.interp(Y, rows, columns)
        near[(Y >= row) & (X >= cut)] = 0
        far[(Y >= row) & (X < cut)] = 0
    else:
        for row in range(hip, min(H-5, hip+16)):
            solid = (image[row:, :, 3] > .19).astype(np.uint8)
            n, labels, stats, centers = cv2.connectedComponentsWithStats(solid)
            parts = [i for i in range(1, n) if stats[i, 4] > 4 and stats[i, 3] > 4]
            if len(parts) != 2:
                continue
            left, right = sorted(parts, key=lambda i: centers[i, 0])
            near[row:][labels != left] = 0
            far[row:][labels != right] = 0
            break
        else:
            raise ValueError(f"{key}: mark a seam between the feet")
    legs = []
    for part in (far, near):
        ys, xs = np.where(part[row:, :, 3] > .28)
        ground = row + int(ys.max())
        if ground < H-15:
            raise ValueError(f"{key}: foot at row {ground}")
        room = min(xs.min(), W-1-xs.max())
        legs.append((part, ground, max(0, room-3)))
    return legs, row


def step(image, legs, hip, stride, lift, drop):
    length = H-2-hip
    result = np.zeros_like(image)
    for side, (leg, ground, room) in zip((1, -1), legs):
        height = max(0, side*lift)*min(length*.28, 8)
        t = np.clip((Y-hip)/(length-height), 0, 1)
        knee = 4*t*(1-t)
        # A squat body needs a short, visible step. Let the narrower
        # stances open farther, without stretching long legs out of shape.
        reach = min(room, max(6, min(length*.44, 11)))
        u = X + side*stride*reach*t - min(height*.9, room*.6)*knee
        v = Y + t*(height+ground-(H-2)) - (1-t)*drop
        part = sample(leg, u, v)
        result = part + result*(1-part[:, :, 3:])
    return result


def pose(image, shut, legs, marks, n, motion):
    _, mx, my, _, _, _, _, split, hip = marks
    walking = 3 <= n <= 10
    if walking:
        stride, lift, drop, swing = WALK[n-3]
        angle, opening, blink = .85 + swing*.65, 1, 0
        drop *= motion
    else:
        angle, drop, opening, blink = FACE[n] if n < 3 else MEAL[n-11]
        swing = 0

    # Turn at the hips and keep a planted foot. Taper head motion towards
    # the waistband; squash the mouth and eyelids in local coordinates.
    tilt = np.deg2rad(angle)*motion
    weight = np.clip((H-2-Y)/(H-2-hip), 0, 1)
    u = X - tilt*np.maximum(hip-Y, 0)
    v = Y - (drop+tilt*(X-split))*weight
    if walking:
        v += swing*motion*2*np.clip((X-48)/25, -1, 1)*np.exp(-((Y-hip+20)/20)**2)
    if opening != 1:
        v -= (1-1/opening)*(v-my)*np.exp(-((u-mx)/11)**2-((v-my)/8)**2)
    result = sample(shut if blink else image, u, v)
    if walking:
        # Both maps agree at the hip. The feet can cross without stretching
        # the transparent space between them or sliding their upper body.
        parts, row = legs
        moving = step(image, parts, row, stride, lift, drop)
        result[row:] = moving[row:]

    # Locate the same source point on the warped contour. The bite or straw
    # must always touch visible artwork, even on a narrow lip.
    dist = (u-mx)**2+(v-my)**2
    dist[result[:, :, 3] < .85] = np.inf
    y, x = np.unravel_index(dist.argmin(), dist.shape)
    if dist[y, x] > 25:
        raise ValueError(f"{marks[0]} pose {n}: mouth outside the face")
    return result, (x, y)


def export(frame):
    # Work in premultiplied color while filtering. Raylib needs straight RGBA.
    # Apply the same light low-pass filter to the reference and the deformed
    # poses to reduce the change of sharpness on a sub-pixel turn.
    frame = cv2.GaussianBlur(frame, (3, 3), .42)
    frame[:, :, :3] /= np.maximum(frame[:, :, 3:], .0001)
    out = np.clip(np.rint(frame*255), 0, 255).astype('uint8')
    out[-1] = 0
    # A thin whisker or a stray chart mark can separate when resampled.
    # Keep one continuous figure at the same alpha threshold as picking.
    _, labels, stats, _ = cv2.connectedComponentsWithStats((out[:, :, 3] >= 48).astype(np.uint8))
    main = 1+stats[1:, 4].argmax()
    if np.delete(stats[1:, 4], main-1).sum() > 30:
        raise ValueError("Check detached limbs in the crowd")
    out[(labels != 0) & (labels != main)] = 0
    out[out[:, :, 3] < 12] = 0
    return out


def bake(source):
    poses = cv2.imread(str(source), cv2.IMREAD_UNCHANGED)
    if poses is None or poses.shape != (H*7, W*7, 4):
        raise ValueError("Expected a 672 × 952 RGBA export of the 49 tagged poses")
    sheet = np.zeros((H*28, W*28, 4), dtype=np.uint8)
    rows = ["// Generated by tools/crowd.py. Standing center, transparent top cut, 16 lips."]
    for i, marks in enumerate(CAST):
        key, *_, split, hip = marks
        ox, oy = (i%7)*W, (i//7)*H
        art = poses[oy:oy+H, ox:ox+W].astype(np.float32)/255
        art[:, :, :3] *= art[:, :, 3:]
        legs = split_feet(art, key, hip)
        shut = close_eyes(art, marks, LIDS[i])
        lips = []
        # The shortest and widest bodies carry their weight lower.
        motion = min(1., (hip-np.where(art[:, :, 3] > .5)[0].min())/85)
        for n in range(16):
            frame, (x, y) = pose(art, shut, legs, marks, n, float(motion))
            tx, ty = ox*4+n%4*W, oy*4+n//4*H
            sheet[ty:ty+H, tx:tx+W] = export(frame)
            lips.append(f"{{{x},{y}}}")
        # Trim the same transparent rows across the entire animation. Wide
        # adults keep their height and the two children retain their stature.
        block = sheet[oy*4:oy*4+4*H, ox*4:ox*4+4*W, 3]
        feet = np.where(block[H-8:H, :W] > 128)[1]
        anchor = round((int(feet.min())+int(feet.max())+1)/2)
        top = int((np.where(block > 0)[0] % H).min())
        trim = 0 if key in ('102', '109') else max(0, top-9)
        rows.append(f"    {{{anchor},{trim},{{" + ",".join(lips) + "}}, // " + key)
    cv2.imwrite(str(ROOT / "assets/desktop/civilian-crowd.png"), sheet,
                [cv2.IMWRITE_PNG_COMPRESSION, 9])
    (ROOT / "src/render/crowd.inc").write_text("\n".join(rows)+"\n", encoding="utf-8")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("poses", type=Path)
    bake(parser.parse_args().poses)
