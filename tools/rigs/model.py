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


def resolve(src, ref, *, typed=False):
    index = ref["m_FileID"]
    if index:
        src = source_file(src.externals[index-1].path.split("/")[-1])
    obj = src.objects[ref["m_PathID"]]
    return src, obj.read() if typed else obj.read_typetree()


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
        [2*(x*z-y*w), 2*(y*z+x*w), 1-2*(x*x+y*y)]]), (0, 1), (-2, -1)) * np.asarray(s)[..., None, :]
    result[..., :3, 3] = p
    result[..., 3, 3] = 1
    return result


def geometry(mesh):
    """Homogeneous positions, texture coordinates from the top down, and triangles."""
    data = mesh["m_VertexData"]
    n = data["m_VertexCount"]
    buf = bytes(data["m_DataSize"])

    def channel(i, width):
        desc = data["m_Channels"][i]
        stream = data["m_Streams"][desc["stream"]]
        assert desc["format"] == 0 and desc["dimension"] == width
        return np.ndarray((n, width), "<f4", buffer=buf, offset=stream["offset"]+desc["offset"],
                          strides=(stream["stride"], 4)).copy()

    uv = channel(3, 2)
    uv[:, 1] = 1-uv[:, 1]
    faces = np.frombuffer(bytes(mesh["m_IndexBuffer"]), "<u2").reshape(-1, 3)
    return np.c_[channel(0, 3), np.ones(n)], uv, faces


def hierarchy(src):
    nodes = {o.path_id: o.read_typetree() for o in src.objects.values() if o.type.name == "Transform"}
    return nodes, {i: resolve(src, t["m_GameObject"])[1]["m_Name"] for i, t in nodes.items()}


def local(node):
    return [np.array(list(node["m_Local"+k].values())) for k in ("Position", "Rotation", "Scale")]


def clip_rest(name):
    """Unkeyed defaults on the clip's own hierarchy can differ from the prefab."""
    file = next(r["file"] for r in OBJECTS if r["type"] == "AnimationClip" and r["root"] == name)
    nodes, names = hierarchy(source_file(file))
    return {names[i]: dict(zip("pqs", local(node))) for i, node in nodes.items()}


def compressed_skin(mesh):
    """Unity 4 stores the worker meshes, including skin weights, in packed streams."""
    from UnityPy.helpers.MeshHelper import MeshHandler

    data = MeshHandler(mesh)
    data.decompress_compressed_mesh()
    n = data.m_VertexCount
    uv = np.array(data.m_UV0)
    uv[:, 1] = 1-uv[:, 1]
    faces = np.array(data.m_IndexBuffer).reshape(-1, 3)
    ids = np.array(data.m_BoneIndices, dtype=int)
    weights = np.array(data.m_BoneWeights)
    # Unity implies the fourth weight. UnityPy 1.25.4 subtracts the raw
    # five-bit sum from 1 here, even though its first three entries are normalized.
    weights[:, 3] = 1-weights[:, :3].sum(axis=1)
    assert weights.shape == ids.shape == (n, 4) and uv.shape == (n, 2)
    assert weights.min() >= 0 and faces.min() >= 0 and faces.max() < n
    return np.c_[data.m_Vertices, np.ones(n)], uv, faces, ids, weights


class Skin:
    def __init__(self, src, renderer, names):
        _, mesh = resolve(src, renderer["m_Mesh"])
        self.name = mesh["m_Name"]
        self.texture = texture(src, renderer["m_Materials"][0])
        self.bones = [names[ref["m_PathID"]] for ref in renderer["m_Bones"]]
        if mesh["m_MeshCompression"]:
            _, packed = resolve(src, renderer["m_Mesh"], typed=True)
            positions, self.uv, self.faces, self.ids, weights = compressed_skin(packed)
        else:
            positions, self.uv, self.faces = geometry(mesh)
            self.ids = np.array([[v[f"boneIndex[{j}]"] for j in range(4)] for v in mesh["m_Skin"]])
            weights = np.array([[v[f"weight[{j}]"] for j in range(4)] for v in mesh["m_Skin"]])
        bind = np.array([[[m[f"e{i}{j}"] for j in range(4)] for i in range(4)]
                         for m in mesh["m_BindPose"]])
        assert len(bind) == len(self.bones)
        # Fold inverse bind poses and normalized weights into joint-local points.
        self.local = np.einsum("nkij,nj,nk->nki", bind[self.ids], positions, weights)

    def pose(self, matrices):
        return np.einsum("fnkij,nkj->fni", matrices[:, self.ids, :3, :], self.local)


class Part:
    """A stiff mesh hung on a joint, such as a hat, in the form of a skin with a single bone."""
    def __init__(self, bone, positions, uv, faces):
        self.bones, self.uv, self.faces = [bone], uv, faces
        self.ids = np.zeros((len(uv), 4), int)
        self.local = np.zeros((len(uv), 4, 4))
        self.local[:, 0] = positions


def parts(root, joints):
    """What a model wears on top of its skin."""
    found = []
    for name in sorted({r["file"] for r in OBJECTS if r["root"] == root and r["type"] == "MeshFilter"}):
        src = source_file(name)
        nodes, names = hierarchy(src)
        owners = {t["m_GameObject"]["m_PathID"]: i for i, t in nodes.items()}
        for o in src.objects.values():
            if o.type.name != "MeshFilter":
                continue
            item = o.read_typetree()
            node, matrix = owners[item["m_GameObject"]["m_PathID"]], np.eye(4)
            while names[node] not in joints:
                matrix = trs(*local(nodes[node])) @ matrix
                node = nodes[node]["m_Father"]["m_PathID"]
            positions, uv, faces = geometry(resolve(src, item["m_Mesh"])[1])
            found.append(Part(names[node], positions @ matrix.T, uv, faces))
    return found


class Skeleton:
    def __init__(self, name):
        src = source_file(RIGS[name])
        nodes, names = hierarchy(src)
        self.rest = {}
        self.parents = {}
        for i, t in nodes.items():
            bone = names[i]
            self.rest[bone] = local(t)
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
