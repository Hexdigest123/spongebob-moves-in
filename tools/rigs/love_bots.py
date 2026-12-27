"""Export the rigid parts of Costumes.csv 18–20 against the existing toasterbot.rig."""
import struct
import sys
from pathlib import Path

import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import model


def parts(color):
    root = "RobotMinion_S_" + color
    regular = model.Skeleton(root).skins[0]
    val = model.Skeleton(root + "_Vday")
    body, = val.skins
    assert body.bones == regular.bones and body.texture == regular.texture
    for field in ("ids", "uv", "faces", "local"):
        assert np.array_equal(getattr(body, field), getattr(regular, field))

    src = model.source_file(model.RIGS[root + "_Vday"])
    meshes, enabled = {}, set()
    for obj in src.objects.values():
        if obj.type.name not in ("MeshRenderer", "MeshFilter"):
            continue
        data = obj.read_typetree()
        name = model.resolve(src, data["m_GameObject"])[1]["m_Name"]
        if obj.type.name == "MeshRenderer":
            assert data["m_Enabled"]
            material, = data["m_Materials"]
            assert model.texture(src, material) == "characters/plankton/obb/props/Plankton_props.png"
            enabled.add(name)
            continue
        mesh = model.resolve(src, data["m_Mesh"])[1]
        buf = mesh["m_VertexData"]
        assert buf["m_Streams"][0]["stride"] == 20 and buf["m_Channels"][3]["offset"] == 12
        raw = np.frombuffer(bytes(buf["m_DataSize"]), "<f4", count=buf["m_VertexCount"]*5).reshape(-1, 5)
        # These are rigid children. Fold the object's rest transform into
        # its vertices once so the animated parent can pose them directly.
        local = np.c_[raw[:, :3], np.ones(len(raw))] @ model.trs(*val.rest[name]).T
        uv = raw[:, 3:].copy()
        uv[:, 1] = 1 - uv[:, 1]
        faces = np.frombuffer(bytes(mesh["m_IndexBuffer"]), "<u2").reshape(-1, 3)
        assert faces.max() < len(raw) and (uv >= 0).all() and (uv <= 1).all()
        meshes[name] = val.parents[name], local.astype("<f4"), uv, faces
    assert set(meshes) == enabled == {"L_Heart", "R_Heart", "Apron_Toast"}
    return meshes


def numbers(values):
    return ",".join(f"{n:.8e}f" for n in values)


def export():
    with (model.ROOT / "desktop/rigs/toasterbot.rig").open("rb") as f:
        magic, count, _, body, _, clips, _ = struct.unpack("<4s6H", f.read(16))
        assert magic == b"RIG1" and body == 43 and clips == 7
        names = [f.read(24).rstrip(b"\0").decode() for _ in range(count)]
    red, green, blue = map(parts, "RGB")
    lines = ["// tools/rigs/love_bots.py · RobotMinion_S_{R,G,B}_Vday · Plankton_props.png",
             "static const RigVertex love_points[] = {"]
    faces, sockets = [], []
    start = 0
    for name in ("L_Heart", "R_Heart", "Apron_Toast"):
        for item, g, b in zip(red[name], green[name], blue[name], strict=True):
            assert np.array_equal(item, g) and np.array_equal(item, b)
        bone, local, uv, indices = red[name]
        joint = names.index(bone)
        sockets.append(f'rig_joint(r,"{bone}") == {joint}')
        lines.append(f"    // {name}")
        for p, tex in zip(local, uv, strict=True):
            lines.append("    {{%s},{%d},{{%s,1}}}," % (numbers(tex), joint, numbers(p[:3])))
        faces.append("    " + ",".join(map(str, (indices + start).ravel())) + ",")
        start += len(local)
    lines += ["};", "static const uint16_t love_indices[] = {", *faces, "};", "",
              "static bool love_sockets(const RigData *r)", "{",
              "    return " + " &&\n           ".join(sockets) + ";", "}"]
    out = model.ROOT.parent / "src/render/love_bot.inc"
    out.write_text("\n".join(lines) + "\n", encoding="utf-8")


if __name__ == "__main__":
    export()
