"""Compile the town's reusable, weighted actor rigs. Uses only data from the upload.

Run with Python 3.11+, UnityPy 1.25.4 and NumPy. Runtime builds need none of these.
The RIG1 reader lives in src/render/rig_data.c.
"""
import argparse
import struct
from copy import deepcopy

import numpy as np

import curves
from model import ROOT, Part, Skeleton, clip, parts


# Slug -> model, ordinary animation prefix, optional action and alternate clip.
CAST = {
    "krabs": ("MrKrabs_S", "MrKrabs_S", "MrKrabs_S_CountMoney", None),
    "spongebob": ("SpongeBob_S", "SpongeBob_S", "SpongeBob_S_WalkKite", "SpongeBob_S_IdleBubble"),
    "dave": ("Green_Male_Average_Bare", "Male_Average_Bare", None, None),
    "patrick": ("Patrick_S", "Patrick_Bare", "Patrick_S_MartianWalk", "Patrick_S_Cheer"),
    "squidward": ("Squidward_S", "Squidward_Bare", "Squidward_S_WalkClarinet", None),
    "squilliam": ("Squilliam_S", "Squilliam_Bare", "Squilliam_S_Groom_Walk", "Squilliam_S_Groom_Idle"),
    "sandy": ("Sandy_S", "Sandy_Bare", "Sandy_S_WalkKarate", "Sandy_S_IdleKarate"),
    "judy": ("Pink_Female_Average_Bare", "Female_Average_Bare", None, None),
    "harry": ("Blue_Male_Average_Bare", "Male_Average_Bare", None, None),
    "frank": ("Blue_Male_Minnow_Bare", "Male_Minnow_Bare", None, None),
    "tommy": ("Turquoise_Male_Average_Bare", "Male_Average_Bare", None, None),
    "bill": ("Orange_Male_Anchovy_Bare", "Male_Anchovy_Bare", None, None),
    "plankton": ("Plankton_S", "Plankton_Bare", "Plankton_S_WalkDrum", None),
    "larry": ("LarrytheLobster_S", "LarrytheLobster_Bare", "LarrytheLobster_S_Cheer", "LarrytheLobster_S_Eating"),
    "puff": ("MrsPuff_S", "MrsPuff_Bare", "MrsPuff_S_Cheer", "MrsPuff_S_Eating"),
    "neptune": ("KingNeptune_S", "KingNeptune_Bare", "KingNeptune_S_Cheer", "KingNeptune_Eating"),
    "pearl": ("PearlKrabs_S", "PearlKrabs_Bare", "PearlKrabs_S_Cheer", "PearlKrabs_S_Eating"),
    "gene": ("GeneScallops_S", "GeneScallops_Bare", "GeneScallops_S_Cheer", "GeneScallops_S_Eating"),
    "manray": ("ManRay_S", "ManRay_Bare", "ManRay_S_Cheer", "ManRay_S_Eating"),
    "toasterbot": ("RobotMinion_S_R", "RobotMinion_S", "RobotMinion_S_IdleDance", "RobotMinion_S_IdleShort"),
    "officer": ("PoliceFish_S", "PoliceFish_Bare", "PoliceFish_S_Cheer", "PoliceFish_S_Eating"),
    "kevin": ("KevinSeaCucumber_S", "KevinSeaCucumber_Bare", "KevinSeaCucumber_S_Cheer", "KevinSeaCucumber_S_Eating"),
    "reg": ("Reg_S", "Reg_Bare", "Reg_S_Cheer", "Reg_S_Eating"),
    "gary": ("Gary_S", "Gary_S", None, None),
    # Boardwalk rides have a single clip, which loops.
    "ferris-wheel": ("FerrisWheel_Bare", "FerrisWheel@anim", None, None),
    "rollercoaster": ("Rollercoaster_Bare", "Rollercoaster@anim", None, None),
}
# An outfit is the usual mesh in another skin. What some of them wear on top goes
# into a file of its own, which the town loads only while somebody has one on: the
# parts of these models in this order, and the meal that three residents otherwise
# have as drawings in their usual clothes.
OUTFITS = {
    "krabs": ("MrKrabs_S_Eating", []),
    "spongebob": (None, ["SpongeBob_S_XmasSuit", "SpongeBob_S_Cupid", "SpongeBob_S_Anchor"]),
    "patrick": ("Patrick_S_Eating", ["Patrick_XmassTree_S"]),
    "squidward": ("Squidward_S_Eating", ["Squidward_S_Santa"]),
}
# Tasks.csv 12 (walk_abrasive) and 225 (walk_fancy).
JOB_WALKS = {"spongebob": "SpongeBob_S_WalkAbrasive", "squidward": "Squidward_S_WalkFancy"}
# The rides' meshes use the 2048 px atlas of all buildings. Corner of the
# 512 px cell in it that is also supplied as a sheet of its own.
SHEETS = {"ferris-wheel": (0, 256), "rollercoaster": (1024, 1024)}
# Some corners of their cards reach into the drawing beside them, which leaves
# specks in town, and one card cuts off the coaster's lowest outline. Vertex:
# share of the way to move towards each neighbor, seven texels at the most.
TRIMS = {
    "ferris-wheel": {198: {193: .013, 197: .054}, 206: {201: .013, 205: .054}},
    "rollercoaster": {19: {20: .015}, 22: {21: .015}, 47: {49: .24}, 137: {136: .05, 139: .05},
                      133: {128: -.045}, 134: {128: -.045}},
}


def pads():
    # Retarget a pair of the supplied green open-palmed mitts onto the
    # shorter arms. The far hand is a reflected copy with its own pivot.
    left = Skeleton("Sandy_S_Walk_Karate").skins[0]
    keep = left.ids[:, 0] == 0
    assert not keep[30:].any() and keep[:30].all()
    left.faces = left.faces[(left.faces < 30).all(1)]
    left.uv = left.uv[keep]
    left.ids = left.ids[keep]
    left.local = left.local[keep]
    left.local[:, 0, 0] = -.12
    left.local[:, 0, 1] = (left.local[:, 0, 1] - .28)*.83
    left.local[:, 0, 2] = (left.local[:, 0, 2] + .73)*.83 - .42
    right = deepcopy(left)
    right.local[:, 0, 1] *= -1
    right.ids[:, 0] = 1
    return [left, right]


def pearl_stance(world):
    # Bare_Idle relaxes both arms. Turn the elbows out and the fins back
    # onto the waistband as in the portrait, retaining the breathing motion.
    def turn(degrees):
        a = np.deg2rad(degrees)
        c, s = np.cos(a), np.sin(a)
        return np.array([[c, -s], [s, c]])

    for side, upper, lower in (("L", -15, 83), ("R", 27, -59)):
        shoulder = world["BN_SHOULDER_"+side]
        elbow = world["BN_ELBOW_"+side]
        pivot = shoulder[:, :2, 3]
        rotation = turn(upper)
        shoulder[:, :2, :3] = rotation @ shoulder[:, :2, :3]
        elbow[:, :2, 3] = (elbow[:, :2, 3]-pivot) @ rotation.T + pivot
        elbow[:, 1, 3] += .07
        elbow[:, :2, :3] = .92 * turn(lower) @ elbow[:, :2, :3]


def reg_ankle(skeleton):
    # The right leg's lower edge hangs on its foot and one corner of that
    # foot on the leg. Join both as on the left leg and on Reg_Bare.
    skin, = skeleton.skins
    rest = skeleton.matrices({}, 1)
    for rows, old, new in ((range(167, 178), "BN_FOOT_R", "BN_KNEE_R"), ((226,), "BN_KNEE_R", "BN_FOOT_R")):
        for i in rows:
            assert skin.bones[skin.ids[i, 0]] == old
            skin.ids[i, 0] = skin.bones.index(new)
            skin.local[i, 0] = np.linalg.solve(rest[new][0], rest[old][0] @ skin.local[i, 0])


def reg_bare(skeleton, tracks, frames):
    # Reg_Bare is the same drawing on fewer joints: hip and torso are one
    # part, and so is each arm. Move the S parts exactly as it moves them.
    bare = Skeleton("Reg_Bare")
    poses, bind, rest = bare.matrices(tracks, frames), bare.matrices({}, 1), skeleton.matrices({}, 1)
    whole = {"BN_BODY": "BN_HIP", "BN_ELBOW_L": "BN_SHOULDER_L", "BN_ELBOW_R": "BN_SHOULDER_R",
             "BN_EYES_OPEN": "BN_EYE_OPEN"}
    return {j: poses[whole.get(j, j)] @ np.linalg.inv(bind[whole.get(j, j)]) @ rest[j]
            for j in skeleton.skins[0].bones}


def reg_fist(skeleton, tracks):
    # A take for the smaller Swiss costume, whose joints have the same names.
    # Keep the ordinary body's own lengths. Use the turns as they are and
    # the shifts at his size.
    swiss = Skeleton("Reg_Swiss").rest
    result = {}
    for joint in skeleton.skins[0].bones:
        if joint == "BN_EYES_OPEN":
            continue
        q = tracks[joint]["q"]
        shift = 1.2*(tracks[joint]["p"]-swiss[joint][0])
        if joint == "BN_HIP":
            # The costume hangs its hip straight from the figure. Here the
            # root has turned the axes already.
            x, y, z, w = q.T
            q = np.stack([w+x+y-z, y-x-z-w, x+y+z-w, w-x+y+z], axis=1)/2
            shift = np.stack([-shift[:, 2], -shift[:, 0], shift[:, 1]], axis=1)
        result[joint] = {"p": skeleton.rest[joint][0]+shift, "q": q}
    # The costume shuts two lids over the eyes. Here the open eyes are one
    # card that drops behind the painted lids.
    shut = tracks["BN_EYE_UPLIDS"]["p"][:, 0] < 0
    eyes = np.tile(skeleton.rest["BN_EYES_OPEN"][0], (len(shut), 1))
    eyes[shut, 0] = .104
    result["BN_EYES_OPEN"] = {"p": eyes}
    return result


def motion(skeleton, joints, name, effects=()):
    anim = clip(name)
    frames = round(curves.duration(anim)*30)
    # The scuttle's 6-frame steps and 10-frame upper body repeat at 30.
    if name == "MrKrabs_S_Walk":
        frames = 30
    t = np.arange(frames) / 30
    if name in ("PearlKrabs_S_Eating", "Squilliam_S_Eating", "Reg_S_Eating"):
        # Bring the hands to the lip on the two town bite beats.
        t = np.interp(t*30, [0, 5, 17, 40, 50], [0, 10, 20, 40, 50])/30
    if name == "GeneScallops_S_Eating":
        # In the 60-frame take the fins reach the moustache on frame 10.
        # Match both bites and hold the cup until the last sip at tick 28.
        frames = 50
        t = np.interp(np.arange(frames), [0, 5, 17, 28, 50], [0, 10, 22, 44, 60])/30
    if name == "ManRay_S_Eating":
        # The glove reaches the grille at 16. Match its two wide openings
        # to the bites and keep the hand up through the last sip.
        frames = 50
        t = np.interp(np.arange(frames), [0, 5, 17, 22, 28, 50], [0, 16, 29, 33, 46, 60])/30
    tracks = curves.sample(anim, t)
    if name in ("PearlKrabs_S_Cheer", "PearlKrabs_S_Eating"):
        # In Cheer and Eating the open eye sits flush with the painted lid.
        # Keep the blink timing but give the card Bare_Idle's clearance.
        eye = tracks["BN_EYES_OPEN"]["p"]
        eye[:, 0] = np.where(eye[:, 0] < .11, -.022, .288)
    if name == "MrKrabs_S_CountMoney":
        # This clip omits the root scale curve present on Idle and Walk.
        # Its prop rig already uses model units, not the 100x bind scale.
        tracks["BN_ROOT"] = {"s": np.ones(3)}
    if name == "SpongeBob_S_Eating":
        # This take names its two mouth cards differently and scales the
        # open drawing from its top edge. The town mesh pivots at the lip.
        smile = tracks.pop("BN_MOUTH_SMILEOPEN")
        mouth = tracks.pop("BN_MOUTH_OPENMOUTH")
        tracks["BN_MOUTH_SMILE"] = smile
        tracks["BN_MOUTH_OPEN"] = mouth
        active = smile["p"][:, 0] > 0
        mouth["p"][:] = skeleton.rest["BN_MOUTH_OPEN"][0]
        mouth["p"][:, 0] = np.where(active, -.17, .23)
        # This skin has teeth painted on the body underneath. Keep the
        # closed part of the chew deep enough to cover that second drawing.
        mouth["s"][:, 2] = .48 + .52*mouth["s"][:, 2]
        mouth["p"][:, 2] -= .11*(1-mouth["s"][:, 2])
        # Keep the squeezed eyelids in front of the painted eyes.
        lids = tracks["BN_EYES_CLOSED"]["p"]
        lids[lids[:, 0] < 0, 0] = -.28
    if name.startswith("MrsPuff_Bare_"):
        # Bare parents these directly to the hip. The S model adds a torso
        # between them: use its sockets and keep the original rotations.
        for joint in ("BN_HEAD", "BN_SHOULDER_L", "BN_SHOULDER_R", "BN_ELBOW_L", "BN_ELBOW_R"):
            tracks[joint].pop("p", None)
        # Only the eating clip needs the open mouth in front of the lips.
        tracks["BN_MOUTH_EAT"] = {"p": skeleton.rest["BN_MOUTH_EAT"][0] + [.4, 0, 0]}
    if name == "Squilliam_Bare_Idle":
        # This take misspells the pupils' joint. Unless they retract with
        # the lids, both eyes stay open through every blink.
        tracks["BN_EYES_PUPILS"] = tracks.pop("BN_EYEBN_PUPILBN")
    if name.startswith("Squilliam_S_"):
        # Closed, these takes leave the far lower lid behind the white of
        # its eye. Give both lids the clearance of his ordinary blink.
        lids = tracks["BN_EYES_LOWLIDS"]["p"]
        lids[lids[:, 0] < 0, 0] = -.054
    if name.startswith("Squilliam_S_Groom_"):
        tracks.update(curves.sample(clip(name+"@"+name.rpartition("_")[2]), t))
    if name == "Squidward_S_WalkClarinet":
        tracks.update(curves.sample(clip("Squidward_S_Clarinet@Walk"), t))
    if name == "Squidward_S_WalkFancy":
        # This take leaves the root at depth 20. Use Bare_Walk's .2 so he
        # stays inside the cast plane, preserving the limbs' relative depth.
        tracks["BN_ROOT"]["p"][:, 2] = .2
    if name == "Plankton_S_WalkDrum":
        # Keep the body's shared arm chains; the prop supplies their tips and drum.
        drum = curves.sample(clip("Plankton_S_DrumWalk"), t)
        tracks.update({j: drum[j] for j in ("BN_DRUM", "BN_STICK_L", "BN_STICK_R")})
    if name.startswith("Sandy_S_") and name.endswith("Karate"):
        part = "Walk" if "Walk" in name else "Idle"
        tracks.update(curves.sample(clip("Sandy_S_Karate@"+part), t))
    if name == "Reg_Swiss_Idle_ShakeFist":
        tracks = reg_fist(skeleton, tracks)
    world = skeleton.matrices(tracks, frames)
    if name.startswith("Reg_Bare_"):
        world = reg_bare(skeleton, tracks, frames)
    if name == "PearlKrabs_Bare_Idle":
        pearl_stance(world)
    for active, source, prop, aliases in effects:
        # Each effect has its own animated BN_ROOT and BN_BODY. Evaluate
        # independently; zero every inactive influence to collapse its mesh.
        if name == active:
            poses = prop.matrices(curves.sample(clip(source), t), frames)
            if name == "SpongeBob_S_IdleBubble":
                # The last bubbles drift past the left edge of the stage.
                # Shorten just the drifting tail; keep the wand at the hand.
                for bubble in ("BN_BUBBLE1", "BN_BUBBLE2", "BN_BUBBLE3"):
                    x = poses[bubble][:, 0, 3]
                    x[:] -= .22*np.minimum(x, 0)
            world.update({alias: poses[j] for j, alias in aliases.items()})
        else:
            world.update(dict.fromkeys(aliases.values(), np.zeros((frames, 4, 4))))
    transforms = np.stack([world[j][:, :3] for j in joints], axis=1)
    if name.startswith("GeneScallops_"):
        # Match the width of the waistcoat in Portrait_GeneScallops. Widen
        # across the torso's local Y so the shape follows the somersault.
        body = world["BN_BODY"][:, :2]
        across = body[:, :, 1]
        across = across / np.linalg.norm(across, axis=1, keepdims=True)
        widen = np.eye(2) + .25*across[:, :, None]*across[:, None, :]
        transforms[:, :, :2, 3] -= body[:, None, :, 3]
        transforms[:, :, :2] = widen[:, None] @ transforms[:, :, :2]
        transforms[:, :, :2, 3] += body[:, None, :, 3] + [.18, 0]
        # The four takes use different floor marks. Leave both jumps intact.
        foot = skeleton.skins[0].pose(transforms)[:, :, 1].min(axis=1)
        if name.endswith("_Cheer"):
            foot = np.minimum(foot, -.1)
        transforms[:, :, 1, 3] -= (foot+.1)[:, None]
    if name.startswith("PearlKrabs_"):
        # Restore the broad portrait proportions. Leave the shoes' clear
        # margin below ground, lifting the split without losing either hop.
        transforms[:, :, 0] *= 1.2
        foot = skeleton.skins[0].pose(transforms)[:, :, 1].min(axis=1)
        transforms[:, :, 1, 3] -= np.minimum(0, foot+.18)[:, None]
    if name.startswith("ManRay_"):
        # Broaden the shoulders and belt together. Register the boots at
        # Bare_Idle's floor, preserving the hop when he catches the helmet.
        transforms[:, :, 0] *= 1.2
        foot = skeleton.skins[0].pose(transforms)[:, :, 1].min(axis=1)
        if name.endswith("_Cheer"):
            foot = np.minimum(foot, -.13)
        transforms[:, :, 1, 3] -= (foot+.13)[:, None]
    if name.startswith("KingNeptune_"):
        # Center the model on the cast plane.
        transforms[:, :, 2, 3] -= 3.25
    if name in ("Reg_S_Cheer", "Reg_Swiss_Idle_ShakeFist"):
        foot = skeleton.skins[0].pose(transforms)[:, :, 1].min(axis=1)
        if name.endswith("_Cheer"):
            # Two thirds of his leap keep the headband inside a cast cell.
            foot = np.maximum(foot, 0)/3
        transforms[:, :, 1, 3] -= foot[:, None]
    if name in ("KingNeptune_S_Cheer", "ManRay_S_Cheer"):
        # Leave room for the airborne crown and helmet in a single cast
        # cell. The town restores the full size around the feet.
        transforms[:, :, :2] *= 2/3
    if name.startswith("Gary_S_"):
        # Walk's floor is nearly a model unit above Idle's. Keep the lowest
        # edge of the undulating foot at the same ground mark in both clips.
        foot = skeleton.skins[0].pose(transforms)[:, :, 1].min(axis=1)
        transforms[:, :, 1, 3] -= foot[:, None]
    if name.startswith("LarrytheLobster_"):
        # The claws share the forearm pivots. Shorten both around the elbow
        # so they clear the ground on the walk and the cell rim on a flex.
        for side in ("L", "R"):
            transforms[:, joints.index("BN_ELBOW_"+side), :2, :3] *= .78
        transforms[:, :, 0, 3] -= .5
    if name.endswith("@anim"):
        # Turn the rides round: only then can the coaster's sign be read and
        # does the wheel match its icon. Measure them in town cells of 20 units.
        transforms[:, :, 0] *= -1
        transforms /= 20
    if name.startswith("Rollercoaster"):
        # The car waits out of sight at the end, then jumps to the start. The
        # game would blend that jump into view. Go back while it waits, first
        # behind everything and then straight forward.
        car = transforms[:, joints.index("BN_CAR")]
        behind = car[-1, 2, 3]
        car[560:] = car[0]
        car[560:-1, 2, 3] = behind
    if not np.isfinite(transforms).all() or np.max(np.abs(transforms)) > 32:
        raise ValueError(f"{name}: incompatible skeleton or model units")
    return transforms.astype("<f4")


def export(slug):
    model, base, action, alternate = CAST[slug]
    skeleton = Skeleton(model)
    skins = skeleton.skins
    if slug == "officer":
        # Two different drawings ride the same animated neck. Remove the
        # stock head, hat and eyelid cards, keeping their joint transforms.
        skin, = skins
        head = [skin.bones.index(j) for j in ("BN_HEAD", "BN_EYEOPEN")]
        mask = np.isin(skin.ids[skin.faces, 0], head)
        assert np.all(mask.all(1) == mask.any(1))
        skin.faces = skin.faces[~mask.any(1)]
    if slug == "reg":
        reg_ankle(skeleton)
    body = sum(len(s.faces) for s in skins)
    clips = [base+"_Idle", base+"_Walk", action, alternate]
    effects = []
    def effect(prefix, root, active, source):
        prop = Skeleton(root)
        aliases = {j: prefix+"_"+j for skin in prop.skins for j in skin.bones}
        for skin in prop.skins:
            skin.bones = [aliases[j] for j in skin.bones]
        skins.extend(prop.skins)
        effects.append((active, source, prop, aliases))

    if slug in SHEETS:
        clips = [base]
        skin, = skins
        skin.uv = (skin.uv*2048 - SHEETS[slug])/512
        for corner, pulls in TRIMS[slug].items():
            for part in (skin.uv, skin.local):
                part[corner] += sum(share*(part[k] - part[corner]) for k, share in pulls.items())
    elif slug == "krabs":
        effect("Cash", "MrKrabs_S_CountMoney", action, "MrKrabs_S_CountMoney@Walk")
    elif slug in ("squidward", "squilliam", "plankton"):
        prop = Skeleton({"squidward": "Squidward_Clarinet_Walk", "squilliam": "Squilliam_Groom_Walk",
                         "plankton": "Plankton_S_Drum"}[slug])
        for joint in prop.parents:
            if joint.startswith("BN_") and joint not in skeleton.parents:
                skeleton.parents[joint] = prop.parents[joint]
                skeleton.rest[joint] = prop.rest[joint]
        skins.extend(prop.skins)
        if slug == "squilliam":
            clips.extend(model+"_"+take for take in ("Eating", "Cheer", "Gimmie"))
    elif slug == "kevin":
        clips.append(model+"_Gimmie")
    elif slug == "sandy":
        skins.extend(Skeleton("Sandy_S_Walk_Karate").skins)
    elif slug == "spongebob":
        clips.append(base+"_Eating")
        skins.extend(pads())
        effect("Wand", "SpongeBob_S_Bubbles", alternate, "SpongeBob_S_Bubbles@Idle")
    elif slug == "reg":
        clips.extend(("Reg_S_Gimmie", "Reg_S_Deny", "Reg_Swiss_Idle_ShakeFist"))
    elif slug == "toasterbot":
        clips.extend([base+"_IdleFall", base+"_Eating", base+"_Cheer"])
        for kind in ("Dance", "Short", "Fall"):
            source = base+"_"+kind
            effect(kind, source, base+"_Idle"+kind, source)
    joints = list(dict.fromkeys(b for s in skins for b in s.bones))
    write(slug, joints, skins, body, [(i, motion(skeleton, joints, name, effects))
                                      for i, name in enumerate(clips) if name])


def write(slug, joints, skins, body, clips):
    out = ROOT / "desktop/rigs" / (slug+".rig")
    out.parent.mkdir(parents=True, exist_ok=True)
    n = sum(len(s.uv) for s in skins)
    faces = sum(len(s.faces) for s in skins)
    with out.open("wb") as file:
        file.write(struct.pack("<4s6H", b"RIG1", len(joints), n, body, faces, len(clips), 0))
        for name in joints:
            assert len(name) < 24
            file.write(name.encode("ascii").ljust(24, b"\0"))
        start = 0
        indices = []
        for s in skins:
            remap = np.array([joints.index(j) for j in s.bones])
            for uv, ids, local in zip(s.uv, remap[s.ids], s.local, strict=True):
                file.write(struct.pack("<2f4B16f", *uv, *ids, *local.ravel()))
            indices.append(start+s.faces)
            start += len(s.uv)
        file.write(np.concatenate(indices).astype("<u2").tobytes())
        for i, matrices in clips:
            file.write(struct.pack("<2H", i, len(matrices)))
            file.write(matrices.tobytes())
    print(f"{slug}: {len(joints)} joints, {faces} triangles, {out.stat().st_size} bytes")


def helmet(skeleton):
    """The Martian's helmet is wider than the head it's painted on, so his skin cuts off the
    back and the top. The portrait has the same drawing whole, mirrored and at .84 of the
    size. A card right behind the head shows the rest of it. It stays away from the face,
    where both would draw the same outline."""
    head = skeleton.skins[0]
    cut = [77, 80, 78]  # The triangle of the head that the edge runs through
    place = np.linalg.solve(np.c_[256*head.uv[cut], np.ones(3)], head.local[cut, 0])
    x, y = np.array([[-1, -6.8], [76, -6.8], [76, 74.5], [32, 74.5], [32, 4], [-1, 4]]).T  # Pixels of the skin
    corners = np.c_[x, y, np.ones(6)] @ place
    corners[:, 0] += .02
    return Part("BN_HEAD", corners, np.c_[(102.23-.8405*x)/144, (5.77+.838*y)/201],
                np.array([[0, 1, 4], [0, 4, 5], [1, 2, 3], [1, 3, 4]]))


def export_outfits(slug):
    model, base, _, _ = CAST[slug]
    meal, models = OUTFITS[slug]
    skeleton = Skeleton(model)
    # The same joints in the same order as at the start of the resident's own file.
    joints = list(dict.fromkeys(b for s in skeleton.skins for b in s.bones))
    worn = [part for name in models for part in parts(name, joints)]
    if slug == "patrick":
        worn.append(helmet(skeleton))
    if not worn:
        # RIG1 wants a mesh. One without an area draws nothing.
        blank = deepcopy(skeleton.skins[0])
        blank.faces = blank.faces[:1]*0
        worn = [blank]
    pose = motion(skeleton, joints, meal or base+"_Idle")
    clips = [(0, pose if meal else pose[:1])]
    if slug in JOB_WALKS:
        clips.append((1, motion(skeleton, joints, JOB_WALKS[slug])))
    write(slug+"-outfits", joints, worn, sum(len(p.faces) for p in worn), clips)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("actors", nargs="*", help="cast slugs, or all if omitted")
    for actor in parser.parse_args().actors or CAST:
        export(actor)
        if actor in OUTFITS:
            export_outfits(actor)
