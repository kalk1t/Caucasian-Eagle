"""The rings' towers' concept pictures from Meshy (text-to-image, 9 credits each; key from MESHY_API_KEY).

The owner, 2026-11-27, of a short film of a way cut along a sheer cliff: "take this link as a reference and also take it
as a base and based on this reference create different styles of that way on round paths for all 3 round paths". In
it a tall stone tower stands against the rock beside the way. So each ring has its own towers by its way, standing
with their backs to its wall: the first ring's of grey stone (the old defensive towers of the high Caucasus valleys),
the second's of basalt veined with fire, the third's of ice. Two pictures of each, to choose from.

Usage:  python make_concepts.py [name ...]     (none: all three; a picture already in out/ is not asked again)
Writes req/<name>_concept_<n>.json and out/<name>_concept_<n>/ (task.json and the picture).
"""
import json, pathlib, subprocess, sys

HERE = pathlib.Path(__file__).resolve().parent
CLIENT = HERE.parent.parent / "tools" / "meshy.py"
STYLE = ("Single game building, one tall defensive tower standing alone, no people, on a plain light gray background, "
         "stylized high-quality dark fantasy action game style, the whole tower visible from its foot to the top of its "
         "roof, three-quarter view from its front left at eye level, a low stone plinth under it as its floor, clear "
         "readable silhouette, no text, no ground beyond its plinth, no shadow, no cliff, no other buildings.")
TOWERS = {
    "stone": "An old defensive tower of the high Caucasus mountains of Georgia: a tall slender square tower of rough "
             "grey dry-laid stone, five storeys, tapering a little toward its top, a few small arched windows and narrow "
             "slits, a projecting wooden gallery on dark timber brackets near its top, a low pitched roof of grey slate "
             "slabs, a small arched wooden door at its foot, lichen on its lower stones.",
    "fire":  "A watchtower of fire from Georgian legend, forged by the fire of Amirani: a tall slender square tower of "
             "black volcanic basalt blocks with glowing orange lava seams between them, bands of dark iron round it, "
             "narrow windows glowing orange from within, a crown of black iron at its top holding a great iron brazier "
             "with bright flames rising from it, a heavy iron door at its foot, embers on its plinth.",
    "frost": "A watchtower of ice of the high snowy Caucasus: a tall slender square tower of translucent pale blue ice "
             "blocks bound with frosted dark timber beams, a timber gallery near its top, a steep pitched roof heavy with "
             "snow, long icicles hanging from its eaves and its gallery, frost crystals growing on its corners, cold blue "
             "light glowing inside the ice, a small door of frozen timber at its foot.",
}
VARIANTS = 2

names = sys.argv[1:] or list(TOWERS)
for name in names:
    for n in range(1, VARIANTS + 1):
        out = HERE / "out" / f"{name}_concept_{n}"
        if (out / "task.json").exists():
            print("HAVE", name, n); continue
        req = HERE / "req" / f"{name}_concept_{n}.json"
        req.parent.mkdir(parents=True, exist_ok=True)
        req.write_text(json.dumps({"ai_model": "gpt-image-2", "prompt": TOWERS[name] + " " + STYLE}, indent=1), encoding="utf-8")
        made = subprocess.run([sys.executable, "-I", str(CLIENT), "create", "v1/text-to-image", str(req), f"tower_{name}_concept_{n}"],
                              capture_output=True, text=True)
        if made.returncode != 0:
            print("FAILED", name, n, made.stdout[-300:], made.stderr[-300:]); continue
        task = made.stdout.strip().splitlines()[-1]
        waited = subprocess.run([sys.executable, "-I", str(CLIENT), "wait", "v1/text-to-image", task, str(out)], capture_output=True, text=True)
        print(name, n, [l for l in waited.stdout.splitlines() if l.startswith(("STATUS", "BALANCE"))], flush=True)
