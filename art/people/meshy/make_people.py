"""The cliff cities' people from Meshy (key from MESHY_API_KEY): a concept picture (text-to-image, 9 credits), a model
(image-to-3d, 30), a skeleton (rigging, 5: with a walk and a run) and four of Meshy's animations (3 each), for each.

The owner, 2026-11-28: "in cities i want some NPCs , create at least 10-15 different 3D model of people, make sure
windy,icy and fire people has different look and let them walk/work/manage/handle the cities - you have 1000meshy
credits to spend on". Fifteen people, five of each city's people, each with a work of their own: the wind people of the
first ring's city (the City of the Winds, grey stone and weathered timber: highland folk in heavy wool and felt), the
fire people of the second's (the City of Fire, black basalt and lava: forge folk in black and dark red with ember
trims and bronze), the frost people of the third's (the City of Frost, ice: pale folk in white and pale blue furs with
ice ornaments). Original characters; the clothes of the high Caucasus (wool coats, felt cloaks, sheepskin hats).

Usage:  python make_people.py concepts [name ...]   a concept picture each (one already in out/ is not asked again)
        python make_people.py models [name ...]     a model each from its concept
        python make_people.py rigs [name ...]       a skeleton each, then its four animations (one file)
        python make_people.py balance
Writes req/<name>_<stage>.json and out/<name>_<stage>/ (task.json and the files). Never asks when the credits left would
fall under FLOOR (the owner's 1000 for the people, from 2046 on 2026-11-28).
"""
import json, pathlib, subprocess, sys

HERE = pathlib.Path(__file__).resolve().parent
CLIENT = HERE.parent.parent / "tools" / "meshy.py"
FLOOR = 1046
COST = {"concept": 9, "model": 30, "rig": 5, "anims": 12}
STYLE = ("Single full-body game character, one person standing alone, front view facing the viewer, standing straight in a "
         "relaxed A-pose with the arms held slightly away from the body and the legs slightly apart, the whole figure "
         "visible from the top of the head to the feet, on a plain light gray background, even soft studio light, no "
         "shadow, stylized high-quality dark fantasy action game style with realistic proportions, clear readable "
         "silhouette, no text, no other people, no ground, no scenery.")
WIND = ("of the wind-swept mountain city of the high Caucasus of Georgia, dressed against the wind in heavy wool and felt "
        "in slate grey, indigo and oatmeal with rust-red accents")
FIRE = ("of the city of fire forged by the fire of Amirani from Georgian legend, forge folk dressed in black and dark red "
        "with glowing ember-orange trims and bronze ornaments, soot on their skin")
FROST = ("of the frozen city of the high snowy Caucasus, a person of the ice people with pale skin and silver-white hair, "
         "frost on the clothes, white and pale blue furs embroidered with icy blue patterns, bone and ice-crystal ornaments")
# name: (height in metres, its picture's words, Meshy's animations: action ids from GET v1/animations/library, 2026-11-28:
# 0 Idle, 1 Walking Woman, 11/12 Idle 1/2, 41 Formal Bow, 42 Gentlemans Bow, 56 Stand and Chat, 121 Thoughtful Walk,
# 128 Heavy Hammer Swing, 237 Charged Axe Chop, 243/245/247/250 Idle 3/5/7/10, 261 Push and Walk Forward, 262 Crouch and
# Push Forward, 274 Female Crouch Pick Up Place Side, 276 Male Bend Over Pick Up, 278 Female Stand Pick Fruit Basket,
# 281 Female Bend Over Pick Up Inspect, 283 Pull Radish, 309/310 Talk with Left Hand on Hip/Raised, 311 Stand Talking
# Angry, 313 Talk with Hands Open, 314 Talk with Right Hand Open, 331 Sumo High Pull, 335 Axe Breathe and Look Around,
# 336/338 Long/Short Breathe and Look Around, 337 Torch Look Around, 341 Walk Slowly and Look Around, 365 Kneel on One
# Knee and Stand, 551 Carry Heavy Object Walk. The rig adds a walk and a run of its own. Long things held upright
# (spears, staffs) are not asked for: an automatic rig skins them to the legs; weapons sheathed, tools short.)
PEOPLE = {
    "wind_mason": (1.78, f"A stonemason {WIND}: a broad-shouldered man in his forties with a short dark beard and a felt "
                   "skullcap, a grey wool shirt with rolled sleeves under a thick leather apron, a rust-red sash, wool "
                   "trousers tucked into leather boots, a short stone hammer held in his right hand, its head pointing "
                   "outward away from his body.", [128, 276, 0, 338]),
    "wind_water": (1.66, f"A young woman who carries water {WIND}: long dark braided hair under a grey wool headscarf, an "
                   "ankle-length indigo wool dress with a rust-red embroidered belt, a short oatmeal felt vest, a tall "
                   "copper water jug carried on her back with leather straps, her hands empty.", [1, 278, 56, 11]),
    "wind_elder": (1.80, f"The city's headman {WIND}: a tall old man with a long white beard and a tall grey sheepskin "
                   "hat, a long indigo wool coat to the knees with rows of silver cartridge holders across the chest, a "
                   "silver-studded belt with a dagger, high leather boots, his hands empty.", [121, 313, 42, 243]),
    "wind_guard": (1.80, f"A watchman of the city {WIND}: a young man with a stern face and a dark moustache, a heavy black "
                   "felt cloak with broad square shoulders over a grey wool coat, a round black felt hat, a round wooden "
                   "shield with an iron rim on his back, a sheathed curved sabre at his left hip, his hands "
                   "empty.", [341, 338, 336, 0]),
    "wind_trader": (1.64, f"A wool trader {WIND}: a middle-aged woman with a weathered face, a long rust-red wool dress, a "
                    "large grey wool shawl wrapped over her head and shoulders, a woven belt with tassels, a small leather "
                    "pouch at her belt, her hands empty and open.", [1, 309, 314, 281]),
    "fire_smith": (1.85, f"A master blacksmith {FIRE}: a huge bald man with a thick braided black beard, bare muscular arms "
                   "with glowing ember-orange tattoos, a heavy scorched leather apron over a dark red tunic, bronze armlets, "
                   "heavy boots, a big forge hammer held in his right hand, its head pointing outward away from his body.",
                   [128, 331, 245, 338]),
    "fire_porter": (1.74, f"A coal porter {FIRE}: a lean wiry man with soot-blackened arms and face, a dark red headband, a "
                    "sleeveless black tunic and baggy dark trousers tied at the ankles, a wicker basket full of glowing "
                    "black coal strapped high on his back, his hands empty.", [551, 276, 262, 0]),
    "fire_mistress": (1.76, f"The forge mistress who runs the forges {FIRE}: a tall woman with a stern face and black hair "
                      "in a high tight bun pierced by bronze pins, a long black coat with ember-orange lining and bronze "
                      "buttons over a dark red dress, a bronze collar with a glowing red stone, black leather gloves, her "
                      "hands empty.", [310, 311, 121, 247]),
    "fire_guard": (1.82, f"A guard of the forges {FIRE}: a man in blackened bronze scale armour with thin glowing orange "
                   "lines between the scales, a bronze helmet with a crest of red horsehair, a dark red cloak, bronze "
                   "greaves, a short bronze sword sheathed at his left hip, his hands empty.", [341, 337, 336, 0]),
    "fire_smelter": (1.68, f"A foundry worker {FIRE}: a strong young woman with her hair bound in a red scarf, a red "
                     "leather tunic with rolled sleeves, a thick scorched leather apron and long leather gauntlets, dark "
                     "trousers and boots, iron tongs hanging at her belt, her hands empty.", [1, 261, 274, 11]),
    "frost_carver": (1.80, f"An ice carver {FROST}: a broad man with a frost-rimed white beard, a white fur coat belted with "
                     "a pale blue sash, fur-lined boots, thick mittens tucked in his belt, an ice pick held in his right "
                     "hand, its head pointing outward away from his body.", [237, 365, 0, 336]),
    "frost_trader": (1.66, f"A fur trader {FROST}: a young woman with long silver-white braids, a long pale blue coat with a "
                     "white fur hood thrown back, rows of icy blue embroidery, a bundle of white furs strapped on her "
                     "back, her hands empty.", [1, 314, 278, 41]),
    "frost_keeper": (1.82, f"The keeper of the frozen city {FROST}: a tall old man with long silver-white hair and beard, a "
                     "long white coat to the ground embroidered with icy blue patterns, a high collar of white fur, a crown "
                     "of clear ice crystals, his hands empty.", [121, 313, 42, 250]),
    "frost_guard": (1.82, f"A guard of the frozen city {FROST}: a man in white lacquered armour plates over grey fur, a "
                    "white helmet with two curved horns rimmed with frost, a pale blue cloak, an axe with a "
                    "crystal-clear ice blade hanging at his left hip, his hands empty.", [341, 335, 338, 0]),
    "frost_hauler": (1.70, f"An ice hauler {FROST}: a strong young woman in a padded grey-blue fur coat and a fur cap with "
                     "ear flaps, a coil of thick rope over her shoulder, leather straps across her chest, fur boots, her "
                     "hands empty.", [551, 262, 283, 12]),
}


def client(*args):
    r = subprocess.run([sys.executable, "-I", str(CLIENT), *args], capture_output=True, text=True)
    return r.returncode, r.stdout, r.stderr


def balance():
    code, out, err = client("balance")
    if code != 0: raise SystemExit("balance failed: " + (out + err)[-300:])
    return int(json.loads(out.strip().splitlines()[-1])["balance"])


def task_of(name, stage):
    f = HERE / "out" / f"{name}_{stage}" / "task.json"
    return json.loads(f.read_text(encoding="utf-8")) if f.exists() else None


def run(name, stage, resource, body):
    out = HERE / "out" / f"{name}_{stage}"
    if (out / "task.json").exists():
        print("HAVE", name, stage); return task_of(name, stage)
    left = balance()
    if left - COST[stage] < FLOOR:
        raise SystemExit(f"STOP: {left} credits left, {name} {stage} costs {COST[stage]}: under the floor {FLOOR}")
    req = HERE / "req" / f"{name}_{stage}.json"
    req.parent.mkdir(parents=True, exist_ok=True)
    req.write_text(json.dumps(body, indent=1), encoding="utf-8")
    code, made, err = client("create", resource, str(req), f"people_{name}_{stage}")
    if code != 0:
        print("FAILED", name, stage, (made + err)[-400:]); return None
    task = made.strip().splitlines()[-1]
    code, waited, err = client("wait", resource, task, str(out))
    print(name, stage, [l for l in waited.splitlines() if l.startswith(("STATUS", "BALANCE"))], flush=True)
    return task_of(name, stage)


def main():
    stage = sys.argv[1]
    names = sys.argv[2:] or list(PEOPLE)
    if stage == "balance":
        print(balance(), "credits; the floor", FLOOR); return
    for name in names:
        height, words, actions = PEOPLE[name]
        if stage == "concepts":
            run(name, "concept", "v1/text-to-image", {"ai_model": "gpt-image-2", "prompt": words + " " + STYLE})
        elif stage == "models":
            c = task_of(name, "concept")
            urls = (c or {}).get("image_urls") or []
            if not urls: print("NO CONCEPT", name); continue
            run(name, "model", "v1/image-to-3d", {"image_url": urls[0], "ai_model": "latest", "should_texture": True,
                                                  "enable_pbr": True, "texture_resolution": "2k", "should_remesh": True,
                                                  "topology": "triangle", "target_polycount": 24000, "target_formats": ["glb"]})
        elif stage == "rigs":
            m = task_of(name, "model")
            if not m or m.get("status") != "SUCCEEDED": print("NO MODEL", name); continue
            r = run(name, "rig", "v1/rigging", {"input_task_id": m["id"], "height_meters": height})
            if not r or r.get("status") != "SUCCEEDED": print("NO RIG", name); continue
            run(name, "anims", "v1/animations", {"rig_task_id": r["id"], "action_ids": actions})   # (30 a second, Meshy's own)
        else:
            raise SystemExit("stages: concepts, models, rigs, balance")


if __name__ == "__main__":
    main()
