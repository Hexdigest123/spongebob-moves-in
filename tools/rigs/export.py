"""Compile the town's reusable, weighted actor rigs. Uses only data from the upload.

Run with Python 3.11+, UnityPy 1.25.4 and NumPy. Runtime builds need none of these.
The RIG1 reader lives in src/render/rig_data.c.
"""
import argparse
import struct
from copy import deepcopy

import numpy as np

import curves
from model import ROOT, Skeleton, clip


# Slug -> model, ordinary animation prefix, optional action and alternate clip.
CAST = {
    "krabs": ("MrKrabs_S", "MrKrabs_S", "MrKrabs_S_CountMoney", None),
    "spongebob": ("SpongeBob_S", "SpongeBob_S", "SpongeBob_S_WalkKite", "SpongeBob_S_IdleBubble"),
    "dave": ("Green_Male_Average_Bare", "Male_Average_Bare", None, None),
    "patrick": ("Patrick_S", "Patrick_Bare", "Patrick_S_MartianWalk", "Patrick_S_Cheer"),
    "squidward": ("Squidward_S", "Squidward_Bare", "Squidward_S_WalkClarinet", None),
    "sandy": ("Sandy_S", "Sandy_Bare", "Sandy_S_WalkKarate", "Sandy_S_IdleKarate"),
    "judy": ("Pink_Female_Average_Bare", "Female_Average_Bare", None, None),
    "harry": ("Blue_Male_Average_Bare", "Male_Average_Bare", None, None),
    "plankton": ("Plankton_S", "Plankton_Bare", "Plankton_S_WalkDrum", None),
    "larry": ("LarrytheLobster_S", "LarrytheLobster_Bare", "LarrytheLobster_S_Cheer", "LarrytheLobster_S_Eating"),
    "puff": ("MrsPuff_S", "MrsPuff_Bare", "MrsPuff_S_Cheer", "MrsPuff_S_Eating"),
    "toasterbot": ("RobotMinion_S_R", "RobotMinion_S", "RobotMinion_S_IdleDance", "RobotMinion_S_IdleShort"),
    "officer": ("PoliceFish_S", "PoliceFish_Bare", "PoliceFish_S_Cheer", "PoliceFish_S_Eating"),
    "gary": ("Gary_S", "Gary_S", None, None),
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


def motion(skeleton, joints, name, effects=()):
    anim = clip(name)
    frames = round(curves.duration(anim)*30)
    # The scuttle's 6-frame steps and 10-frame upper body repeat at 30.
    if name == "MrKrabs_S_Walk":
        frames = 30
    t = np.arange(frames) / 30
    tracks = curves.sample(anim, t)
    if name == "MrKrabs_S_CountMoney":
        # This clip omits the root scale curve present on Idle and Walk.
        # Its prop rig already uses model units, not the 100x bind scale.
        tracks["BN_ROOT"] = {"s": np.ones(3)}
    if name.startswith("MrsPuff_Bare_"):
        # Bare parents these directly to the hip. The S model adds a torso
        # between them: use its sockets and keep the original rotations.
        for joint in ("BN_HEAD", "BN_SHOULDER_L", "BN_SHOULDER_R", "BN_ELBOW_L", "BN_ELBOW_R"):
            tracks[joint].pop("p", None)
        # Only the eating clip needs the open mouth in front of the lips.
        tracks["BN_MOUTH_EAT"] = {"p": skeleton.rest["BN_MOUTH_EAT"][0] + [.4, 0, 0]}
    if name == "Squidward_S_WalkClarinet":
        tracks.update(curves.sample(clip("Squidward_S_Clarinet@Walk"), t))
    if name == "Plankton_S_WalkDrum":
        # Keep the body's shared arm chains; the prop supplies their tips and drum.
        drum = curves.sample(clip("Plankton_S_DrumWalk"), t)
        tracks.update({j: drum[j] for j in ("BN_DRUM", "BN_STICK_L", "BN_STICK_R")})
    if name.startswith("Sandy_S_") and name.endswith("Karate"):
        part = "Walk" if "Walk" in name else "Idle"
        tracks.update(curves.sample(clip("Sandy_S_Karate@"+part), t))
    world = skeleton.matrices(tracks, frames)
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

    if slug == "krabs":
        effect("Cash", "MrKrabs_S_CountMoney", action, "MrKrabs_S_CountMoney@Walk")
    elif slug in ("squidward", "plankton"):
        prop = Skeleton("Plankton_S_Drum" if slug == "plankton" else "Squidward_Clarinet_Walk")
        for joint in prop.parents:
            if joint.startswith("BN_") and joint not in skeleton.parents:
                skeleton.parents[joint] = prop.parents[joint]
                skeleton.rest[joint] = prop.rest[joint]
        skins.extend(prop.skins)
    elif slug == "sandy":
        skins.extend(Skeleton("Sandy_S_Walk_Karate").skins)
    elif slug == "spongebob":
        skins.extend(pads())
        effect("Wand", "SpongeBob_S_Bubbles", alternate, "SpongeBob_S_Bubbles@Idle")
    elif slug == "toasterbot":
        clips.extend([base+"_IdleFall", base+"_Eating", base+"_Cheer"])
        for kind in ("Dance", "Short", "Fall"):
            source = base+"_"+kind
            effect(kind, source, base+"_Idle"+kind, source)
    joints = list(dict.fromkeys(b for s in skins for b in s.bones))
    out = ROOT / "desktop/rigs" / (slug+".rig")
    out.parent.mkdir(parents=True, exist_ok=True)
    n = sum(len(s.uv) for s in skins)
    faces = sum(len(s.faces) for s in skins)
    with out.open("wb") as file:
        file.write(struct.pack("<4s6H", b"RIG1", len(joints), n, body, faces, sum(map(bool, clips)), 0))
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
        for i, name in enumerate(clips):
            if name:
                matrices = motion(skeleton, joints, name, effects)
                file.write(struct.pack("<2H", i, len(matrices)))
                file.write(matrices.tobytes())
    print(f"{slug}: {len(joints)} joints, {faces} triangles, {out.stat().st_size} bytes")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("actors", nargs="*", help="cast slugs, or all if omitted")
    for actor in parser.parse_args().actors or CAST:
        export(actor)
