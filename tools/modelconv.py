"""modelconv.py — turn the models in modelos/ into compact files the PS4 game loads directly.

    python tools/modelconv.py              # modelos/ -> assets/models/

Input (FBX from Mixamo, or glTF .glb):
    modelos/personajes/*.fbx|.glb   characters with skeleton (skinned)
    modelos/animaciones/*.fbx|.glb  animations (Mixamo, any rig with mixamorig bone names)
    modelos/sillas/*.glb            static models
Output:
    assets/models/<name>.cmdl       mesh + materials + textures + skeleton
    assets/models/<name>.canim      animation sampled at 30 fps

FBX files are converted to glTF with assimp (apt install assimp-utils) first.
Needs: numpy, Pillow.
"""
import glob
import io
import json
import os
import shutil
import struct
import subprocess
import sys
import tempfile

import numpy as np
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "modelos")
DST = os.path.join(ROOT, "assets", "models")
FPS = 30.0
MAX_TEX = 1024
CHAR_HEIGHT = 1.75   # characters are scaled to this standing height (metres)

COMP = {5120: np.int8, 5121: np.uint8, 5122: np.int16, 5123: np.uint16, 5125: np.uint32, 5126: np.float32}
NCOMP = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT4": 16}


# ------------------------------------------------------------------ glTF reading
class Gltf:
    def __init__(self, path):
        data = open(path, "rb").read()
        if data[:4] != b"glTF":
            raise ValueError("not a .glb: " + path)
        off, self.bin = 12, b""
        while off < len(data):
            ln, typ = struct.unpack_from("<II", data, off)
            chunk = data[off + 8: off + 8 + ln]
            if typ == 0x4E4F534A:
                self.j = json.loads(chunk.decode("utf-8"))
            elif typ == 0x004E4942:
                self.bin = chunk
            off += 8 + ln
        self.nodes = self.j.get("nodes", [])
        self.parent = [-1] * len(self.nodes)
        for i, n in enumerate(self.nodes):
            for c in n.get("children", []):
                self.parent[c] = i

    def view(self, idx):
        bv = self.j["bufferViews"][idx]
        o = bv.get("byteOffset", 0)
        return self.bin[o: o + bv["byteLength"]], bv.get("byteStride", 0)

    def acc(self, idx):
        a = self.j["accessors"][idx]
        dt, nc, cnt = COMP[a["componentType"]], NCOMP[a["type"]], a["count"]
        if "bufferView" not in a:
            return np.zeros((cnt, nc), dt)
        raw, stride = self.view(a["bufferView"])
        o = a.get("byteOffset", 0)
        isz = np.dtype(dt).itemsize
        if stride and stride != isz * nc:
            out = np.zeros((cnt, nc), dt)
            for k in range(cnt):
                out[k] = np.frombuffer(raw, dt, nc, o + k * stride)
        else:
            out = np.frombuffer(raw, dt, cnt * nc, o).reshape(cnt, nc).copy()
        if a.get("normalized") and dt != np.float32:
            out = out.astype(np.float32) / np.iinfo(dt).max
        return out

    def local(self, i):
        n = self.nodes[i]
        if "matrix" in n:
            return np.array(n["matrix"], np.float64).reshape(4, 4).T
        return trs_matrix(n.get("translation", [0, 0, 0]), n.get("rotation", [0, 0, 0, 1]), n.get("scale", [1, 1, 1]))

    def trs(self, i):
        n = self.nodes[i]
        if "matrix" in n:
            return decompose(np.array(n["matrix"], np.float64).reshape(4, 4).T)
        return (np.array(n.get("translation", [0, 0, 0]), float), np.array(n.get("rotation", [0, 0, 0, 1]), float),
                np.array(n.get("scale", [1, 1, 1]), float))

    def world(self, i):
        m = self.local(i)
        p = self.parent[i]
        while p >= 0:
            m = self.local(p) @ m
            p = self.parent[p]
        return m


def quat_matrix(q):
    x, y, z, w = q
    return np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)],
                     [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)],
                     [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]])


def trs_matrix(t, r, s):
    m = np.eye(4)
    m[:3, :3] = quat_matrix(r) * np.array(s)[None, :]
    m[:3, 3] = t
    return m


def decompose(m):
    t = m[:3, 3].copy()
    s = np.linalg.norm(m[:3, :3], axis=0)
    r = m[:3, :3] / s[None, :]
    tr = np.trace(r)
    if tr > 0:
        w = np.sqrt(1 + tr) / 2
        q = [(r[2, 1] - r[1, 2]) / (4 * w), (r[0, 2] - r[2, 0]) / (4 * w), (r[1, 0] - r[0, 1]) / (4 * w), w]
    else:
        i = int(np.argmax(np.diag(r)))
        j, k = (i + 1) % 3, (i + 2) % 3
        v = np.sqrt(max(1e-12, 1 + r[i, i] - r[j, j] - r[k, k])) / 2
        q = [0, 0, 0, 0]
        q[i] = v
        q[j] = (r[j, i] + r[i, j]) / (4 * v)
        q[k] = (r[k, i] + r[i, k]) / (4 * v)
        q[3] = (r[k, j] - r[j, k]) / (4 * v)
    return t, np.array(q, float), s


def bone_key(name):
    """'mixamorig:LeftArm' / 'mixamorig1:LeftArm' / 'LeftArm' -> 'leftarm'"""
    return name.split(":")[-1].split("|")[-1].lower()


def to_glb(path, tmp):
    if path.lower().endswith(".glb"):
        return path
    out = os.path.join(tmp, os.path.splitext(os.path.basename(path))[0] + ".glb")
    exe = shutil.which("assimp")
    if not exe:
        raise SystemExit("assimp not found (apt install assimp-utils) — needed for " + path)
    r = subprocess.run([exe, "export", path, out, "-fglb2"], capture_output=True, text=True)
    if r.returncode or not os.path.isfile(out):
        raise SystemExit("assimp failed on %s: %s" % (path, r.stderr[-500:]))
    return out


# ------------------------------------------------------------------ textures
def load_texture(g, tex_idx, lim=MAX_TEX):
    tex = g.j["textures"][tex_idx]
    img = g.j["images"][tex["source"]]
    if "bufferView" in img:
        raw, _ = g.view(img["bufferView"])
        im = Image.open(io.BytesIO(raw))
    else:
        return None
    im = im.convert("RGBA")
    n = 64
    while n < max(im.size) and n < lim:
        n *= 2
    return im.resize((n, n), Image.LANCZOS)


# ------------------------------------------------------------------ model export
def convert_model(path, out, skinned):
    g = Gltf(path)
    j = g.j
    skin = j["skins"][0] if (skinned and j.get("skins")) else None

    # skeleton: joints in parent-before-child order
    joints, parent, inv_bind, root_pre = [], [], [], []
    if skin:
        jnodes = skin["joints"]
        ibm = g.acc(skin["inverseBindMatrices"]).reshape(-1, 4, 4).transpose(0, 2, 1).astype(np.float64) \
            if "inverseBindMatrices" in skin else np.tile(np.eye(4), (len(jnodes), 1, 1))
        depth = {}
        for n in jnodes:
            d, p = 0, g.parent[n]
            while p >= 0:
                d += 1
                p = g.parent[p]
            depth[n] = d
        order = sorted(range(len(jnodes)), key=lambda k: depth[jnodes[k]])
        remap = {jnodes[k]: i for i, k in enumerate(order)}
        old_to_new = {k: i for i, k in enumerate(order)}
        for k in order:
            n = jnodes[k]
            p = g.parent[n]
            while p >= 0 and p not in remap:
                p = g.parent[p]
            joints.append(n)
            parent.append(remap[p] if p >= 0 else -1)
            inv_bind.append(ibm[k])
            # transform of non-joint ancestors (e.g. Armature node with 0.01 scale)
            pre = np.eye(4)
            q = g.parent[n]
            while q >= 0 and q not in remap:
                pre = g.local(q) @ pre
                q = g.parent[q]
            root_pre.append(pre)
    joint_index = {n: i for i, n in enumerate(joints)}

    # materials
    mats, textures = [], []
    tex_cache = {}
    for m in j.get("materials", [{}]) or [{}]:
        pbr = m.get("pbrMetallicRoughness", {})
        sg = m.get("extensions", {}).get("KHR_materials_pbrSpecularGlossiness")
        if sg and "baseColorTexture" not in pbr:
            # older Sketchfab / Ready Player Me exports: diffuse instead of base colour
            pbr = {"baseColorFactor": sg.get("diffuseFactor", [1, 1, 1, 1]), "roughnessFactor": 1.0 - sg.get("glossinessFactor", 0.3),
                   "metallicFactor": 0.0}
            if "diffuseTexture" in sg:
                pbr["baseColorTexture"] = sg["diffuseTexture"]
        col = pbr.get("baseColorFactor", [1, 1, 1, 1])
        rough = pbr.get("roughnessFactor", 1.0)
        metal = pbr.get("metallicFactor", 0.0 if "baseColorTexture" in pbr else 0.0)
        ti = -1
        if "baseColorTexture" in pbr:
            src = pbr["baseColorTexture"]["index"]
            src = ("img", j["textures"][src].get("source", src)) if src < len(j.get("textures", [])) else src
            if src not in tex_cache:
                # objects of the scenery: 512 px is plenty and loads 4 times faster than 1024 (characters keep 1024)
                im = load_texture(g, pbr["baseColorTexture"]["index"], MAX_TEX if skinned else 512)
                tex_cache[src] = len(textures) if im is not None else -1
                if im is not None:
                    textures.append(im)
            ti = tex_cache[src]
        shine = float(np.clip((1.0 - rough) * 0.9 + metal * 0.4, 0.05, 1.0))
        shininess = float(4 + (1.0 - rough) ** 2 * 140)
        mats.append((col, shine, shininess, ti))
    if not mats:
        mats.append(([0.8, 0.8, 0.8, 1], 0.2, 20.0, -1))

    # meshes: every primitive of every mesh node
    prims = []
    for ni, node in enumerate(g.nodes):
        if "mesh" not in node:
            continue
        node_skinned = skin is not None and "skin" in node
        world = g.world(ni)
        nskin = j["skins"][node["skin"]] if node_skinned else None
        for p in j["meshes"][node["mesh"]]["primitives"]:
            if p.get("mode", 4) != 4:
                continue
            a = p["attributes"]
            pos = g.acc(a["POSITION"]).astype(np.float64)
            nrm = g.acc(a["NORMAL"]).astype(np.float64) if "NORMAL" in a else np.tile([0, 1, 0], (len(pos), 1))
            uv = g.acc(a["TEXCOORD_0"]).astype(np.float64) if "TEXCOORD_0" in a else np.zeros((len(pos), 2))
            idx = g.acc(p["indices"]).reshape(-1).astype(np.int64) if "indices" in p else np.arange(len(pos))
            jn = np.zeros((len(pos), 4), np.int64)
            wt = np.zeros((len(pos), 4), np.float64)
            if node_skinned and "JOINTS_0" in a:
                jj = g.acc(a["JOINTS_0"]).astype(np.int64)
                ww = g.acc(a["WEIGHTS_0"]).astype(np.float64)
                lut = np.array([joint_index.get(n, 0) for n in nskin["joints"]], np.int64)
                jn = lut[jj]
                s = ww.sum(1, keepdims=True)
                s[s == 0] = 1
                wt = ww / s
            elif skin is not None:
                # rigid part attached to a bone (or not): bake world transform, bind to the closest joint ancestor
                hom = np.c_[pos, np.ones(len(pos))] @ world.T
                pos = hom[:, :3]
                nrm = nrm @ np.linalg.inv(world[:3, :3])
                q = ni
                while q >= 0 and q not in joint_index:
                    q = g.parent[q]
                if q >= 0:
                    jb = joint_index[q]
                    # put the vertices into that joint's bind space so the skinning formula applies
                    bindw = np.linalg.inv(inv_bind[jb])
                    gw = g.world(joints[jb])
                    corr = bindw @ np.linalg.inv(gw)
                    pos = (np.c_[pos, np.ones(len(pos))] @ corr.T)[:, :3]
                    jn[:, 0] = jb
                wt[:, 0] = 1.0
            else:
                hom = np.c_[pos, np.ones(len(pos))] @ world.T
                pos = hom[:, :3]
                nrm = nrm @ np.linalg.inv(world[:3, :3])
            ln = np.linalg.norm(nrm, axis=1, keepdims=True)
            ln[ln == 0] = 1
            nrm = nrm / ln
            prims.append((p.get("material", 0) if j.get("materials") else 0, pos, nrm, uv, jn, wt, idx))

    if skin is None and prims:
        # static objects: one primitive per material, so a scene with many pieces stays a few draw calls
        groups = {}
        for pr in prims:
            groups.setdefault(pr[0], []).append(pr)
        merged = []
        for mi, lst in groups.items():
            off, P, N, U, J, Wt, I = 0, [], [], [], [], [], []
            for (_, pos, nrm, uv, jn, wt, idx) in lst:
                P.append(pos); N.append(nrm); U.append(uv); J.append(jn); Wt.append(wt); I.append(idx + off)
                off += len(pos)
            merged.append((mi, np.concatenate(P), np.concatenate(N), np.concatenate(U), np.concatenate(J), np.concatenate(Wt), np.concatenate(I)))
        prims = merged

    # rest pose (skinned) to find height and feet level
    allpos = []
    if skin:
        glob_m = rest_globals(g, joints, parent, root_pre)
        skinm = [glob_m[i] @ inv_bind[i] for i in range(len(joints))]
        for (_, pos, _, _, jn, wt, _) in prims:
            hom = np.c_[pos, np.ones(len(pos))]
            acc = np.zeros_like(pos)
            for k in range(4):
                m = np.stack([skinm[x] for x in jn[:, k]])
                acc += wt[:, k:k + 1] * np.einsum("nij,nj->ni", m, hom)[:, :3]
            allpos.append(acc)
    else:
        allpos = [p[1] for p in prims]
    allp = np.concatenate(allpos)
    lo, hi = allp.min(0), allp.max(0)
    height = float(hi[1] - lo[1]) or 1.0
    scale = CHAR_HEIGHT / height if skin else 1.0
    if not skin:
        # static models: keep metres, ground them at y=0, centre in x/z
        pass

    cb = canon_bones([g.nodes[n].get("name", "") for n in joints])
    key_bones = [cb.get(k, -1) for k in ("hips", "spine2", "head", "lupleg", "lleg", "rupleg", "rleg", "rfoot")]

    with open(out, "wb") as f:
        f.write(b"CMDL")
        f.write(struct.pack("<I", 2))
        f.write(struct.pack("<ffff", scale, float(lo[1]), float((lo[0] + hi[0]) / 2), float((lo[2] + hi[2]) / 2)))
        f.write(struct.pack("<8i", *key_bones))
        f.write(struct.pack("<I", len(mats)))
        for col, shine, shininess, ti in mats:
            f.write(struct.pack("<4fffi", *[float(c) for c in col], shine, shininess, ti))
        f.write(struct.pack("<I", len(textures)))
        for im in textures:
            f.write(struct.pack("<I", im.size[0]))
            f.write(im.tobytes())
        f.write(struct.pack("<I", len(joints)))
        for i, n in enumerate(joints):
            name = bone_key(g.nodes[n].get("name", "j%d" % i)).encode()[:47]
            t, r, s = g.trs(n)
            f.write(name.ljust(48, b"\0"))
            f.write(struct.pack("<i", parent[i]))
            f.write(struct.pack("<16f", *inv_bind[i].T.reshape(-1)))
            f.write(struct.pack("<16f", *root_pre[i].T.reshape(-1)))
            f.write(struct.pack("<3f4f3f", *t, *r, *s))
        # split primitives that exceed 16-bit indices
        out_prims = []
        for (mi, pos, nrm, uv, jn, wt, idx) in prims:
            tris = idx.reshape(-1, 3)
            start = 0
            while start < len(tris):
                used, chunk = {}, []
                while start < len(tris) and len(used) < 65000:
                    for v in tris[start]:
                        if v not in used:
                            used[v] = len(used)
                    chunk.append(tris[start])
                    start += 1
                vs = np.array(sorted(used, key=used.get))
                ch = np.vectorize(used.get)(np.array(chunk)).reshape(-1)
                out_prims.append((mi, pos[vs], nrm[vs], uv[vs], jn[vs], wt[vs], ch))
        f.write(struct.pack("<I", len(out_prims)))
        for (mi, pos, nrm, uv, jn, wt, ch) in out_prims:
            wq = np.round(wt * 255).astype(np.int64)
            wq[:, 0] += 255 - wq.sum(1)
            vtx = np.zeros(len(pos), dtype=[("p", "<f4", 3), ("n", "<f4", 3), ("t", "<f4", 2), ("j", "u1", 4), ("w", "u1", 4)])
            vtx["p"], vtx["n"], vtx["t"] = pos, nrm, uv
            vtx["j"], vtx["w"] = np.clip(jn, 0, 255), np.clip(wq, 0, 255)
            f.write(struct.pack("<iII", mi, len(pos), len(ch)))
            f.write(vtx.tobytes())
            f.write(ch.astype("<u2").tobytes())
    return len(out_prims), len(joints), len(textures), sum(len(p[1]) for p in prims), height


def rest_globals(g, joints, parent, root_pre):
    out = []
    for i, n in enumerate(joints):
        l = g.local(n)
        out.append((out[parent[i]] if parent[i] >= 0 else np.eye(4)) @ root_pre[i] @ l)
    return out


# ------------------------------------------------------------------ animation export (with retargeting)
import re
_PREFIX = re.compile(r"^(mixamorig\d*|bip0*1?|biped|armature)[\s:_|]*", re.I)


def canon_key(n):
    n = n.split(":")[-1] if n.lower().startswith("mixamorig") else n
    n = re.sub(r"_\d+$", "", n)   # Sketchfab exports add "_01", "_012"... to bone names
    return re.sub(r"[\s:_.|-]", "", _PREFIX.sub("", n)).lower()


CANON = {"hips": ["hips", "pelvis", "hip"], "spine": ["spine"], "spine1": ["spine1"], "spine2": ["spine2", "chest"],
         "neck": ["neck", "neck1"], "head": ["head"]}
for k, (L, R) in {
    "shoulder": (["leftshoulder", "lclavicle", "shoulderl", "claviclel"], ["rightshoulder", "rclavicle", "shoulderr", "clavicler"]),
    "arm": (["leftarm", "lupperarm", "upperarml", "leftupperarm"], ["rightarm", "rupperarm", "upperarmr", "rightupperarm"]),
    "forearm": (["leftforearm", "lforearm", "forearml", "lowerarml"], ["rightforearm", "rforearm", "forearmr", "lowerarmr"]),
    "hand": (["lefthand", "lhand", "handl"], ["righthand", "rhand", "handr"]),
    "upleg": (["leftupleg", "lthigh", "thighl", "upperlegl", "leftthigh"], ["rightupleg", "rthigh", "thighr", "upperlegr", "rightthigh"]),
    "leg": (["leftleg", "lcalf", "calfl", "shinl", "lowerlegl", "leftcalf"], ["rightleg", "rcalf", "calfr", "shinr", "lowerlegr", "rightcalf"]),
    "foot": (["leftfoot", "lfoot", "footl"], ["rightfoot", "rfoot", "footr"]),
    "toe": (["lefttoebase", "ltoe0", "toel", "toebasel", "lefttoe"], ["righttoebase", "rtoe0", "toer", "toebaser", "righttoe"]),
}.items():
    CANON["l" + k], CANON["r" + k] = L, R
CHILD = {"spine": "spine1", "spine1": "spine2", "neck": "head"}
for sd in "lr":
    CHILD.update({sd + "shoulder": sd + "arm", sd + "arm": sd + "forearm", sd + "forearm": sd + "hand",
                  sd + "upleg": sd + "leg", sd + "leg": sd + "foot"})


def canon_bones(names):
    """names: list of bone names -> {canonical: index}"""
    raw = {}
    for i, n in enumerate(names):
        k = canon_key(n)
        if k and k not in raw:
            raw[k] = i
    b = {}
    for c, lst in CANON.items():
        for a in lst:
            if a in raw:
                b[c] = raw[a]
                break
    if "hips" not in raw and "pelvis" not in raw and "spine" in raw and "spine003" in raw:   # Blender Rigify
        b.update(hips=raw["spine"], spine=raw.get("spine001"), spine1=raw.get("spine002"), spine2=raw["spine003"])
        if "spine004" in raw: b["neck"] = raw["spine004"]
        h = raw.get("spine006", raw.get("spine005"))
        if h is not None: b["head"] = h
    return {k: v for k, v in b.items() if v is not None}


def qmul(a, b):
    ax, ay, az, aw = a; bx, by, bz, bw = b
    return np.array([aw * bx + ax * bw + ay * bz - az * by, aw * by - ax * bz + ay * bw + az * bx,
                     aw * bz + ax * by - ay * bx + az * bw, aw * bw - ax * bx - ay * by - az * bz])


def qinv(q):
    return np.array([-q[0], -q[1], -q[2], q[3]]) / np.dot(q, q)


def qfrom_units(a, b):
    d = float(np.dot(a, b))
    if d < -0.999999:
        ax = np.cross([1, 0, 0], a)
        if np.linalg.norm(ax) < 1e-6: ax = np.cross([0, 1, 0], a)
        ax /= np.linalg.norm(ax)
        return np.array([ax[0], ax[1], ax[2], 0.0])
    c = np.cross(a, b)
    q = np.array([c[0], c[1], c[2], 1 + d])
    return q / np.linalg.norm(q)


class Rig:
    """bones with parents (parent before child), local rest TRS and a fixed 'pre' matrix for roots"""
    def __init__(self, names, parents, rest, pre):
        self.names, self.parents, self.rest, self.pre = names, parents, rest, pre
        self.canon = canon_bones(names)

    def world(self, locals_):
        out = []
        for i, (t, r, s) in enumerate(locals_):
            m = trs_matrix(t, r, s)
            out.append((out[self.parents[i]] if self.parents[i] >= 0 else np.eye(4)) @ self.pre[i] @ m)
        return out


def slerp(a, b, t):
    d = np.dot(a, b)
    if d < 0:
        b, d = -b, -d
    if d > 0.9995:
        r = a + (b - a) * t
    else:
        th = np.arccos(d)
        r = (np.sin((1 - t) * th) * a + np.sin(t * th) * b) / np.sin(th)
    return r / np.linalg.norm(r)


def sample(times, vals, t, quat):
    if t <= times[0]:
        return vals[0]
    if t >= times[-1]:
        return vals[-1]
    k = int(np.searchsorted(times, t) - 1)
    f = (t - times[k]) / max(1e-9, times[k + 1] - times[k])
    return slerp(vals[k], vals[k + 1], f) if quat else vals[k] + (vals[k + 1] - vals[k]) * f


def mat_quat(m):
    return decompose(m)[1]


def rig_from_gltf(g, node_list):
    idx = {n: i for i, n in enumerate(node_list)}
    names, parents, rest, pre = [], [], [], []
    for n in node_list:
        p = g.parent[n]
        chain = np.eye(4)
        while p >= 0 and p not in idx:
            chain = g.local(p) @ chain
            p = g.parent[p]
        names.append(g.nodes[n].get("name", ""))
        parents.append(idx[p] if p >= 0 else -1)
        rest.append(g.trs(n))
        pre.append(chain)
    return Rig(names, parents, rest, pre)


def ordered_nodes(g, nodes):
    def depth(n):
        d, p = 0, g.parent[n]
        while p >= 0:
            d, p = d + 1, g.parent[p]
        return d
    return sorted(nodes, key=depth)


def read_anim(path):
    g = Gltf(path)
    anims = g.j.get("animations", [])
    if not anims:
        raise SystemExit("no animation in " + path)
    an = anims[0]
    chans, tmax = {}, 0.0
    for ch in an["channels"]:
        node = ch["target"].get("node")
        if node is None:
            continue
        smp = an["samplers"][ch["sampler"]]
        times = g.acc(smp["input"]).reshape(-1).astype(np.float64)
        vals = g.acc(smp["output"]).astype(np.float64)
        chans.setdefault(node, {})[ch["target"]["path"]] = (times, vals)
        tmax = max(tmax, float(times[-1]))
    nodes = set(chans)
    if g.j.get("skins"):
        nodes |= set(g.j["skins"][0]["joints"])
    # include ancestors so the hierarchy is complete
    for n in list(nodes):
        p = g.parent[n]
        while p >= 0:
            nodes.add(p)
            p = g.parent[p]
    order = ordered_nodes(g, nodes)
    rig = rig_from_gltf(g, order)
    frames = max(2, int(round(tmax * FPS)) + 1)
    # nodes above the hips (scene root, FBX pivots, CharRoot) stay at rest: their FBX animation
    # often repeats the axis conversion, and the game places the hips on the chair itself
    frozen = set()
    h = rig.canon.get("hips")
    if h is not None:
        p = rig.parents[h]
        while p >= 0:
            frozen.add(p)
            p = rig.parents[p]
    poses = []
    for fi in range(frames):
        t = fi / FPS
        loc = []
        for i, n in enumerate(order):
            t0, r0, s0 = rig.rest[i]
            c = {} if i in frozen else chans.get(n, {})
            tt = sample(*c["translation"], t, False) if "translation" in c else t0
            rr = sample(*c["rotation"], t, True) if "rotation" in c else r0
            ss = sample(*c["scale"], t, False) if "scale" in c else s0
            loc.append((tt, rr, ss))
        poses.append(loc)
    return rig, poses


def retarget(src, poses, dst):
    """bake src animation onto dst rig; returns {dst bone index: [frames x quat]}"""
    keys = [k for k in dst.canon if k in src.canon]
    if len(keys) < 6:
        return None
    S0w, D0w = src.world(src.rest), dst.world(dst.rest)
    S0i = {k: qinv(mat_quat(S0w[src.canon[k]])) for k in keys}
    D0 = {k: mat_quat(D0w[dst.canon[k]]) for k in keys}
    for k in keys:   # align A-pose / T-pose rest directions
        ch = CHILD.get(k)
        if not ch or ch not in src.canon or ch not in dst.canon:
            continue
        ds = S0w[src.canon[ch]][:3, 3] - S0w[src.canon[k]][:3, 3]
        dd = D0w[dst.canon[ch]][:3, 3] - D0w[dst.canon[k]][:3, 3]
        if np.dot(ds, ds) < 1e-10 or np.dot(dd, dd) < 1e-10:
            continue
        D0[k] = qmul(qfrom_units(dd / np.linalg.norm(dd), ds / np.linalg.norm(ds)), D0[k])
    key_of = {dst.canon[k]: k for k in keys}
    out = {i: [] for i in key_of}
    for loc in poses:
        sw = src.world(loc)
        dworld = []
        for i in range(len(dst.names)):
            t, r, s = dst.rest[i]
            pm = ( dworld[dst.parents[i]] if dst.parents[i] >= 0 else np.eye(4) ) @ dst.pre[i]
            if i in key_of:
                k = key_of[i]
                want = qmul(qmul(mat_quat(sw[src.canon[k]]), S0i[k]), D0[k])
                r = qmul(qinv(mat_quat(pm)), want)
                r = r / np.linalg.norm(r)
                out[i].append(r)
            dworld.append(pm @ trs_matrix(t, r, s))
    return out


def write_anim(out, frames, nbones, tracks):
    with open(out, "wb") as f:
        f.write(b"CANI")
        f.write(struct.pack("<IfI", frames, FPS, nbones))
        for i in range(nbones):
            q = tracks.get(i)
            f.write(struct.pack("<I", 1 if q is not None else 0))
            if q is not None:
                f.write(np.array(q, "<f4").tobytes())


def convert_texture(path, out):
    """floor and ground images -> raw RGBA, power-of-two sides (wide courts keep 2:1)"""
    im = Image.open(path).convert("RGBA")
    w, h = im.size
    pw = 64
    while pw < w and pw < 2048:
        pw *= 2
    if w < h * 1.5 and pw > 1024:
        pw = 1024   # square tiles (sand, floors, walls) repeat anyway
    ph = pw // 2 if w >= h * 1.5 else pw
    im = im.resize((pw, ph), Image.LANCZOS)
    with open(out, "wb") as f:
        f.write(b"CTEX")
        f.write(struct.pack("<II", pw, ph))
        f.write(im.tobytes())
    return pw, ph


def main():
    os.makedirs(DST, exist_ok=True)
    for old in glob.glob(os.path.join(DST, "*.c*")):
        os.remove(old)
    tmp = tempfile.mkdtemp()
    for p in sorted(glob.glob(os.path.join(SRC, "texturas", "*"))):
        if p.lower().endswith((".jpg", ".jpeg", ".png")):
            name = os.path.splitext(os.path.basename(p))[0].lower().replace(" ", "_")
            w, h = convert_texture(p, os.path.join(DST, "tex_" + name + ".ctex"))
            print("  textura %-22s %dx%d" % (name, w, h))
    # particle sprites (Kenney Particle Pack): one 1024 x 1024 atlas of 8 x 8 cells of 128 px,
    # white shape -> alpha mask, tinted in the game. The order must match enum Sprite in src/fx.h.
    cells = ["smoke_%02d" % i for i in range(1, 11)] + ["spark_%02d" % i for i in range(1, 8)] + ["flare_01", "light_01"] + \
            ["star_%02d" % i for i in range(4, 8)] + ["dirt_02", "circle_05", "twirl_02", "scorch_01"] + ["trace_%02d" % i for i in range(1, 8)]
    if glob.glob(os.path.join(SRC, "particulas", "*.png")):
        atlas = Image.new("RGBA", (1024, 1024), (255, 255, 255, 0))
        found = 0
        for k, name in enumerate(cells):
            p = os.path.join(SRC, "particulas", name + ".png")
            if not os.path.exists(p):
                continue
            im = Image.open(p).convert("RGBA").resize((124, 124), Image.LANCZOS)
            r, g, b, a = im.split()
            lum = Image.merge("RGB", (r, g, b)).convert("L")
            alpha = Image.eval(Image.merge("LA", (lum, a)).split()[0], lambda v: v)
            mask = Image.new("L", im.size)
            mask.putdata([la * aa // 255 for la, aa in zip(lum.getdata(), a.getdata())])
            cell = Image.new("RGBA", (124, 124), (255, 255, 255, 0))
            cell.putalpha(mask)
            atlas.paste(cell, ((k % 8) * 128 + 2, (k // 8) * 128 + 2))
            found += 1
        with open(os.path.join(DST, "tex_particulas.ctex"), "wb") as f:
            f.write(b"CTEX" + struct.pack("<II", 1024, 1024) + atlas.tobytes())
        print("  particulas: atlas con %d de %d" % (found, len(cells)))
    chars, anims = [], []
    for sub, kind in (("personajes", "char"), ("sillas", "static"), ("objetos", "static"), ("animaciones", "anim")):
        for p in sorted(glob.glob(os.path.join(SRC, sub, "*"))):
            if not p.lower().endswith((".fbx", ".glb")):
                continue
            name = os.path.splitext(os.path.basename(p))[0].lower().replace(" ", "_")
            glb = to_glb(p, tmp)
            if kind == "anim":
                anims.append((name, glb))
                continue
            np_, nj, nt, nv, h = convert_model(glb, os.path.join(DST, name + ".cmdl"), kind == "char")
            print("  model %-24s %6d verts, %d parts, %d bones, %d textures" % (name, nv, np_, nj, nt))
            if kind == "char":
                g = Gltf(glb)
                skin = g.j["skins"][0]
                chars.append((name, rig_from_gltf(g, ordered_nodes(g, skin["joints"]))))
    for aname, glb in anims:
        src, poses = read_anim(glb)
        for cname, dst in chars:
            tr = retarget(src, poses, dst)
            if tr is None:
                print("  anim  %-24s -> %s: skeleton not recognised, skipped" % (aname, cname))
                continue
            write_anim(os.path.join(DST, "%s__%s.canim" % (cname, aname)), len(poses), len(dst.names), tr)
        print("  anim  %-24s %4d frames -> %d characters" % (aname, len(poses), len(chars)))
    shutil.rmtree(tmp, ignore_errors=True)


if __name__ == "__main__":
    main()
