"""Read only serialized mesh, transform and skin data from the supplied model files."""
import csv
import json
from functools import lru_cache
from pathlib import Path

import numpy as np
import UnityPy


ROOT = Path(__file__).resolve().parents[2] / "assets"
SOURCE = ROOT / "moves-in"
DATA = SOURCE / "source/obb/assets/bin/Data"


def catalog(name):
    with (SOURCE / "catalog" / name).open(encoding="utf-8") as file:
        return list(csv.DictReader(file, delimiter="\t"))


OBJECTS = catalog("unity-objects.tsv")
RIGS = {r["root"]: r["file"] for r in OBJECTS if r["type"] == "SkinnedMeshRenderer"}
TEXTURES = {r["file"]: r["export"] for r in OBJECTS if r["type"] == "Texture2D"}
CLIPS = {Path(r["export"]).stem: r["export"] for r in OBJECTS if r["type"] == "AnimationClip"}


def clip(name):
    return json.loads((SOURCE / CLIPS[name]).read_bytes())


@lru_cache(None)
def source_file(name):
    return next(iter(UnityPy.load(str(DATA / name)).files.values()))


def resolve(src, ref):
    index = ref["m_FileID"]
    if index:
        src = source_file(src.externals[index-1].path.split("/")[-1])
    return src, src.objects[ref["m_PathID"]].read_typetree()


def texture(src, material):
    src, mat = resolve(src, material)
    for key, prop in mat["m_SavedProperties"]["m_TexEnvs"]:
        if key["name"] == "_MainTex":
            # Some accessory meshes ship with Default-Diffuse and a null
            # texture reference. Their atlas is bound by the desktop cast.
            if not prop["m_Texture"]["m_PathID"]:
                return None
            path = src.externals[prop["m_Texture"]["m_FileID"]-1].path.split("/")[-1]
            return TEXTURES[path].replace("_lr2.png", ".png").replace("_lr.png", ".png")
    raise ValueError(mat["m_Name"])


def trs(p, q, s):
    """Unity local transform. Accept either one sample or an array of samples."""
    x, y, z, w = (np.asarray(q) / np.linalg.norm(q, axis=-1, keepdims=True)).T
    result = np.zeros((*x.shape, 4, 4))
    result[..., :3, :3] = np.moveaxis(np.array([
        [1-2*(y*y+z*z), 2*(x*y-z*w), 2*(x*z+y*w)],
        [2*(x*y+z*w), 1-2*(x*x+z*z), 2*(y*z-x*w)],
        [2*(x*z-y*w), 2*(y*z+x*w), 1-2*(x*x+y*y)]]), -1, 0) * np.asarray(s)[..., None, :]
    result[..., :3, 3] = p
    result[..., 3, 3] = 1
    return result


def unpack(packed):
    """Unity's packed numbers: a fixed count of bits each, the lowest first."""
    size, count = packed["m_BitSize"], packed["m_NumItems"]
    bits = np.unpackbits(np.array(packed["m_Data"], np.uint8), bitorder="little")
    values = bits[:count*size].reshape(count, size) @ (1 << np.arange(size))
    if "m_Range" in packed:
        values = values*(packed["m_Range"]/((1 << size)-1)) + packed["m_Start"]
    return values


class Skin:
    def __init__(self, src, renderer, names):
        _, mesh = resolve(src, renderer["m_Mesh"])
        self.name = mesh["m_Name"]
        self.texture = texture(src, renderer["m_Materials"][0])
        self.bones = [names[ref["m_PathID"]] for ref in renderer["m_Bones"]]
        bind = np.array([[[m[f"e{i}{j}"] for j in range(4)] for i in range(4)]
                         for m in mesh["m_BindPose"]])
        assert len(bind) == len(self.bones)
        if mesh["m_MeshCompression"]:
            # The Halloween ghosts. Each of their points hangs on a single bone.
            packed = mesh["m_CompressedMesh"]
            positions = unpack(packed["m_Vertices"]).reshape(-1, 3)
            self.uv = unpack(packed["m_UV"]).reshape(-1, 2)
            self.faces = unpack(packed["m_Triangles"]).reshape(-1, 3)
            bones = unpack(packed["m_BoneIndices"])
            n = len(positions)
            assert len(self.uv) == len(bones) == n and (unpack(packed["m_Weights"]) == 31).all()
            self.uv[:, 1] = 1-self.uv[:, 1]
            self.ids = np.stack([bones, *[np.zeros_like(bones)]*3], axis=1)
            self.local = np.zeros((n, 4, 4))
            self.local[:, 0] = np.einsum("nij,nj->ni", bind[bones], np.c_[positions, np.ones(n)])
            return
        data = mesh["m_VertexData"]
        n = data["m_VertexCount"]
        buf = bytes(data["m_DataSize"])

        def channel(i, width):
            desc = data["m_Channels"][i]
            stream = data["m_Streams"][desc["stream"]]
            assert desc["format"] == 0 and desc["dimension"] == width
            return np.ndarray((n, width), "<f4", buffer=buf, offset=stream["offset"]+desc["offset"],
                              strides=(stream["stride"], 4)).copy()

        self.uv = channel(3, 2)
        self.uv[:, 1] = 1-self.uv[:, 1]
        self.faces = np.frombuffer(bytes(mesh["m_IndexBuffer"]), "<u2").reshape(-1, 3)
        self.ids = np.array([[v[f"boneIndex[{j}]"] for j in range(4)] for v in mesh["m_Skin"]])
        weights = np.array([[v[f"weight[{j}]"] for j in range(4)] for v in mesh["m_Skin"]])
        positions = np.c_[channel(0, 3), np.ones(n)]
        # Fold inverse bind poses and normalized weights into joint-local points.
        self.local = np.einsum("nkij,nj,nk->nki", bind[self.ids], positions, weights)

    def pose(self, matrices):
        return np.einsum("fnkij,nkj->fni", matrices[:, self.ids, :3, :], self.local)


class Skeleton:
    def __init__(self, name):
        src = source_file(RIGS[name])
        nodes = {o.path_id: o.read_typetree() for o in src.objects.values() if o.type.name == "Transform"}
        names = {i: resolve(src, t["m_GameObject"])[1]["m_Name"] for i, t in nodes.items()}
        self.rest = {}
        self.parents = {}
        for i, t in nodes.items():
            bone = names[i]
            self.rest[bone] = [np.array(list(t["m_Local"+k].values()))
                               for k in ("Position", "Rotation", "Scale")]
            self.parents[bone] = names.get(t["m_Father"]["m_PathID"])
        self.skins = [Skin(src, o.read_typetree(), names)
                      for o in src.objects.values() if o.type.name == "SkinnedMeshRenderer"]

    def matrices(self, tracks, count):
        world = {None: np.broadcast_to(np.eye(4), (count, 4, 4))}

        def visit(name):
            if name not in world:
                track = tracks.get(name, {})
                values = [np.broadcast_to(track.get(k, v), (count, len(v)))
                          for k, v in zip("pqs", self.rest[name])]
                world[name] = visit(self.parents[name]) @ trs(*values)
            return world[name]

        for name in self.rest:
            visit(name)
        return world
