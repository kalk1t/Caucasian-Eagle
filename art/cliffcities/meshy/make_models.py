"""The cliff cities' nine buildings as 3D models from their chosen concept pictures (Meshy image-to-3d, 30 credits each;
key from MESHY_API_KEY).

Chosen 2026-11-27 of the two pictures of each (make_concepts.py; the sheet of all eighteen beside this folder as
art/cliffcities/concepts.jpg): the stone city's first house (its timber balcony, lichen at its foot), second wide house
(three arches under a timber gallery) and second hall (a carved round window over its portal, a slender tower behind);
the fire city's first house (lava in every seam, an iron balcony), first forge house and first hall (basalt buttresses
veined with fire); the frost city's first house, second wide house (its dark timber gallery) and first hall.

Usage:  python make_models.py [name ...]     (none: all nine; one already made is not asked again)
Writes req/<name>_3d.json, model_ids.txt and out/<name>_3d/ (task.json, the model and its maps), as the towers'
make_models.py does (art/towers/meshy).
"""
import json, pathlib, subprocess, sys

HERE = pathlib.Path(__file__).resolve().parent
CLIENT = HERE.parent.parent / "tools" / "meshy.py"
CHOSEN = {"stone_house": 1, "stone_row": 2, "stone_hall": 2,
          "fire_house": 1, "fire_row": 1, "fire_hall": 1,
          "frost_house": 1, "frost_row": 2, "frost_hall": 1}
POLYS = 30000   # (refined to each one's budget after: art/refine/refine_assets.py)

ids = {}
done = HERE / "model_ids.txt"
if done.exists():
    ids = dict(line.split() for line in done.read_text().splitlines() if line.strip())
wanted = sys.argv[1:] or list(CHOSEN)

for name in wanted:
    if name in ids:
        continue
    folder = HERE / "out" / f"{name}_concept_{CHOSEN[name]}"
    task = json.loads((folder / "task.json").read_text(encoding="utf-8"))
    if task.get("status") != "SUCCEEDED":
        print("NO CONCEPT", name); continue
    request = {
        "image_url": task["image_urls"][0],
        "ai_model": "latest",
        "should_texture": True,
        "enable_pbr": True,
        "texture_resolution": "2k",
        "should_remesh": True,
        "topology": "triangle",
        "target_polycount": POLYS,
        "target_formats": ["glb"],
    }
    path = HERE / "req" / f"{name}_3d.json"
    path.write_text(json.dumps(request, indent=1), encoding="utf-8")
    result = subprocess.run([sys.executable, "-I", str(CLIENT), "create", "v1/image-to-3d", str(path), f"city_{name}_3d"],
                            capture_output=True, text=True)
    if result.returncode != 0:
        print("FAILED", name, result.stdout[-300:], result.stderr[-300:]); continue
    ids[name] = result.stdout.strip().splitlines()[-1]
    done.write_text("".join(f"{k} {v}\n" for k, v in sorted(ids.items())))
    print("CREATED", name, flush=True)

for name, task_id in sorted(ids.items()):
    out = HERE / "out" / f"{name}_3d"
    if (out / "task.json").exists() or name not in wanted:
        continue
    result = subprocess.run([sys.executable, "-I", str(CLIENT), "wait", "v1/image-to-3d", task_id, str(out)], capture_output=True, text=True)
    print(name, [l for l in result.stdout.splitlines() if l.startswith(("STATUS", "BALANCE"))], flush=True)
