# Generates the art of her soul bar (2026-11-29): one straight-alpha picture and the C++ table of its parts.
#
#   game/assets/ui/Hud/SoulHud.png   the flowing fills of the three elements and their three marks
#   game/src/SoulHudAtlas.h          their rectangles (generated; do not edit by hand)
#
# The owner: "instead of number counting souls i want her to have a loading bar where souls are filling the windy effect
# soul bar, then fire and icy as it needs". The fills are grey (white where they are brightest) so that the HUD tints
# them with the colours of the souls she gathers (NyxaraSouls::Colours): each element has a body (opaque, drawn tinted by
# its body colour) and over it its light (see-through, drawn tinted by its hottest colour and moving faster), and each
# repeats along its length, so that the HUD scrolls them (NyxaraHud.cpp). The marks are white with a soft black shadow.
# Everything is drawn here from noise and shapes: no outside images.
#
# Usage: python art/ui/build_soul_hud.py [--sheet X]   (numpy, Pillow; X: a look at it on dark, for review)
import math
import os
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFilter

REPO = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
OUT_PNG = os.path.join(REPO, "game", "assets", "ui", "Hud", "SoulHud.png")
OUT_H = os.path.join(REPO, "game", "src", "SoulHudAtlas.h")
W, H = 1024, 512
STRIP = 48        # a fill's height
MARK = 128        # a mark's size
SS = 4            # supersampling of the marks


def smooth(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def noise(h, w, py, px, seed):
    """value noise, py by px cells over h by w texels, repeating across (x) and down (y)"""
    g = np.random.default_rng(seed).random((py, px)).astype(np.float32)
    ys = np.arange(h, dtype=np.float32) * py / h
    xs = np.arange(w, dtype=np.float32) * px / w
    y0 = np.floor(ys).astype(int); x0 = np.floor(xs).astype(int)
    fy = ys - y0; fx = xs - x0
    fy = fy * fy * (3 - 2 * fy); fx = fx * fx * (3 - 2 * fx)
    y1 = (y0 + 1) % py; x1 = (x0 + 1) % px; y0 %= py; x0 %= px
    top = g[np.ix_(y0, x0)] * (1 - fx)[None, :] + g[np.ix_(y0, x1)] * fx[None, :]
    bot = g[np.ix_(y1, x0)] * (1 - fx)[None, :] + g[np.ix_(y1, x1)] * fx[None, :]
    return top * (1 - fy)[:, None] + bot * fy[:, None]


def fbm(h, w, py, px, seed, octaves=4, gain=.5):
    total = np.zeros((h, w), np.float32); amp = 1.; norm = 0.
    for o in range(octaves):
        total += amp * noise(h, w, py * 2 ** o, px * 2 ** o, seed + 101 * o)
        norm += amp; amp *= gain
    return total / norm


Y = (np.arange(STRIP, dtype=np.float32) + .5)[:, None] / STRIP   # 0 at the top of a fill, 1 at its foot
X = (np.arange(W, dtype=np.float32) + .5)[None, :] / W
ROUND = 1 - .38 * (2 * Y - 1) ** 2                              # (a fill is lit as a rounded tube: brightest a little over its middle)
TOP = np.exp(-((Y - .2) / .1) ** 2) * .35                      # (and a sheen along its top)


def wind():
    """long streaks of air going along it, and fine bright threads over them"""
    n = fbm(STRIP, W, 3, 6, 11)
    streaks = fbm(STRIP, W, 12, 3, 12)
    body = (.42 + .38 * smooth(.25, .8, streaks) + .2 * n) * ROUND + TOP
    threads = fbm(STRIP, W, 18, 4, 13)
    gust = fbm(STRIP, W, 2, 5, 14)
    light = smooth(.62, .8, threads) * smooth(.35, .7, gust)
    return np.clip(body, 0, 1), np.clip(light, 0, 1)


def fire():
    """flame going up from its foot, torn by its own heat, and bright tongues over it"""
    warp = fbm(STRIP, W, 3, 12, 21)
    n = fbm(STRIP, W, 3, 16, 22)
    rise = smooth(-.1, 1.05, Y + (warp - .5) * .6)            # (brightest at its foot)
    body = (.3 + .55 * rise * (.6 + .4 * n) + .15 * n) * ROUND + TOP * .6
    tongues = fbm(STRIP, W, 2, 26, 23)
    edge = .3 + .55 * (1 - Y)                                  # (a tongue narrows as it goes up: fewer of it is over this the higher)
    light = smooth(edge, edge + .16, tongues + (n - .5) * .2) * smooth(-.05, .35, Y)
    return np.clip(body, 0, 1), np.clip(light, 0, 1)


def ice():
    """facets of ice, each lit its own way, with bright edges between them, and glints over it"""
    rng = np.random.default_rng(31)
    k = 26
    px = rng.random(k).astype(np.float32); py = rng.random(k).astype(np.float32)
    xs = X * W / STRIP; ys = Y            # (the strip's own aspect: cells are round, not long)
    span = W / STRIP
    d1 = np.full((STRIP, W), 9., np.float32); d2 = np.full((STRIP, W), 9., np.float32); owner = np.zeros((STRIP, W), np.int32)
    for i in range(k):
        cx = px[i] * span
        for shift in (-span, 0, span):    # (repeating along it)
            for yshift in (-1, 0, 1):
                d = np.hypot(xs - (cx + shift), ys - (py[i] + yshift))
                closer = d < d1
                d2 = np.where(closer, d1, np.minimum(d2, d))
                owner = np.where(closer, i, owner)
                d1 = np.where(closer, d, d1)
    shade = (.45 + .5 * rng.random(k).astype(np.float32))[owner]
    edge = smooth(.07, .0, d2 - d1)
    body = (shade * .75 + .25 * fbm(STRIP, W, 2, 12, 32)) * ROUND + TOP + edge * .3
    glints = smooth(.8, .92, fbm(STRIP, W, 6, 40, 33)) * .9 + edge * .55
    return np.clip(body, 0, 1), np.clip(glints, 0, 1)


def mark(draw_fn):
    """a white mark with a soft black shadow (the HUD tints it)"""
    n = MARK * SS
    img = Image.new("L", (n, n), 0)
    draw_fn(ImageDraw.Draw(img), n)
    shape = np.asarray(img.resize((MARK, MARK), Image.LANCZOS), np.float32) / 255
    sh = Image.fromarray((shape * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(MARK / 26))
    sh = np.roll(np.asarray(sh, np.float32) / 255, 2, axis=0)
    a = np.clip(shape + sh * .7 * (1 - shape), 0, 1)
    rgb = np.where(a > 1e-4, shape / np.maximum(a, 1e-4), 0)
    return np.clip(rgb, 0, 1), a


def stroke(d, s, pts, wd):
    """a line of round dots along the points, so that its joins and ends are round"""
    r = wd * .5
    for (x0, y0), (x1, y1) in zip(pts, pts[1:]):
        steps = max(1, int(math.hypot(x1 - x0, y1 - y0) / .5))
        for i in range(steps + 1):
            x = x0 + (x1 - x0) * i / steps; y = y0 + (y1 - y0) * i / steps
            d.ellipse([(x - r) * s, (y - r) * s, (x + r) * s, (y + r) * s], fill=255)


def curl(start, cx, cy, r0, r1, a0, a1, steps=48):
    """a straight run to where a curl begins, then the curl: round (cx, cy) from angle a0 to a1, its radius r0 to r1"""
    pts = [start]
    for i in range(steps + 1):
        t = i / steps
        a = a0 + (a1 - a0) * t; r = r0 + (r1 - r0) * t
        pts.append((cx + math.cos(a) * r, cy + math.sin(a) * r))
    return pts


def mark_wind(d, n):
    """three gusts: the top one curling up and back, the bottom one down and back, the middle one straight"""
    s = n / 128
    stroke(d, s, curl((14, 46), 80, 33, 13, 5, math.pi / 2, math.pi / 2 - 1.55 * 2 * math.pi * .5 - math.pi * .55), 8.5)
    stroke(d, s, [(10, 66), (104, 66)], 8.5)
    stroke(d, s, curl((24, 86), 86, 99, 13, 5, -math.pi / 2, -math.pi / 2 + 1.55 * math.pi + math.pi * .55), 8.5)


def bezier(p0, p1, p2, steps=40):
    return [((1 - t) ** 2 * p0[0] + 2 * (1 - t) * t * p1[0] + t * t * p2[0], (1 - t) ** 2 * p0[1] + 2 * (1 - t) * t * p1[1] + t * t * p2[1])
            for t in (i / steps for i in range(steps + 1))]


def mark_fire():
    def draw(d, n):
        """a flame: round at its foot, its tip leaning, a second tongue on its right; a hollow at its heart"""
        s = n / 128
        sc = lambda pts: [(x * s, y * s) for x, y in pts]
        d.ellipse([34 * s, 58 * s, 94 * s, 116 * s], fill=255)
        d.polygon(sc(bezier((35, 92), (28, 52), (58, 8)) + bezier((58, 8), (64, 40), (93, 92))), fill=255)
        d.polygon(sc(bezier((74, 70), (86, 50), (96, 30)) + bezier((96, 30), (104, 62), (90, 88))), fill=255)
        d.ellipse([51 * s, 82 * s, 77 * s, 108 * s], fill=0)
        d.polygon(sc(bezier((52, 96), (52, 74), (62, 56)) + bezier((62, 56), (68, 76), (76, 96))), fill=0)
    return draw


def mark_ice(d, n):
    """a six-armed star of ice, each arm with a pair of branches"""
    s = n / 128
    c = 64
    for k in range(6):
        ang = k * math.pi / 3 - math.pi / 2
        ux, uy = math.cos(ang), math.sin(ang)
        d.line([(c * s, c * s), ((c + ux * 52) * s, (c + uy * 52) * s)], fill=255, width=int(8 * s))
        for t, length in ((26, 15), (40, 10)):
            bx, by = c + ux * t, c + uy * t
            for side in (-1, 1):
                a2 = ang + side * math.pi / 3
                d.line([(bx * s, by * s), ((bx + math.cos(a2) * length) * s, (by + math.sin(a2) * length) * s)], fill=255, width=int(6 * s))
        tx, ty = c + ux * 52, c + uy * 52
        d.ellipse([(tx - 4) * s, (ty - 4) * s, (tx + 4) * s, (ty + 4) * s], fill=255)
    d.regular_polygon(((c * s, c * s), 11 * s), 6, fill=255)


def main():
    rgb = np.zeros((H, W, 3), np.float32); alpha = np.zeros((H, W), np.float32)
    place = {}
    y = 0
    for name, make in (("Wind", wind), ("Fire", fire), ("Ice", ice)):
        body, light = make()
        rgb[y:y + STRIP] = body[..., None]; alpha[y:y + STRIP] = 1
        place[name + "Body"] = (0, y, W, STRIP)
        y += STRIP
        rgb[y:y + STRIP] = 1; alpha[y:y + STRIP] = light
        place[name + "Light"] = (0, y, W, STRIP)
        y += STRIP
    x = 0
    for name, draw in (("MarkWind", mark_wind), ("MarkFire", mark_fire()), ("MarkIce", mark_ice)):
        m_rgb, m_a = mark(draw)
        rgb[y:y + MARK, x:x + MARK] = m_rgb[..., None]; alpha[y:y + MARK, x:x + MARK] = m_a
        place[name] = (x, y, MARK, MARK)
        x += MARK + 8
    # straight alpha: colour carried into the empty texels round the marks (mips and filtering pull no black into them)
    out = np.dstack([np.clip(rgb, 0, 1), np.clip(alpha, 0, 1)])
    os.makedirs(os.path.dirname(OUT_PNG), exist_ok=True)
    Image.fromarray((out * 255 + .5).astype(np.uint8), "RGBA").save(OUT_PNG, optimize=True)

    lines = [
        "#pragma once", "",
        "// Generated by art/ui/build_soul_hud.py. Do not edit: change the script and run it again.",
        "// Parts of assets/ui/Hud/SoulHud.png, in texels: the three elements' fills (Body opaque and grey, Light see-through and",
        "// white; each repeats along its length) and their marks (white, a soft black shadow).", "",
        "namespace CaucasianEagle::SoulHudArt", "{",
        "    struct Part { float X, Y, W, H; };",
        '    inline constexpr const char* Path = "assets/ui/Hud/SoulHud.png";',
        f"    inline constexpr float Width = {W}.f, Height = {H}.f;", ""]
    for name, p in place.items():
        lines.append(f"    inline constexpr Part {name}{{{p[0]}, {p[1]}, {p[2]}, {p[3]}}};")
    lines += ["}", ""]
    with open(OUT_H, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines))
    print(f"SoulHud.png {W}x{H}: {len(place)} parts, lowest ends at {y + MARK}")

    if "--sheet" in sys.argv:
        path = sys.argv[sys.argv.index("--sheet") + 1]
        im = Image.fromarray((out * 255 + .5).astype(np.uint8), "RGBA")
        bg = Image.new("RGBA", im.size, (24, 30, 38, 255)); bg.alpha_composite(im)
        bg.convert("RGB").save(path)


if __name__ == "__main__":
    main()
