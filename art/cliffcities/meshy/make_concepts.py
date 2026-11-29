"""The cliff cities' buildings' concept pictures from Meshy (text-to-image, 9 credits each; key from MESHY_API_KEY).

The owner, 2026-11-27, of the rings' towers: "i like those towers very much, same material and alongside the mountain
continue some paths and buildings on some places , make some city vibe places", "on mountain side , cut mountain and
create a city vibe"; asked, one big city on each ring, 15 to 25 buildings climbing the cliff. So each ring's city is
built of its towers' materials: the first ring's of grey dry-laid stone with dark timber and slate (the old towns of
the high Caucasus valleys), the second's of black basalt with lava in its seams and dark iron, the third's of ice in
frosted timber. Three buildings for each: a tall town house, a wide house of two storeys, the city's great hall. Two
pictures of each, to choose from. Original designs.

Usage:  python make_concepts.py [name ...]     (none: all nine; a picture already in out/ is not asked again)
Writes req/<name>_concept_<n>.json and out/<name>_concept_<n>/ (task.json and the picture).
"""
import json, pathlib, subprocess, sys

HERE = pathlib.Path(__file__).resolve().parent
CLIENT = HERE.parent.parent / "tools" / "meshy.py"
STYLE = ("Single game building, one building standing alone, no people, on a plain light gray background, stylized "
         "high-quality dark fantasy action game style, the whole building visible from its foot to the top of its roof, "
         "three-quarter view from its front left at eye level, a low stone plinth under it as its floor, its back wall "
         "plain, clear readable silhouette, no text, no ground beyond its plinth, no shadow, no cliff, no other buildings.")
STONE = "of an old mountain city of the high Caucasus of Georgia"
FIRE = "of a city forged by the fire of Amirani from Georgian legend"
FROST = "of a frozen city of the high snowy Caucasus"
BUILDINGS = {
    "stone_house": f"A tall narrow town house {STONE}: three storeys of rough grey dry-laid stone, small arched windows "
                   "with dark timber shutters, a carved dark timber balcony on timber brackets across its second storey, "
                   "a low pitched roof of grey slate slabs with a short stone chimney, a small arched wooden door at its "
                   "foot, lichen on its lower stones.",
    "stone_row":   f"A wide house of two storeys {STONE}: rough grey dry-laid stone, a row of three round arches at its "
                   "ground floor opening onto a shaded porch, an open gallery of dark timber with carved railings along its "
                   "upper floor, small windows, a low pitched roof of grey slate slabs.",
    "stone_hall":  f"The great hall {STONE}: a broad hall of dressed grey stone blocks, a tall arched portal in a carved "
                   "stone frame of interlaced knots with a heavy dark wooden door, two narrow arched windows each side of "
                   "it, a steep pitched roof of grey slate slabs, a short square stone tower rising from one corner with a "
                   "slate roof.",
    "fire_house":  f"A tall narrow town house {FIRE}: three storeys of black volcanic basalt blocks with glowing orange "
                   "lava seams between them, bands of dark iron round it, narrow windows glowing orange from within, a small "
                   "balcony of dark iron, a pitched roof of black iron plates with an iron chimney, a heavy iron door at "
                   "its foot, embers on its plinth.",
    "fire_row":    f"A wide forge house of two storeys {FIRE}: black volcanic basalt blocks with glowing orange lava seams, "
                   "a great round-arched forge opening at its ground floor glowing with fire inside, an awning of dark iron "
                   "plates over it, a row of narrow windows glowing orange above, a low roof of black iron plates with two "
                   "iron chimneys, an iron brazier with flames at one corner.",
    "fire_hall":   f"The great hall {FIRE}: a broad hall of black volcanic basalt blocks with glowing orange lava seams, a "
                   "tall pointed portal of dark iron between two great iron braziers with bright flames, a row of tall "
                   "narrow windows glowing orange, buttresses of basalt bound with iron bands, a steep roof of black iron "
                   "plates with a crown of iron spikes along its ridge.",
    "frost_house": f"A tall narrow town house {FROST}: three storeys of translucent pale blue ice blocks bound with "
                   "frosted dark timber beams, small windows with cold blue light glowing inside, a timber balcony hung "
                   "with long icicles, a steep pitched roof heavy with snow, icicles hanging from its eaves, a small door "
                   "of frozen timber at its foot.",
    "frost_row":   f"A wide house of two storeys {FROST}: walls of translucent pale blue ice blocks in a frame of frosted "
                   "dark timber, an open timber gallery along its upper floor hung with icicles, two doors of frozen timber "
                   "below, small windows with cold blue light inside, a steep pitched roof heavy with snow, frost crystals "
                   "growing on its corners.",
    "frost_hall":  f"The great hall {FROST}: a broad hall of translucent pale blue ice blocks in a frame of massive "
                   "frosted dark timber, a tall pointed timber portal hung with icicles, tall narrow windows glowing with "
                   "cold blue light, a steep double roof heavy with snow, frost crystals growing on its corners and along "
                   "its ridge.",
}
VARIANTS = 2

names = sys.argv[1:] or list(BUILDINGS)
for name in names:
    for n in range(1, VARIANTS + 1):
        out = HERE / "out" / f"{name}_concept_{n}"
        if (out / "task.json").exists():
            print("HAVE", name, n); continue
        req = HERE / "req" / f"{name}_concept_{n}.json"
        req.parent.mkdir(parents=True, exist_ok=True)
        req.write_text(json.dumps({"ai_model": "gpt-image-2", "prompt": BUILDINGS[name] + " " + STYLE}, indent=1), encoding="utf-8")
        made = subprocess.run([sys.executable, "-I", str(CLIENT), "create", "v1/text-to-image", str(req), f"city_{name}_concept_{n}"],
                              capture_output=True, text=True)
        if made.returncode != 0:
            print("FAILED", name, n, made.stdout[-300:], made.stderr[-300:]); continue
        task = made.stdout.strip().splitlines()[-1]
        waited = subprocess.run([sys.executable, "-I", str(CLIENT), "wait", "v1/text-to-image", task, str(out)], capture_output=True, text=True)
        print(name, n, [l for l in waited.stdout.splitlines() if l.startswith(("STATUS", "BALANCE"))], flush=True)
