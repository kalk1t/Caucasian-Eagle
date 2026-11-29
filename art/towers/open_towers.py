"""Open the three tower models so that she can go in and up (2026-11-28, the owner: "the towers i want to be enterable
and make circle stairs in each to walk up and we should be able to reach top").

    python -I art/towers/open_towers.py <testing/MapLab> <game/assets/Compiled/Landmarks/Towers> <uncut folder>

The cuts are testing/MapLab/towerinside.py's PLAN (the same numbers the map builds the insides by). Each tower's compiled
model (.dmesh) is cut from its uncut copy in <uncut folder> (made there from the compiled one the first time: run it
again and it cuts the same again):
  - a door's leaf, a slit's back ("leaf", "window"): every face in its outline (a little shrunk: its jambs stay) from
    the lining out to its depth taken out;
  - a way through a wall ("clip"): the faces in its depth crossing its outline clipped along it (their points'
    normals, tangents and uvs carried along), those in it taken out, and every face behind them in it; a face edge-on
    to the wall (a window's jamb in it) taken out, a level one at its foot (a deck) kept;
  - every face inside the shaft (round its middle, from the floor to the ceiling, or to an open top's lining's top);
  - its top open (2026-11-28, the owner: "the top roof like open"; PLAN's open cut): every face over its rule's height
    taken out, one crossing it clipped along it (its part under it kept), last, on the mesh as the cuts above leave it.
Its points are all kept (the new ones after them): the model's bounds, by which the game places it, are as they were.
"""
import math
import os
import shutil
import struct
import sys

import numpy as np

sys.path.insert(0, os.path.abspath(sys.argv[1]))
import towerinside as TI  # noqa: E402

TOWERS, UNCUT = os.path.abspath(sys.argv[2]), os.path.abspath(sys.argv[3])
VERT = np.dtype([("pos", "<f4", 3), ("nrm", "<f4", 3), ("tan", "<f4", 4), ("uv", "<f4", 2), ("joint", "<u2", 4), ("weight", "<f4", 4)])
assert VERT.itemsize == 72


def read(path):
    b = open(path, "rb").read()
    magic, version, hsize, dsize = struct.unpack_from("<4I", b, 0)
    assert hsize == 16 and len(b) == 16 + dsize, path
    head = list(struct.unpack_from("<4I6f4I", b, 16))
    vc, ic, sc, stride = head[:4]
    assert stride == 72, path
    o = 16 + 56
    V = np.frombuffer(b, VERT, vc, o).copy(); o += vc * 72
    I = np.frombuffer(b, "<u4", ic, o).astype(np.int64).reshape(-1, 3); o += 4 * ic
    S = [list(struct.unpack_from("<4I", b, o + 16 * k)) for k in range(sc)]
    return (magic, version), head, V, I, S


def write(path, mv, head, V, I, S):
    head = list(head); head[0] = len(V); head[1] = I.size; head[2] = len(S)
    body = struct.pack("<4I6f4I", *head) + V.tobytes() + I.astype("<u4").tobytes() + b"".join(struct.pack("<4I", *s) for s in S)
    with open(path, "wb") as f:
        f.write(struct.pack("<4I", mv[0], mv[1], 16, len(body)) + body)


def carry(V, new_pts):
    """New points ((a, b, c, weights of a face's corners) each) with everything a point carries, after V's (their normals
    and tangents made whole again)."""
    if not new_pts: return V
    a_, b_, c_ = (np.array([q[k] for q in new_pts]) for k in range(3))
    w = np.array([q[3:] for q in new_pts], float)
    NV = np.zeros(len(new_pts), VERT)
    for fld in ("pos", "nrm", "tan", "uv", "weight"):
        NV[fld] = (V[fld][a_].astype(float) * w[:, 0:1] + V[fld][b_].astype(float) * w[:, 1:2] + V[fld][c_].astype(float) * w[:, 2:3]).astype(np.float32)
    n_ = NV["nrm"].astype(float); NV["nrm"] = (n_ / np.maximum(np.linalg.norm(n_, axis=1, keepdims=True), 1e-12)).astype(np.float32)
    t_ = NV["tan"].astype(float); t_[:, :3] /= np.maximum(np.linalg.norm(t_[:, :3], axis=1, keepdims=True), 1e-12)
    t_[:, 3] = V["tan"][a_, 3]; NV["tan"] = t_.astype(np.float32)
    NV["joint"] = V["joint"][a_]
    return np.concatenate([V, NV])


def spires(P, I, y0, most, ycut):
    """The faces of each piece standing clear over y0 (faces wholly over it, joined by their points: welded) of at most
    most faces, and the steep faces reaching over ycut joined to them (down to it: the fire tower's merlons and horns,
    from the crown they stand on, and not its bowl, nor along its floors)."""
    _, wid = np.unique(np.round(P / 1e-5).astype(np.int64), axis=0, return_inverse=True)
    wid = wid.ravel(); W_ = wid[I]; Y = P[I][:, :, 1]
    over = np.where(Y.min(axis=1) > y0)[0]
    par = np.arange(int(wid.max()) + 1)
    def find(a):
        while par[a] != a:
            par[a] = par[par[a]]; a = par[a]
        return a
    for f in over:
        r0 = find(W_[f, 0])
        for v in W_[f, 1:]: par[find(v)] = r0
    roots = np.array([find(W_[f, 0]) for f in over], dtype=np.int64)
    size = {}
    for r_ in roots: size[r_] = size.get(r_, 0) + 1
    keep = np.zeros(len(I), bool)
    keep[over[np.array([size[r_] <= most for r_ in roots], bool)]] = True
    tri = P[I]; nrm = np.cross(tri[:, 1] - tri[:, 0], tri[:, 2] - tri[:, 0])
    steep = np.abs(nrm[:, 1]) < 0.7 * np.maximum(np.linalg.norm(nrm, axis=1), 1e-15)
    across = (Y.max(axis=1) > ycut) & steep & ~keep
    for _ in range(40):
        held = np.zeros(len(par), bool); held[W_[keep].ravel()] = True
        add = across & held[W_].any(axis=1)
        if not add.any(): break
        keep |= add; across &= ~add
    return keep


def open_top(V, I, rules, middle, H):
    """Its top open: each face under the first of the rules it is in ("spires", (y0, most, y), None: a small piece
    standing clear over y0, kept whole, down to y; "square", s, y: its middle within s across of the model's middle; "circle",
    (x, z, r), y: within r of (x, z); "all", None, y), over y taken out, crossing it clipped along it (its part under it
    kept). Fractions of the height. Returns (points, faces, taken out, clipped)."""
    P = (V["pos"].astype(float) - middle) / H
    tri = P[I]; cen = tri.mean(axis=1)
    ycut = np.full(len(I), np.inf); done = np.zeros(len(I), bool)
    for kind, where, yy in rules:
        if kind == "spires": m = spires(P, I, *where)
        elif kind == "square": m = np.maximum(np.abs(cen[:, 0]), np.abs(cen[:, 2])) < where
        elif kind == "circle": m = np.hypot(cen[:, 0] - where[0], cen[:, 2] - where[1]) < where[2]
        else: m = np.ones(len(I), bool)
        m &= ~done; ycut[m] = np.inf if yy is None else yy; done |= m
    Y = tri[:, :, 1]
    under = np.all(Y <= ycut[:, None] + 1e-9, axis=1)
    over = np.all(Y >= ycut[:, None] - 1e-9, axis=1) & ~under
    cross = ~under & ~over
    new_pts, extra = [], []
    for f in np.where(cross)[0]:
        sd = [ycut[f] - Y[f, k] for k in range(3)]       # (under the cut: >= 0, kept)
        out_ = []
        for k in range(3):
            wa, wb = np.eye(3)[k], np.eye(3)[(k + 1) % 3]
            if sd[k] >= 0: out_.append(wa)
            if (sd[k] >= 0) != (sd[(k + 1) % 3] >= 0):
                out_.append(wa + (wb - wa) * (sd[k] / (sd[k] - sd[(k + 1) % 3])))
        if len(out_) < 3: continue
        ids = []
        for w_ in out_:
            new_pts.append((I[f, 0], I[f, 1], I[f, 2], w_[0], w_[1], w_[2])); ids.append(len(V) + len(new_pts) - 1)
        for k in range(1, len(ids) - 1): extra.append((ids[0], ids[k], ids[k + 1]))
    V2 = carry(V, new_pts)
    I2 = np.concatenate([I[under], np.asarray(extra, np.int64).reshape(-1, 3)])
    return V2, I2, int(over.sum()), int(cross.sum())


def cut(name, p):
    src = os.path.join(UNCUT, name + ".dmesh"); dst = os.path.join(TOWERS, name + ".dmesh")
    if not os.path.exists(src):
        os.makedirs(UNCUT, exist_ok=True); shutil.copyfile(dst, src)
    mv, head, V, I, S = read(src)
    assert len(S) == 1, "%s: one submesh expected" % name
    P0 = V["pos"].astype(float)
    lo, hi = P0.min(axis=0), P0.max(axis=0); H = float(hi[1] - lo[1])
    P = (P0 - np.array([(lo[0] + hi[0]) * 0.5, lo[1], (lo[2] + hi[2]) * 0.5])) / H   # (fractions of its height)
    new_pts = []                                        # (new points: (a, b, c, weights) of a face's corners)
    keep, extra = np.ones(len(I), bool), []
    A, B, C = P[I[:, 0]], P[I[:, 1]], P[I[:, 2]]
    cen = (A + B + C) / 3.0
    nrm = np.cross(B - A, C - A); nl = np.linalg.norm(nrm, axis=1); nrm = nrm / np.maximum(nl[:, None], 1e-15)
    stats = {}

    def keep_side(f, sd):
        """Face f cut along a plane (sd: its corners' distances past it): its part past it kept (new points, faces)."""
        out_ = []
        for k in range(3):
            wa, wb = np.eye(3)[k], np.eye(3)[(k + 1) % 3]
            if sd[k] >= 0: out_.append(wa)
            if (sd[k] >= 0) != (sd[(k + 1) % 3] >= 0):
                out_.append(wa + (wb - wa) * (sd[k] / (sd[k] - sd[(k + 1) % 3])))
        if len(out_) < 3: return
        ids = []
        for w_ in out_:
            new_pts.append((I[f, 0], I[f, 1], I[f, 2], w_[0], w_[1], w_[2])); ids.append(len(V) + len(new_pts) - 1)
        for k in range(1, len(ids) - 1): extra.append((ids[0], ids[k], ids[k + 1]))

    for cu in p["cuts"]:
        ol = cu["outline"]; d1 = cu["depth"][1]
        u_lo, u_hi = min(q[0] for q in ol), max(q[0] for q in ol)
        y_lo, y_hi = min(q[1] for q in ol), max(q[1] for q in ol)
        lz = np.array([TI.lining_z(p, u) for u in cen[:, 0]]) - 0.003
        inb = (cen[:, 0] > u_lo - 0.01) & (cen[:, 0] < u_hi + 0.01) & (cen[:, 1] > y_lo - 0.01) & (cen[:, 1] < y_hi + 0.01)
        gone = 0; clipped = 0
        if cu["kind"] in ("leaf", "window"):
            for f in np.where(keep & inb & (cen[:, 2] >= lz) & (cen[:, 2] <= d1))[0]:
                # (in it, its jambs left; and at its edge, what faces out as the leaf does: its rim, not a jamb)
                if (TI.inside_outline(cen[f, 0], cen[f, 1], ol, -0.0005) or
                        (abs(nrm[f, 2]) > 0.5 and TI.inside_outline(cen[f, 0], cen[f, 1], ol, TI.EXPAND))):
                    keep[f] = False; gone += 1
        else:
            d0 = cu["depth"][0]
            for f in np.where(keep & inb & (cen[:, 2] >= lz) & (cen[:, 2] <= d1))[0]:
                c_ = cen[f]
                if c_[2] < d0:                           # (behind the wall: anything in it goes)
                    if TI.inside_outline(c_[0], c_[1], ol): keep[f] = False; gone += 1
                    continue
                if abs(nrm[f, 2]) <= 0.25:               # (edge-on to the wall: a jamb in it goes, a deck at its foot stays)
                    if abs(nrm[f, 1]) > 0.9 and c_[1] < y_lo + 0.008: continue
                    us_ = [P[I[f, k]][0] for k in range(3)]; ys_ = [P[I[f, k]][1] for k in range(3)]
                    if min(us_) > u_lo and max(us_) < u_hi and min(ys_) < y_hi - 1e-6 < max(ys_):
                        # (one hanging into the way from over it: cut along the way's top, what is over it left; 2026-11-28,
                        # the frost tower's mullion hung 1.65 m over its top floor, its middle over the way, and stopped her)
                        keep[f] = False; clipped += 1
                        keep_side(f, [y - y_hi for y in ys_])
                        continue
                    if TI.inside_outline(c_[0], c_[1], ol, -0.0005): keep[f] = False; gone += 1
                    continue
                corners = [P[I[f, k]] for k in range(3)]
                if (max(q[0] for q in corners) <= u_lo or min(q[0] for q in corners) >= u_hi or
                        max(q[1] for q in corners) <= y_lo or min(q[1] for q in corners) >= y_hi): continue
                ins = [TI.inside_outline(q[0], q[1], ol, 1e-7) for q in corners]
                if all(ins): keep[f] = False; gone += 1; continue
                # clipped: its pieces outside the outline (u, y, then its own weights of its three corners)
                poly = [np.array([q[0], q[1], *(np.eye(3)[k])]) for k, q in enumerate(corners)]
                pieces = TI.outside(poly, ol)
                if len(pieces) == 1 and len(pieces[0]) == 3 and TI._area(pieces[0]) >= 0.999 * TI._area(poly):
                    continue                             # (wholly outside it)
                keep[f] = False; clipped += 1
                tri_area = TI._area(poly)
                for pc in pieces:
                    if TI._area(pc) < 1e-10 * max(tri_area, 1e-12) + 1e-16: continue
                    ids = []
                    for q in pc:
                        new_pts.append((I[f, 0], I[f, 1], I[f, 2], q[2], q[3], q[4])); ids.append(len(V) + len(new_pts) - 1)
                    for k in range(1, len(ids) - 1): extra.append((ids[0], ids[k], ids[k + 1]))
        stats[cu["name"] + ("" if cu["name"] != "slit" else str(len([k for k in stats if k.startswith("slit")])))] = (gone, clipped)
    # the shaft: every face inside it from the floor to the ceiling (an open top's: to its lining's top)
    cx, cz = p["middle"]
    op = p.get("open")
    top_ = (op["wall"] or p["top"]) if op else p["ceiling"]
    r = np.hypot(cen[:, 0] - cx, cen[:, 2] - cz)
    shaft = keep & (r < p["R"] - 0.0005) & (cen[:, 1] > p["floor"] - 0.002) & (cen[:, 1] < top_ + 0.002)
    keep &= ~shaft
    # and every face reaching into it from outside (its middle outside, some of it in: the model's own floors and its
    # windows' reveals crossing the lining; 2026-11-28, the frost tower's floors showed in its shaft as blue shards, 0.77 m
    # in): clipped along the plane touching the shaft where the face comes nearest its middle (all that is left of it lies
    # outside the lining); one over the middle itself taken out
    Y = P[I][:, :, 1]
    band = keep & (Y.max(axis=1) > p["floor"] - 0.002) & (Y.min(axis=1) < top_ + 0.002)
    crossed = 0
    for f in np.where(band)[0]:
        q2 = [np.array([P[I[f, k]][0] - cx, P[I[f, k]][2] - cz]) for k in range(3)]
        best, near = None, None                          # (its nearest point to the middle, across: corners and edges)
        for k in range(3):
            a_, b_ = q2[k], q2[(k + 1) % 3]; e_ = b_ - a_
            s_ = float(np.clip(-(a_ @ e_) / max(e_ @ e_, 1e-18), 0.0, 1.0)); c_ = a_ + e_ * s_
            if best is None or c_ @ c_ < best: best, near = float(c_ @ c_), c_
        e1, e2 = q2[1] - q2[0], q2[2] - q2[0]; den = e1[0] * e2[1] - e1[1] * e2[0]
        if abs(den) > 1e-18:                             # (the middle under the face, seen from over it)
            l1 = (-q2[0][0] * e2[1] + q2[0][1] * e2[0]) / den; l2 = (-e1[0] * q2[0][1] + e1[1] * q2[0][0]) / den
            if l1 >= 0 and l2 >= 0 and l1 + l2 <= 1: best = 0.0
        if best >= (p["R"] - 0.0005) ** 2: continue
        keep[f] = False; crossed += 1
        if best < 1e-12: continue
        d_ = near / math.sqrt(best)
        keep_side(f, [float(q @ d_) - p["R"] for q in q2])   # (beyond the plane: kept)
    stats["into the shaft"] = (0, crossed)
    # the new points: their corners' weights of everything a point carries
    n_new = len(new_pts)
    V = carry(V, new_pts)
    I2 = np.concatenate([I[keep], np.asarray(extra, np.int64).reshape(-1, 3)])
    if op:                                              # (its top open: last, on the mesh as the cuts leave it)
        n0 = len(V)
        V, I2, gone_, clipped_ = open_top(V, I2, op["cut"], np.array([(lo[0] + hi[0]) * 0.5, lo[1], (lo[2] + hi[2]) * 0.5]), H)
        stats["open top"] = (gone_, clipped_); n_new += len(V) - n0
    S[0][0], S[0][1] = 0, int(I2.size)
    write(dst, mv, head, V, I2, S)
    print("%s: %d faces -> %d (%s; the shaft %d), %d points new" % (
        name, len(I), len(I2), ", ".join("%s %d out %d clipped" % (k, g, c) for k, (g, c) in stats.items()), int(shaft.sum()), n_new))


for name_, plan_ in TI.PLAN.items():
    cut(name_, plan_)
