"""The horses' stables' concept pictures from Meshy (text-to-image, 9 credits each; key from MESHY_API_KEY).

The owner, 2026-11-27: "for round path startings we will need stable where we take and deliver horses, ofcourse frozen
and fire stables must be fire and icy buildings, you can use 500meshy credits"; asked, a stable at both ends of every
ring round the mountain (six: two of each kind). Three kinds: the Caucasian horse's on the first ring, the fire horse's
on the second, the frost horse's on the third. Two pictures of each, to choose from.

Usage:  python make_concepts.py [name ...]     (none: all three; a picture already in out/ is not asked again)
Writes req/<name>_concept_<n>.json and out/<name>_concept_<n>/ (task.json and the picture).
"""
import json, pathlib, subprocess, sys

HERE = pathlib.Path(__file__).resolve().parent
CLIENT = HERE.parent.parent / "tools" / "meshy.py"
STYLE = ("Single game building, a horse stable with no horses and no people in it, on a plain light gray background, "
         "stylized high-quality dark fantasy action game style, the whole building visible from end to end, three-quarter "
         "view from its front left at eye level, its open front with the stalls under the roof clearly seen, a low stone "
         "plinth under it as its floor, clear readable silhouette, no text, no ground beyond its plinth, no shadow.")
STABLES = {
    "caucasian": "A mountain horse stable of old Georgia in the Caucasus: a long low building of rough grey dry-laid stone "
                 "walls, a pitched roof of dark weathered wooden shingles on heavy carved timber beams, an open front of "
                 "thick wooden posts with three stalls behind low wooden half-doors, a hay rack and a carved wooden "
                 "hitching rail along its front, a stone water trough, saddles and red woven saddle blankets on the rail.",
    "fire":      "A stable of fire from Georgian legend, forged by the fire of Amirani: a long low stable built of black "
                 "volcanic basalt blocks with glowing orange lava seams between them, a roof of dark blackened iron plates "
                 "with flames rising along its ridge, an open front of black iron posts with three stalls, iron braziers "
                 "burning with bright flames at its front corners, a hitching rail of dark iron, embers on its plinth.",
    "frost":     "A stable of ice of the high snowy Caucasus: a long low stable built of translucent pale blue ice blocks and "
                 "frosted dark timber, a pitched roof heavy with snow and long icicles hanging from its eaves, an open front "
                 "of frozen posts with three stalls, frost crystals growing on its corners, a hitching rail of ice, a "
                 "frozen water trough, cold blue light glowing inside the ice.",
}
VARIANTS = 2

names = sys.argv[1:] or list(STABLES)
for name in names:
    for n in range(1, VARIANTS + 1):
        out = HERE / "out" / f"{name}_concept_{n}"
        if (out / "task.json").exists():
            print("HAVE", name, n); continue
        req = HERE / "req" / f"{name}_concept_{n}.json"
        req.parent.mkdir(parents=True, exist_ok=True)
        req.write_text(json.dumps({"ai_model": "gpt-image-2", "prompt": STABLES[name] + " " + STYLE}, indent=1), encoding="utf-8")
        made = subprocess.run([sys.executable, "-I", str(CLIENT), "create", "v1/text-to-image", str(req), f"stable_{name}_concept_{n}"],
                              capture_output=True, text=True)
        if made.returncode != 0:
            print("FAILED", name, n, made.stdout[-300:], made.stderr[-300:]); continue
        task = made.stdout.strip().splitlines()[-1]
        waited = subprocess.run([sys.executable, "-I", str(CLIENT), "wait", "v1/text-to-image", task, str(out)], capture_output=True, text=True)
        print(name, n, [l for l in waited.stdout.splitlines() if l.startswith(("STATUS", "BALANCE"))], flush=True)
