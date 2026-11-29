"""The cliff cities' townspeople into the game (2026-11-28): each person's Meshy model, skeleton and moves
(art/people/meshy/make_people.py: out/<name>_rig, out/<name>_anims) made into what the game draws (game/src/CityFolk.cpp).

The owner, 2026-11-28: "in cities i want some NPCs , create at least 10-15 different 3D model of people, make sure
windy,icy and fire people has different look and let them walk/work/manage/handle the cities", and of their moves: "use
meshy for animations also then". So every move is Meshy's (its rig's walk and run and four of its animation library's for
each person); none is posed by code.

For each person, into the game's compiled folder (People/):
  <Name>.dmesh         its mesh as Meshy rigged it (its bind pose), compiled by the asset builder's static-pipeline, each
                       vertex's four joints and weights from the rig written in (the creatures' layout, 72 bytes a vertex)
  <Name>BaseColor.png  its colour, 1024 px; <Name>Normal.png its normal map, 1024 px (when there is one)
  <Name>.folk          its moves:

  "FOLK" u32 version (1) u32 joints u32 clips f32 foot (its lowest point as it stands: on the ground) f32 height
  f32 facing (the way its face looks in its mesh, as a yaw: 0 along +z)
  per clip: char[24] name ("<kind>:<what>", kinds walk run work talk idle look bow; and move: one that goes its own way,
            as Meshy's "push", 2.9 m: kept but not played), u32 frames, f32 fps, f32 pace (m/s it
            walks at: its drift taken out, measured by its feet while down; 0 in place), u32 flags (1: a walk or run),
            then frames x joints x 12 f32: each joint's skinning matrix (its mesh as it stands -> posed) as DirectX's
            row-vector matrix, its four rows' first three columns (the fourth column 0 0 0 1)
            Each clip starts with its hips over the rig's own as it stands (where the game puts the person).

Usage: python bake_people.py <meshy out folder> <game compiled People folder> <asset builder exe> [--preview <folder>] [name ...]
"""
import io, json, pathlib, shutil, struct, subprocess, sys, tempfile
import numpy as np
from PIL import Image, ImageDraw
from scipy.spatial import cKDTree

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "monsters"))
sys.path.insert(0, str(HERE / "meshy"))
from rig_models import read as read_dmesh, write as write_dmesh   # (the .dmesh's layout, the creatures')
from make_people import PEOPLE                                     # (each person's height and Meshy's actions)

FPS = 30.0
# Meshy's animation library's actions as named here (GET v1/animations/library, 2026-11-28): "<kind>:<what>"
ACTIONS = {
    0: "idle:idle", 1: "walk:woman", 11: "idle:one", 12: "idle:two", 41: "bow:formal", 42: "bow:gentle", 56: "talk:chat",
    121: "walk:thoughtful", 128: "work:hammer", 237: "work:chop", 243: "idle:three", 245: "idle:five", 247: "idle:seven",
    250: "idle:ten", 261: "move:push", 262: "work:crouchpush", 274: "work:pickplace", 276: "work:pickup",
    278: "work:basket", 281: "work:inspect", 283: "work:pull", 309: "talk:hip", 310: "talk:raised", 311: "talk:angry",
    313: "talk:open", 314: "talk:right", 331: "work:highpull", 335: "look:axe", 336: "look:long", 337: "look:torch",
    338: "look:short", 341: "walk:looking", 365: "work:kneel", 551: "walk:carry",
}
COMP = {5120: np.int8, 5121: np.uint8, 5122: np.int16, 5123: np.uint16, 5125: np.uint32, 5126: np.float32}
NCOMP = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4, "MAT2": 4, "MAT3": 9, "MAT4": 16}
NORM = {np.int8: 127.0, np.uint8: 255.0, np.int16: 32767.0, np.uint16: 65535.0}


class Glb:
    def __init__(self, path):
        data = pathlib.Path(path).read_bytes()
        assert data[:4] == b"glTF", path
        self.doc, self.bin, off = None, b"", 12
        while off + 8 <= len(data):
            ln, kind = struct.unpack_from("<I4s", data, off)
            off += 8
            if kind == b"JSON": self.doc = json.loads(data[off:off + ln])
            elif kind == b"BIN\x00": self.bin = data[off:off + ln]
            off += ln
        self.nodes = self.doc.get("nodes", [])
        self.parent = [-1] * len(self.nodes)
        for i, n in enumerate(self.nodes):
            for c in n.get("children", []): self.parent[c] = i
        self.names = [n.get("name", "node%d" % i) for i, n in enumerate(self.nodes)]
        self.order, todo = [], [i for i in range(len(self.nodes)) if self.parent[i] < 0]
        while todo:
            i = todo.pop(0); self.order.append(i); todo += self.nodes[i].get("children", [])

    def acc(self, i):
        a = self.doc["accessors"][i]
        dt = np.dtype(COMP[a["componentType"]]); n = NCOMP[a["type"]]; count = a["count"]
        if "bufferView" not in a: return np.zeros((count, n), np.float32)
        bv = self.doc["bufferViews"][a["bufferView"]]
        start = bv.get("byteOffset", 0) + a.get("byteOffset", 0)
        size = dt.itemsize * n
        stride = bv.get("byteStride") or size
        if stride == size:
            arr = np.frombuffer(self.bin, dt, count=count * n, offset=start).reshape(count, n).copy()
        else:
            raw = np.frombuffer(self.bin, np.uint8, count=stride * (count - 1) + size, offset=start)
            raw = np.concatenate([raw, np.zeros(stride - size, np.uint8)]).reshape(count, stride)[:, :size]
            arr = raw.copy().view(dt).reshape(count, n)
        if a.get("normalized") and dt.type in NORM: return arr.astype(np.float32) / NORM[dt.type]
        return arr

    def image(self, texture):
        if texture is None: return None
        img = self.doc["images"][self.doc["textures"][texture]["source"]]
        if "bufferView" not in img: return None
        bv = self.doc["bufferViews"][img["bufferView"]]
        o = bv.get("byteOffset", 0)
        return Image.open(io.BytesIO(self.bin[o:o + bv["byteLength"]]))


def quat_mats(q):
    q = q / np.linalg.norm(q, axis=-1, keepdims=True)
    x, y, z, w = q[..., 0], q[..., 1], q[..., 2], q[..., 3]
    R = np.empty(q.shape[:-1] + (3, 3))
    R[..., 0, 0] = 1 - 2 * (y * y + z * z); R[..., 0, 1] = 2 * (x * y - z * w); R[..., 0, 2] = 2 * (x * z + y * w)
    R[..., 1, 0] = 2 * (x * y + z * w); R[..., 1, 1] = 1 - 2 * (x * x + z * z); R[..., 1, 2] = 2 * (y * z - x * w)
    R[..., 2, 0] = 2 * (x * z - y * w); R[..., 2, 1] = 2 * (y * z + x * w); R[..., 2, 2] = 1 - 2 * (x * x + y * y)
    return R


def trs(t, q, s):
    M = np.zeros((len(t), 4, 4)); M[:, 3, 3] = 1
    M[:, :3, :3] = quat_mats(q) * s[:, None, :]
    M[:, :3, 3] = t
    return M


def sample(g, anim, ts):
    """Each animated node's translation, rotation and scale at the times ts (linear; rotations nlerped)."""
    T, R, S = {}, {}, {}
    for ch in anim["channels"]:
        node, path = ch["target"].get("node"), ch["target"]["path"]
        if node is None or path not in ("translation", "rotation", "scale"): continue
        smp = anim["samplers"][ch["sampler"]]
        tin = g.acc(smp["input"])[:, 0].astype(float)
        val = g.acc(smp["output"]).astype(float)
        if smp.get("interpolation") == "CUBICSPLINE": val = val.reshape(len(tin), 3, -1)[:, 1, :]
        k = np.clip(np.searchsorted(tin, ts, side="right") - 1, 0, len(tin) - 1)
        k1 = np.minimum(k + 1, len(tin) - 1)
        u = np.clip((ts - tin[k]) / np.maximum(tin[k1] - tin[k], 1e-9), 0, 1)[:, None]
        if smp.get("interpolation") == "STEP": u = u * 0
        a, b = val[k], val[k1]
        if path == "rotation":
            b = np.where((a * b).sum(1, keepdims=True) < 0, -b, b)
            v = a * (1 - u) + b * u
            R[node] = v / np.linalg.norm(v, axis=1, keepdims=True)
        else:
            (T if path == "translation" else S)[node] = a * (1 - u) + b * u
    return T, R, S


def globals_at(g, T, R, S, F):
    G = {}
    for i in g.order:
        n = g.nodes[i]
        if "matrix" in n and i not in T and i not in R and i not in S:
            L = np.broadcast_to(np.array(n["matrix"], float).reshape(4, 4).T, (F, 4, 4))
        else:
            t = T.get(i, np.tile(np.array(n.get("translation", [0, 0, 0]), float), (F, 1)))
            r = R.get(i, np.tile(np.array(n.get("rotation", [0, 0, 0, 1]), float), (F, 1)))
            s = S.get(i, np.tile(np.array(n.get("scale", [1, 1, 1]), float), (F, 1)))
            L = trs(t, r, s)
        G[i] = L if g.parent[i] < 0 else G[g.parent[i]] @ L
    return G


def skinned_node(g):
    for i, n in enumerate(g.nodes):
        if "skin" in n and "mesh" in n: return i, g.doc["skins"][n["skin"]]
    raise SystemExit("no skinned mesh in it")


def write_mesh_glb(path, name, P, N, UV, idx):
    """A GLB of the mesh alone as it stands (its node Doorways_<name>, as the asset builder's importer wants)."""
    parts, views, accs, off = [], [], [], 0
    def add(arr, kind, comp, target, mm=False):
        nonlocal off
        b = arr.tobytes(); b += b"\0" * (-len(b) % 4)
        views.append({"buffer": 0, "byteOffset": off, "byteLength": arr.nbytes, "target": target})
        a = {"bufferView": len(views) - 1, "componentType": comp, "count": len(arr), "type": kind}
        if mm: a["min"] = arr.min(0).tolist(); a["max"] = arr.max(0).tolist()
        accs.append(a); parts.append(b); off += len(b)
        return len(accs) - 1
    ip = add(P.astype(np.float32), "VEC3", 5126, 34962, True)
    inn = add(N.astype(np.float32), "VEC3", 5126, 34962)
    iuv = add(UV.astype(np.float32), "VEC2", 5126, 34962)
    ii = add(idx.astype(np.uint32), "SCALAR", 5125, 34963)
    doc = {"asset": {"version": "2.0"}, "scene": 0, "scenes": [{"nodes": [0]}],
           "nodes": [{"name": "Doorways_" + name, "mesh": 0}],
           "meshes": [{"primitives": [{"attributes": {"POSITION": ip, "NORMAL": inn, "TEXCOORD_0": iuv}, "indices": ii, "material": 0}]}],
           "materials": [{"name": name, "pbrMetallicRoughness": {"baseColorFactor": [1, 1, 1, 1], "metallicFactor": 0, "roughnessFactor": .8}}],
           "accessors": accs, "bufferViews": views, "buffers": [{"byteLength": off}]}
    body = json.dumps(doc, separators=(",", ":")).encode(); body += b" " * (-len(body) % 4)
    binb = b"".join(parts)
    path.write_bytes(struct.pack("<4sII", b"glTF", 2, 12 + 8 + len(body) + 8 + len(binb)) + struct.pack("<I4s", len(body), b"JSON") + body +
                     struct.pack("<I4s", len(binb), b"BIN\x00") + binb)


def render(P, idx, colours, side=False, size=(150, 240), lo=None, hi=None):
    """A flat-shaded picture of the posed mesh (front, or from its right side), painter's order."""
    tri = P[idx.reshape(-1, 3)]
    n = np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0]); n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12)
    light = np.array([.35, .6, .72]); light /= np.linalg.norm(light)
    shade = .35 + .65 * np.abs(n @ light)
    sx = (tri[..., 2] if side else tri[..., 0]); depth = (tri[..., 0] if side else tri[..., 2]).mean(1)
    sy = tri[..., 1]
    W, H = size
    span = (hi - lo) * 1.08; mid = (hi + lo) / 2
    k = H / span
    xs = W / 2 + (sx - (mid[2] if side else mid[0])) * k; ys = H / 2 - (sy - mid[1]) * k
    img = Image.new("RGB", size, (236, 236, 236)); d = ImageDraw.Draw(img)
    for t in np.argsort(depth if not side else -depth):
        c = tuple(int(v) for v in np.clip(colours[t] * shade[t], 0, 255))
        d.polygon([(xs[t, 0], ys[t, 0]), (xs[t, 1], ys[t, 1]), (xs[t, 2], ys[t, 2])], fill=c)
    return img


def bake(name, src, dest, builder, work, preview):
    Name = "".join(w.capitalize() for w in name.split("_"))
    rig_dir, anim_dir = src / (name + "_rig"), src / (name + "_anims")
    rg = Glb(rig_dir / "result_rigged_character_glb_url.glb")
    mesh_node, skin = skinned_node(rg)
    joints = skin["joints"]; J = len(joints)
    jnames = [rg.names[j] for j in joints]
    IBM = rg.acc(skin["inverseBindMatrices"]).astype(float).reshape(J, 4, 4).transpose(0, 2, 1)
    G0 = globals_at(rg, {}, {}, {}, 1)
    # the mesh as it stands: as its skin puts it (glTF: a skinned mesh's node's own place is not used; its points go by
    # its joints alone, each joint's place times its inverse bind: the same for every joint as it stands, here 1.78 m
    # tall where its node scales it by 0.01)
    Bs = np.stack([G0[j][0] for j in joints]) @ IBM
    W = Bs.mean(0)
    spread = float(np.abs(Bs - W[None]).max())
    Winv = np.linalg.inv(W)
    P, N, UV, JI, JW, IDX, base = [], [], [], [], [], [], 0
    prims = rg.doc["meshes"][rg.nodes[mesh_node]["mesh"]]["primitives"]
    for pr in prims:
        at = pr["attributes"]
        p = rg.acc(at["POSITION"]).astype(float)
        P.append(p @ W[:3, :3].T + W[:3, 3])
        nr = rg.acc(at["NORMAL"]).astype(float) if "NORMAL" in at else np.tile([0., 1, 0], (len(p), 1))
        nr = nr @ np.linalg.inv(W[:3, :3]); nr /= np.maximum(np.linalg.norm(nr, axis=1, keepdims=True), 1e-12)
        N.append(nr)
        UV.append(rg.acc(at["TEXCOORD_0"]).astype(float) if "TEXCOORD_0" in at else np.zeros((len(p), 2)))
        JI.append(rg.acc(at["JOINTS_0"]).astype(np.int64)); JW.append(rg.acc(at["WEIGHTS_0"]).astype(float))
        IDX.append((rg.acc(pr["indices"])[:, 0].astype(np.int64) if "indices" in pr else np.arange(len(p))) + base)
        base += len(p)
    P, N, UV, JI, JW, IDX = (np.concatenate(v) for v in (P, N, UV, JI, JW, IDX))
    print("%s: %d vertices, %d triangles, %d joints, %d primitive(s); its joints' binds differ by %.2g; height %.3f m; joints: %s" %
          (Name, len(P), len(IDX) // 3, J, len(prims), spread, P[:, 1].max() - P[:, 1].min(), " ".join(jnames)))
    if spread > 1e-3: raise SystemExit("%s: its joints do not agree where its mesh stands" % Name)
    # its mesh compiled; Meshy's weights written in, vertex by vertex (each to its own in the compiled one: by place)
    glb = work / (Name + ".glb")
    write_mesh_glb(glb, Name, P, N, UV, IDX)
    out = work / (Name + "_out")
    r = subprocess.run([builder, "static-pipeline", str(glb), str(out)], capture_output=True, text=True)
    made = list(out.rglob("*.dmesh"))
    if not made: raise SystemExit("%s: the static-pipeline made no .dmesh: %s %s" % (Name, r.stdout[-600:], r.stderr[-300:]))
    shutil.copy(made[0], dest / (Name + ".dmesh"))
    data, count, Pd = read_dmesh(dest / (Name + ".dmesh"))
    best = None
    for F in (np.diag([1., 1, 1]), np.diag([1., 1, -1]), np.diag([-1., 1, 1])):
        dist, near = cKDTree(P @ F.T).query(Pd.astype(float))
        if best is None or dist.max() < best[0]: best = (dist.max(), F, near)
    far, Fm, near = best
    if far > 2e-3: raise SystemExit("%s: its compiled vertices are not its own (%.4f m off)" % (Name, far))
    ji, jw = JI[near], JW[near]
    jw = jw / np.maximum(jw.sum(1, keepdims=True), 1e-9)
    ji = np.where(jw > 0, ji, 0)
    write_dmesh(dest / (Name + ".dmesh"), data, count, ji, jw.astype(np.float32))
    F4 = np.eye(4); F4[:3, :3] = Fm; F4i = np.linalg.inv(F4)
    facing = 0.0 if Fm[2, 2] > 0 else float(np.pi)
    foot, height = float(Pd[:, 1].min()), float(Pd[:, 1].max() - Pd[:, 1].min())
    print("   compiled: %d vertices (%s), the farthest %.5f m from its own" % (count, "as it is" if Fm[2, 2] > 0 and Fm[0, 0] > 0 else "flipped", far))
    hips = next((k for k, nm in enumerate(jnames) if "hip" in nm.lower()), next(k for k, j in enumerate(joints) if rg.parent[j] not in joints))
    feet = [k for k, nm in enumerate(jnames) if "foot" in nm.lower() and "end" not in nm.lower()][:2]
    rest_hips = G0[joints[hips]][0][:3, 3]                          # (where its hips are as it stands)
    # its clips: the rig's walk and run, then Meshy's four for it
    sources = [("walk:walk", Glb(rig_dir / "result_basic_animations_walking_glb_url.glb"), 0),
               ("run:run", Glb(rig_dir / "result_basic_animations_running_glb_url.glb"), 0)]
    ag = Glb(anim_dir / "result_animation_glb_url.glb")
    acts = PEOPLE[name][2]
    anims = ag.doc.get("animations", [])
    print("   its animations' names:", [a.get("name") for a in anims])
    for k, act in enumerate(acts):
        if k < len(anims): sources.append((ACTIONS.get(act, "work:a%d" % act), ag, k))
    clips, sheet_rows = [], []
    tex = None
    mat = prims[0].get("material")
    m = rg.doc["materials"][mat] if mat is not None and rg.doc.get("materials") else {}
    base_img = rg.image(m.get("pbrMetallicRoughness", {}).get("baseColorTexture", {}).get("index"))
    norm_img = rg.image(m.get("normalTexture", {}).get("index"))
    model_dir = src / (name + "_model")
    if base_img is None: base_img = Image.open(model_dir / "texture_urls_0_base_color.png")
    if norm_img is None and (model_dir / "texture_urls_0_normal.png").exists(): norm_img = Image.open(model_dir / "texture_urls_0_normal.png")
    base_img = base_img.convert("RGB"); base_img.resize((1024, 1024), Image.LANCZOS).save(dest / (Name + "BaseColor.png"))
    if norm_img is not None: norm_img.convert("RGB").resize((1024, 1024), Image.LANCZOS).save(dest / (Name + "Normal.png"))
    print("   textures: colour %s, normal %s" % (base_img.size, None if norm_img is None else norm_img.size))
    if preview:
        tex = np.asarray(base_img.resize((256, 256)), float)
        tuv = UV[IDX.reshape(-1, 3)].mean(1)
        colours = tex[np.clip((tuv[:, 1] % 1) * 255, 0, 255).astype(int), np.clip((tuv[:, 0] % 1) * 255, 0, 255).astype(int)]
    for label, g, ai in sources:
        anim = g.doc["animations"][ai]
        end = max(float(g.acc(anim["samplers"][ch["sampler"]]["input"])[:, 0].max()) for ch in anim["channels"])
        n = max(2, int(round(end * FPS)))
        ts = np.append(np.arange(n) / FPS, end)
        T, R, S = sample(g, anim, ts)
        G = globals_at(g, T, R, S, len(ts))
        at = {nm: i for i, nm in enumerate(g.names)}
        miss = [nm for nm in jnames if nm not in at]
        if miss: raise SystemExit("%s %s: its joints are not the rig's (%s)" % (Name, label, " ".join(miss[:6])))
        Gj = np.stack([G[at[nm]] for nm in jnames], axis=1)
        # (its own skin's inverse binds when it has one with these joints, else the rig's)
        ibm = IBM
        try:
            _, sk = skinned_node(g)
            if [g.names[j] for j in sk["joints"]] == jnames: ibm = g.acc(sk["inverseBindMatrices"]).astype(float).reshape(J, 4, 4).transpose(0, 2, 1)
        except SystemExit:
            pass
        hp = Gj[:, hips, :3, 3]
        d = hp[-1] - hp[0]
        drift = np.array([d[0], 0.0, d[2]])
        # where it starts: its hips over the rig's own as it stands (Meshy's "hammer" starts 0.42 m off them, its "chat"
        # 0.60 m: the person would stand that far from its place)
        start = np.array([hp[0][0] - rest_hips[0], 0.0, hp[0][2] - rest_hips[2]])
        shift = np.tile(np.eye(4), (len(ts), 1, 1)); shift[:, :3, 3] = -(start[None] + (ts / end)[:, None] * drift[None])
        Gs = F4[None, None] @ shift[:, None] @ Gj                    # its joints in place, in the .dmesh's space
        Sk = Gs @ (ibm @ Winv @ F4i)[None]                           # mesh as it stands -> posed, in the .dmesh's space
        Sk, Gs = Sk[:-1], Gs[:-1]
        pace = 0.0
        if label.startswith(("walk", "run")) and feet:
            fwd = Fm @ np.array([0, 0, 1.0])
            vals = []
            for k in feet:
                p = Gs[:, k, :3, 3]; y = p[:, 1]
                v = np.gradient(p @ fwd) * FPS
                down = y < y.min() + .03
                if down.sum() >= 3: vals.append(float(np.median(-v[down])))
            if vals: pace = float(np.mean(vals))
        rows = Sk.transpose(0, 1, 3, 2)[..., :3]                     # (frames, joints, 4 rows, 3 columns)
        clips.append({"name": label, "frames": n, "pace": max(pace, 0.0), "flags": 1 if label.startswith(("walk", "run")) else 0,
                      "m": np.ascontiguousarray(rows, np.float32)})
        print("   %-16s %5.2f s %4d frames  drift %5.2f m (heading %4.0f deg, %4.2f m/s)  pace by its feet %4.2f m/s  start %.2f m off" %
              (label, end, n, float(np.hypot(d[0], d[2])), float(np.degrees(np.arctan2(d[0], d[2]))), float(np.hypot(d[0], d[2])) / end, pace,
               float(np.hypot(start[0], start[2]))))
        if preview:
            pics = []
            for f in np.linspace(0, n - 1, 6).astype(int):
                M = Sk[f]                                            # (joints, 4, 4) in the .dmesh's space: back to the GLB's
                Mg = F4i[None] @ M @ F4[None]
                q = np.zeros_like(P)
                for c in range(4):
                    w = jw[:, c] if False else JW[:, c] / np.maximum(JW.sum(1), 1e-9)
                    q += w[:, None] * (np.einsum("nij,nj->ni", Mg[JI[:, c]][:, :3, :3], P) + Mg[JI[:, c]][:, :3, 3])
                lo, hi = P.min(0) - [.4, .1, .6], P.max(0) + [.4, .1, .6]
                pics.append(render(q, IDX, colours, False, lo=lo, hi=hi)); pics.append(render(q, IDX, colours, True, lo=lo, hi=hi))
            sheet_rows.append((label, pics))
    with open(dest / (Name + ".folk"), "wb") as f:
        f.write(b"FOLK" + struct.pack("<IIIfff", 1, J, len(clips), foot, height, facing))
        for c in clips:
            f.write(c["name"].encode()[:23].ljust(24, b"\0") + struct.pack("<IffI", c["frames"], FPS, c["pace"], c["flags"]))
            f.write(c["m"].astype("<f4").tobytes())
    print("   %s.folk: %d clips, %.1f MB" % (Name, len(clips), (dest / (Name + ".folk")).stat().st_size / 1e6))
    if preview:
        w, h = 150, 240
        sheet = Image.new("RGB", (12 * w, len(sheet_rows) * (h + 16)), "white"); dr = ImageDraw.Draw(sheet)
        for r_, (label, pics) in enumerate(sheet_rows):
            dr.text((4, r_ * (h + 16) + 2), "%s  %s" % (Name, label), fill=(0, 0, 0))
            for c_, pic in enumerate(pics): sheet.paste(pic, (c_ * w, r_ * (h + 16) + 16))
        preview.mkdir(parents=True, exist_ok=True)
        sheet.save(preview / (Name + ".jpg"), quality=85)


def main():
    args = sys.argv[1:]
    preview = None
    if "--preview" in args:
        i = args.index("--preview"); preview = pathlib.Path(args[i + 1]); del args[i:i + 2]
    src, dest, builder = pathlib.Path(args[0]), pathlib.Path(args[1]), args[2]
    names = args[3:] or [n for n in PEOPLE if (src / (n + "_anims") / "result_animation_glb_url.glb").exists()]
    dest.mkdir(parents=True, exist_ok=True)
    work = pathlib.Path(tempfile.mkdtemp(prefix="ce_people_"))
    try:
        for name in names: bake(name, src, dest, builder, work, preview)
    finally:
        shutil.rmtree(work, ignore_errors=True)


if __name__ == "__main__":
    main()
