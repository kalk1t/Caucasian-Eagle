# 8. Data: assets and saved state

[← Index](TECHNICAL_DOCUMENTATION.md)

## 8.1 Game assets in git

Everything under `game/assets/` is ready-to-run output of the asset pipeline (77 files and about 183 MB in v0.1; 1,129 files and 1.77 GB in git at 0.5.5, with the Eagle's Ascent's render mesh and the tree library's models and textures beside them on the development PC, built and not in git). It uses the same folder layout as the engine's `assets/Compiled`, so staging is a plain copy on top of the engine's assets.

The table below is the road's, as it was written for 0.1 to 0.4: its hero rows are of `EagleV1`, the body before (still in git, and loaded only with `CAUCASIAN_EAGLE_HERO=EagleV1`). Her body now and everything the Eagle's Ascent uses are in 8.1c.

| Path under `game/assets/Compiled/` | Content | Built from | Format |
|---|---|---|---|
| `Characters/Nyxara/EagleV1/Character.dmesh` | Hero mesh: body, two wings, four sword variants (89,230 triangles) | `art/nyxara/blender/assemble.py` | Engine skinned mesh |
| `Characters/Nyxara/EagleV1/Character.dskel` | Skeleton, 31 joints, rig signature `DoorwaysRig_v1_116d1b0e1935a8eb` | same | Engine skeleton |
| `Characters/Nyxara/EagleV1/Character.dmat` | Six materials: `NyxaraBody`, `NyxaraWings`, and four sword slots | same | Engine material table |
| `Characters/Nyxara/EagleV1/Character.meshbind` | Mesh-to-rig binding record | same | Text |
| `Characters/Nyxara/EagleV1/*.danim` | 31 animation clips (see below) | same | Engine animation |
| `Characters/Nyxara/EagleV1/Textures/*.png` | Base colour, normal, roughness, metallic and packed maps per material (163 MB) | same | PNG, 2048 px |
| `Characters/Nyxara/EagleV1/ImportReport.md/.csv` | Pipeline report | Asset builder | Text |
| `Effects/Nyxara/*.png` | Six effect textures: `SoulArc`, `Glow`, `Ring`, `Feather`, `Beam`, `MoonSigil` | `art/nyxara/tools/make_vfx_textures.py` | PNG |
| `Scenes/RoadToAmirani.dscene` | Scene description for the world (the road and the land) | `art/world/build_world.py` + scene pipeline | Engine scene |
| `StaticMeshes/RoadToAmirani/` | World geometry (about 291,000 triangles, 39 MB) | same | Engine static mesh |
| `Materials/RoadToAmirani/` | World materials: 25 textured materials | same | Engine material table |
| `../sounds/` (`game/assets/sounds`) | 122 WAV files at 0.5.5 in `nyxara`, `creatures`, `combat`, `world`, `ui`, `music`, `voice` and, since 0.5.4, `horse` (56.5 MiB; 106 files and 39 MB when this row was written). Listed in its `README.md` | `art/sounds/build_sounds.py`, `art/sounds/build_voice.py` | WAV, PCM 16-bit |
| `Textures/RoadToAmirani/` | Generated 512 px ground, earth-road, cobble and plank textures with normal maps (31 MB) | same | PNG |
| `Collision/RoadToAmirani/` | World collision: 133 walkable road chunks, the ledge, and 748 pieces of land | same | Engine collision |
| `World/Road.txt` | Path samples, arenas, chests, props and lights (see 8.1a) | `art/world/build_world.py` | Text |
| `Monsters/<Name>/<Name>.dmesh`, `<Name>BaseColor.png` | Ten creatures and the old gold chest (Meshy models, 1024 px colour maps, 42 MB) | `art/monsters/prepare_models.py`; joint weights added by `art/monsters/rig_models.py` | Engine static mesh with joint weights, PNG |
| `Monsters/<Name>.rig`, `Landmarks/AmiraniMountain/Eagle.rig` | Creature skeleton: `TYPE biped|robed|serpent|winged`, then `J joint parent x y z` (pivot in mesh units) for 19 joints | `art/monsters/rig_models.py` | Text |
| `Props/<Name>/...` | Svan tower, dead tree, fir, rock cluster (12 MB) | same script | same |

### 8.1a `Road.txt`

One record per line, fields separated by spaces. Coordinates are engine world metres.

| Record | Fields | Meaning |
|---|---|---|
| `STEP d` | spacing | Distance between path samples (2 m) |
| `S i name` | index, name with `_` for spaces | A region |
| `P x y z w stage` | position, half width, region | One path sample; the road is the chain of these |
| `A stage s kind r x y z` | region, distance along the road, kind (0 ambush, 1 boss, 2 the Eagle's terrace, 3 an open clearing: no fight, the stones and chest only), radius, centre | An arena |
| `C x y z yaw tier` | position, facing, tier (0 roadside, 1 arena, 2 boss hoard) | A chest |
| `T type x y z yaw height` | `deadtree`, `fir`, `tower` or `rocks` | A scenery prop drawn by the game |
| `L x y z r g b size` | position, colour, size | A glow (lantern, crystal, wisp, lava) |

The game refuses to start if the file is missing or has no path [confirmed: `Journey::Initialize`].

### The 31 hero clips

*These are the clips of `EagleV1`, the body before, kept as a record with "Sword materials" below. Her bundle now, `MixamoV1`, has 31 clips of its own (8.1c), and the kit makes the rest at load.*

| Group | Clips |
|---|---|
| Locomotion | `Idle`, `Walk`, `Run`, `WalkBackward`, `StrafeLeft`, `StrafeRight` |
| Jump | `Jump`, `JumpAirborne`, `JumpLanding` |
| Flight | `FlightTakeoff`, `FlightHover`, `FlightTravel`, `FlightLanding` |
| Sword attacks | `BasicAttack` (left hand), `SlashLeft` (right hand), `HeavyAttack` |
| Skills | `Skill1`, `Skill2`, `Skill3` |
| Combos | `Combo1L`, `Combo1R`, `Combo2L`, `Combo2R`, `Combo3L`, `Combo3R` |
| Defence and utility | `Guard`, `SwordSwap`, `Dodge` |
| Reactions | `HitReact`, `Death`, `Respawn` |

The clip names are a contract between three places: the pipeline command line ([03-workflows.md](03-workflows.md)), the clip list in `Game::Prepare`, and the `Acts` table in `NyxaraKit.cpp`. `Dodge` is authored and loaded but no input triggers it in v0.1 [confirmed: no `"Dodge"` in `NyxaraKit.cpp`].

### Sword materials

The mesh carries each sword twice, once per hand: `Slot_sword_right__Moonfeather`, `Slot_sword_left__Talonshade`, `Slot_sword_left__Moonfeather`, `Slot_sword_right__Talonshade`. The kit shows two of the four at a time; G toggles which pair [confirmed: `NyxaraKit::ApplySwordVisibility`].

The bow and the carried weapons are four more materials on the same mesh: `Slot_bow_hand` (bound to her left hand), `Slot_bow_back`, `Slot_axe_back__Moonfeather` and `Slot_axe_back__Talonshade` (bound to her chest). With the bow out (`mBow`) the kit shows `Slot_bow_hand` and the two `Slot_axe_back__*` and hides all four hand axes; otherwise it shows `Slot_bow_back` and one pair of hand axes. The clip `BowShot` (0.2 s, 7 frames) is posed in `assemble.py` (`bow_frames`: a two-bone solve for each arm), not taken from a source clip.

**The screen shows her mirrored.** glTF is right-handed and the engine is left-handed, and neither the asset builder nor the engine turns the model over, so the rig's `RightHand` is the hand the player sees as her left (found 2026-11-12: the bow, bound to `LeftHand`, showed in her right). The game's words follow the screen: the bow is bound to `RightHand` (`BOW_GAME_HAND`) and its pose is turned over with `mirror_pose`; Inferno "in her right hand" is `Slot_sword_left__Moonfeather`; RIGHT TALON is the clip made for the rig's left hand.

`Slot_bow_string` is the bow's string (taken off the hand bow in `make_bow`): shown with the bow out, hidden while she has it up (`mBowPosing`), when `NyxaraKit::Draw` draws the string bent to her hand and an arrow of light on it. The places come from `game/src/BowPoints.h`, which `assemble.py` (`bow_frames`) writes each time she is built: for each of the clip's 7 frames her string hand, the bow's grip and the string's two ends, in her own frame (x right, y up, z ahead). The pose is built on the Idle stance (hips over the root) from her posed chin (`headfront`) and bow shoulder; the wings are keyed lowered and swept back (`BOW_WINGS`). Build her before the game when the pose changes: the header and the clip must be from the same run.

### Mountain of Amirani and night sky

| Path under `game/assets/` | Content | Built from |
|---|---|---|
| `Compiled/Landmarks/AmiraniMountain/Mountain.dmesh`, `MountainBaseColor.png` | The peak with the cave ledge (135,200 triangles) and its 2048 px colour map | `art/mountain/build_mountain.py` |
| `Compiled/Landmarks/AmiraniMountain/Amirani.dmesh`, `Eagle.dmesh`, `Dog.dmesh` and `<Name>BaseColor.png` | The three figures (Meshy models) and 1024 px colour maps | `art/mountain/prepare_models.py` |
| `textures/caucasus/NightSky.jpg` | 4096 x 2048 painted sky: stars, Milky Way, aurora, cloud, three ridge lines; wraps horizontally | `art/sky/make_sky_textures.py` |
| `textures/caucasus/Moon.jpg` | 2048 x 1024 moon surface. Not loaded by the game (no moon is drawn); read by `art/ui/render_cover.py` for the start picture | same |

These meshes have no `.dmat`: the game loads the colour map next to each mesh and builds the material in code.

### Land and plants (`Nature`)

| File | Content |
|---|---|
| `game/assets/Compiled/World/Terrain.bin` | `"CETR"`, int32 columns (341) and rows (548), float32 x and z of the first sample, float32 grid (4 m), then for every sample row by row: float32 height, then one byte each metres beyond the road's edge (0..255), then one byte each region (0..11) |
| `game/assets/textures/nature/Grass.png`, `Leaves.png` | 1024 x 256, four cut-out pictures side by side, with alpha |
| `game/assets/textures/nature/Bark.png` | Tiling bark |
| `game/assets/textures/nature/Clouds.png` | 1024 x 1024 tiling cloud with alpha |

All four pictures and `Terrain.bin` are written by `art/world/build_nature.py`. `Terrain.bin` repeats the terrain formula of `build_world.py`, so it must be rebuilt whenever the world is.

#### The Eagle's Ascent's map files (`game/assets/Maps/`)

`tools/map-to-game.ps1` copies them from the Map Lab's last build: `EaglesAscent.txt` (the map's records), `.heights` (the land's grids), `.splat_a.dds` and `.splat_b.dds` (the ground's look; `AscentGrass` reads them too), `.trees` (every trunk that holds her, `x y z radius height`; `build_mountain.py` writes it from the forest's plants, `TREES_ONLY=1` for the trunks alone. 0.5.2: 306,069 lines: the trees', shrubs' and junipers' trunks, each vine's posts and stem, each fallen log as a chain of short pieces (and a windthrow's root plate), each tomato's stake; `EaglesAscent::TrunkTop`: a trunk under 2 m holds her only to just over its top, so she can jump over it), `.plants` (0.5.2: every tree and ground plant the game draws, `model variant x y z height yaw leanx leanz snow [risex risez]`, 310,185 lines; the models are `game/assets/Trees`, made by `art/trees/build_trees.py`; a log's height is its length; `risex risez`, a ground plant's only: the ground's rise per metre under it, so its foot follows the slope and its stems stay upright) and `EaglesAscent.creatures.txt` (written by `art/map/ascent_creatures.py`).

## 8.1b `Places.txt`

`game/assets/Compiled/World/Places.txt`, written by `art/places/build_places.py`; the models it names are in `game/assets/Compiled/Places` (50 `.dmesh` files with a colour map each, about 149 MB). Engine coordinates, metres.

| Row | Fields | Meaning |
|---|---|---|
| `M index model roofs` | number, path under `Compiled`, 1 when she may stand on it | A model (50) |
| `B model x y z yaw height far` | model number, position, turn, height in metres, distance it is drawn from | One standing piece (313) |
| `O x z r` / `o x z r` | centre and radius | A blocker with a top she may stand on (36) / without (333) |
| `C x z r` | centre and radius | A circle kept clear of trees and grass (22) |
| `L x y z r g b size` | position, colour, size | A light (33) |
| `SITE index s x y z radius` | number, road distance, centre, radius | A named place (26); the name is `Story::Places[index]` |

## 8.1c The Eagle's Ascent's assets and data (0.5.5)

Read from the repository at `853d8a1` (sizes from `git ls-tree -l`; a file not in git measured on the development PC, 2026-11-29).

| Path under `game/assets/` | Content | Built from |
|---|---|---|
| `Compiled/Characters/Nyxara/MixamoV1/` | Her body (`HeroBundle`): `Character.dmesh`, `.dskel`, `.dmat`, `.meshbind`; 31 clips (`Idle`, `Stand`, `Walk`, `Run`, `Jump`, `Fall`, `Stairs_Up`, `Fly_Rise`, `Fly`, `Fly_Land`, `Attack_L1` to `L3`, `Attack_L_Step`, `Attack_L_Run`, `Attack_R1` to `R4`, `Attack_R_Step`, `Attack_R_Run`, `Attack_Jump`, `BasicAttack`, `Skill_Kick`, `Skill_Throw`, `Skill_Slide`, `Skill_Cast`, `Cast_Fly`, `Cast_Pull`, `Sword_Reach`, `Death`); `Textures/`; her looks (`Looks.txt` and `Looks/`: the parts, textures, tints, light and wing span of each look, read by `NyxaraLooks`). 153 files, 102 MiB. The kit makes its other clips from these at load (`MakeStorm`, `MakeCast`, `MakeSpliced`, `MakeFinishes`, `MakeSoul`, `MakeStyles`) | `art/nyxara/blender/build_from_mixamo.py` (which also writes `game/src/NyxaraClips.h`); her looks from `art/nyxara/looks` |
| `Compiled/Scenes/MapA_EaglesAscent.dscene` | The map's scene description | The Map Lab's build of Map A, brought into the game by `tools/map-to-game.ps1` ([03-workflows.md](03-workflows.md)) |
| `Compiled/Collision/MapA_EaglesAscent/MapA_EaglesAscent.dcoll` | The whole mountain's collision: the way, the stairs, the rings, the cities, the towers, the caves and the land. 98,744,068 bytes: about 6 % under GitHub's limit of 100 MiB a file ([10-tech-debt-risks.md](10-tech-debt-risks.md), R12) | same |
| `Compiled/StaticMeshes/MapA_EaglesAscent/MapA_EaglesAscent.dmesh` | The map as drawn. **Not in git** (`.gitignore`): 329,586,824 bytes on the development PC, over GitHub's limit; rebuilt by `Test-Map.cmd -Map MapA -PrepareAssets` and copied by `tools/map-to-game.ps1`. It is in the packaged game | same |
| `Maps/EaglesAscent.txt` | The map's data, one record a line (the table below). 957,440 bytes. "Written by testing/MapLab/build_mountain.py; do not edit" | `testing/MapLab/build_mountain.py` |
| `Maps/EaglesAscent.heights` | The land's heights on a grid, the rest of the mountain coarser, and a fine grid round each stretch only wings cross (22.8 MB) | same |
| `Maps/EaglesAscent.trees` | Every trunk that holds her, a line each: `x y z radius height` (375,359 lines) | same |
| `Maps/EaglesAscent.plants` | Every tree and ground plant the game draws, a line each: `model variant x y z height yaw leanx leanz snow` (379,696 lines: 369,342 trees and 10,354 ferns, tomatoes, flowers, cucumbers and fallen logs) | same |
| `Maps/EaglesAscent.splat_a.dds`, `.splat_b.dds` | The ground's paint (meadow, forest, scree, sand; trail, moss, snow, rock), 8.95 MB each; `AscentGrass` grows its fields where meadow is painted | same |
| `Maps/EaglesAscent.creatures.txt` | The Eagle Nests, the bosses and the groups of creatures (below). 9,301 bytes. "do not edit" | `art/map/ascent_creatures.py`, run by `tools/map-to-game.ps1` with each map |
| `Trees/trees.txt` | The list of the tree and plant library (each model's variants, levels and reach). `Trees/Models/` (688 files, about 270 MB) and `Trees/Textures/` (about 140 MB) are **not in git**: `art/trees/build_trees.py` writes them | `art/trees/build_trees.py`, `plants.py` |
| `Compiled/Horses/` | Six horses, four files each: `<Name>.dmesh`, `<Name>.rig` (23 joints, the seat, the stirrups, the hooves), `<Name>BaseColor.png`, `<Name>Normal.png`. `Tushetian`, `Kabardian`, `Karabakh` (the CAUCASIAN HORSE), `Rashi`, `FireHorse`, `FrostHorse`. 38 MiB. The game loads three | Meshy (`art/horses/meshy`), `art/refine/refine_assets.py`, `art/horses/rig_horses.py` |
| `Compiled/People/` | Fifteen townspeople, four files each: `<Name>.dmesh`, `<Name>.folk` (its skeleton and Meshy's moves), two textures. `WindMason`, `WindWater`, `WindElder`, `WindGuard`, `WindTrader`; `FireSmith`, `FirePorter`, `FireMistress`, `FireGuard`, `FireSmelter`; `FrostCarver`, `FrostTrader`, `FrostKeeper`, `FrostGuard`, `FrostHauler`. 115 MiB | Meshy (`art/people/meshy/make_people.py`), `art/people/bake_people.py` |
| `Compiled/Landmarks/Towers/`, `Stables/`, `CliffCity/`, `EagleNest/` | The map's own models (its `prop` records): three towers (`TowerStone`, `TowerFire`, `TowerFrost`), three stables (`StableCaucasian`, `StableFire`, `StableFrost`), nine city buildings (`City` + `Stone`, `Fire` or `Frost` + `Hall`, `House` or `Row`), the Eagle Nest. 20, 24, 55 and 2.5 MiB | Meshy (`art/towers`, `art/stables`, `art/cliffcities`), `art/towers/open_towers.py`; the nest from `art/map/eagle_nest` |
| `Compiled/Effects/Nyxara/Flair/FlairAtlas.png`, `FlairNoise.png` | Her flair's twenty-two shapes and its noise (her soul's light uses them too) | `art/nyxara/flair/make_flair_textures.py` |
| `ui/Map/AscentMap.jpg`, `AscentMap.txt` | The detailed map's picture (2.9 MB) and its extent in metres | `art/map/build_ascent_map.py` |
| `ui/Hud/SoulHud.png` | Her souls' ring: the three elements' fills and marks (`SoulHudAtlas.h`) | `art/ui/build_soul_hud.py` |
| `ui/Cursor/Pointer.cur`, `ui/Menu/StartScreen.png` | The pointer and the start screen's picture (both games) | `art/ui/build_cursor.py`; `art/ui/render_cover.py`, `build_start_screen.py`, `set_start_screen.py` |

**The records of `EaglesAscent.txt`** as released (`EaglesAscent::Load` reads them; the counts are of the file at `853d8a1`):

| Record | Lines | What it is |
|---|---|---|
| `length`, `summit` | 1, 1 | The way's length (7632.0 m) and the summit's height (4200.0 m) |
| `station` | 11 | The named places of the way, from `Coast_start` to `Amiran's_court`; nine of them have an Eagle Nest (the creatures' file) |
| `trail` | 1,910 | The way's line, a point every 4 m (`TrailStep`) |
| `zone` | 10 | A zone begins at a height; its name is what the HUD shows |
| `moment` | 8 | A named place |
| `fly`, `flight` | 20, 25 | A stretch of the way only wings cross; a marked flight line (a launch apron and a landing apron) |
| `updraft`, `wind` | 4, 1 | Rising air (a column) and a crosswind (a ball of moving air), felt in flight |
| `heights`, `outer`, `patch` | 1, 1, 20 | Where in `.heights` the near land's grid, the rest of the mountain and the fine grids round the wing-only stretches are |
| `tops` | 1 | The drawn top round rock and steep land, from points 1 m apart (`DrawnTop`: on foot a face as drawn is a wall) |
| `terrain`, `ranges` | 1, 1 | Numbers of the land as drawn (among them the height the forest stands to) [inferred from the reader; not traced further] |
| `tread` | 22,023 | A stair's tread as drawn (her feet are set on it: `TreadTop`, `TreadCenter`); 13,440 of them the footpaths' between the rings (0.5.6) |
| `cave` | 95 | A cave's line with its half width and height at each point (kinds as written: 40 side-chamber, 21 face-chamber, 13 foot-chamber, 8 side-link, 5 side-loop, 4 face-face, 4 foot-face) |
| `ring` | 3 | A ring round the mountain: its line (5,007, 2,548 and 1,478 points) |
| `ringgap` | 31 | A break in a ring's way for a horse to leap: 16, 9 and 6 on the three rings, all of the kind `gorge`, 40.07 to 49.65 m wide |
| `ringpath` | 12 | A footpath between two rings (0.5.6): its lower and its upper ring (1 to 3), its line from its foot beside the lower ring's way to its head beside the upper one's, a point about every 4 m (a branch's goes on along the path it joins: 386 and 463 points); the detailed map draws them (`EaglesAscent::RingPaths`), the walk test walks them |
| `stable` | 6 | A ring's stable (two a ring): where it stands, where its horse waits and the way it faces, its model |
| `city` | 3 | A cliff city: its ring, its side, how far along, its middle, its terraces (5), its style (`stone`, `fire`, `frost`) |
| `citywalk`, `paved` | 6, 368 | A city's way up, walked by the Map Lab's city test; a city's paving (no grass grows there) |
| `towerstair` | 33 | A tower's stair (16 stone, 11 fire, 6 frost): its shaft's axis and radius, its floor, top floor and ceiling, a turn's rise, its steps |
| `prop` | 95 | A game model standing on the map: 33 towers, 53 city buildings (20 of stone, 18 of fire, 15 of frost; 57 until 0.5.6, the towers 2.9 times as large taking their room), 6 stables, Amirani, and 2 of the Eagle |
| `ringwalk`, `rampart`, `grade` | 76, 1, 1 | In the file; the game reads none of them [the Map Lab's own: inferred] |

**`EaglesAscent.creatures.txt`** (`EaglesAscent::LoadCreatures`): 9 `nest` lines (the station each Eagle Nest stands at), 4 `boss` lines (the Gveleshapi at 1,156 m along the way, the Giant at 2,150, the Devi Lord at 3,528, the Eagle at 7,632), 60 `group` lines (creatures on the way), 15 `cave` lines (a group in a cave, named by the cave's number in the map's order), 15 `around` lines (a group beside the way, placed on the ground at load): 150 creatures of eight kinds (31 almasty, 28 kudiani, 26 chinka, 20 kaji, 20 uaig, 12 ali, 8 ochokochi, 5 devi) and the four bosses. Its 9 `level` lines, which nothing used since 0.5.5, are gone since 0.5.6: the script writes them no more and the game does not read them (a file that still has them is read as before, the lines passed over). Because cave groups are named by the map's cave order, the file is written again whenever the map changes.

## 8.2 Source art not in git

| Path | Content | Size | Why it is outside git |
|---|---|---|---|
| `art/nyxara/meshy/out/` | Meshy downloads: concept images, body, wing and sword meshes, the rig, animation clips | about 980 MB | Size; regenerating costs Meshy credits, so **back this folder up** |
| `art/nyxara/blender/Nyxara_base.blend`, `Nyxara_game.blend`, `Nyxara_game.glb` | Intermediate and final Blender files | about 1.1 GB | Size; rebuilt by the scripts from `meshy/out` |
| `art/mountain/meshy/out/` | Meshy downloads for Amirani, the eagle and the dog: concept images, models, textures | about 110 MB | Size; regenerating costs Meshy credits, so **back this folder up** |
| `art/mountain/export/*.glb`, `*.png` | Intermediate files for the asset builder | about 50 MB | Rebuilt by the two mountain scripts |
| `art/monsters/meshy/out/`, `art/props/meshy/out/` | Meshy downloads for the creatures, the chest and the scenery props | about 620 MB | Size; regenerating costs Meshy credits, so **back these folders up** |
| `art/world/export/RoadToAmirani.glb`, `textures/` | Intermediate world export | about 60 MB | Rebuilt by `build_world.py` |
| `art/horses/meshy/out/`, `art/stables/meshy/out/`, `art/towers/meshy/out/`, `art/cliffcities/meshy/out/`, `art/people/meshy/out/` | Meshy downloads for the Eagle's Ascent's horses, stables, towers, city buildings and townspeople (November 2026) | about 245, 140, 137, 389 and 2,200 MB | Size; regenerating costs Meshy credits, so **back these folders up** |
| `testing/`, `art/map/MapA_MapLab_Package/`, `art/nyxara/classic-nyxara/` | The Map Lab (which builds Map A: `testing/MapLab/build_mountain.py` and its parts) and the Character Lab, with their source material | not measured | Development tools kept out of git on purpose; the Eagle's Ascent's map cannot be rebuilt without `testing/MapLab`, so **back it up** |

The scripts that turn those files into game assets are in git ([art/README.md](../art/README.md)). Moonlit Sanctuary's source is no longer in the repository (its compiled scene, mesh and collision still are).

## 8.3 Engine assets the game uses at run time

Copied from the engine submodule by `tools/stage.ps1`: `assets/shaders`, `assets/ui`, `assets/textures`, `assets/models` and `assets/Compiled` (about 550 MB). Most of `assets/Compiled/Textures` (399 MB) belongs to the engine's own demo scenes and is probably not needed by the game [inferred; which files the engine requires at start-up has not been mapped. See D1 in [10-tech-debt-risks.md](10-tech-debt-risks.md)].

## 8.4 Saved state

**`eagles-ascent.sav`** (the Eagle's Ascent, 0.5), written only when she saves with H in a nest (and when her souls make her a new gear). Since 0.5.5: `#` comment lines, then `rules 4`, `nest <station>`, `souls <n>` (of the element she gathers), `potions <n>`, `gear <0..3>`, and one line per id: `beaten <creature>`, `jar <jar>` (ids: `Wayside`, the placing model), `soul <id>` for each soul standing about that she has taken (`AscentSouls`). Since 0.5.6 also `left <jar>` for each broken jar whose potion stands there still, she having carried five (`Wayside::LeftIds`); the rules stay 4: a save of 0.5.5 has no such line and reads as before, and 0.5.5 passes them over as it does any word it does not know. Unknown words are skipped (0.5.3's and 0.5.4's `crystals` and `quest` lines, a `place` line from 0.5.1). A save with an older `rules` (0.5.3's and 0.5.4's `rules 3`, 0.5.2's nine levels, or older) is not read as progress: she starts the climb again from the shore (the owner, 2026-11-29: "the people who has other versions and has prrogress that doesnt count"; and 2026-11-22 of 0.5.2's); its file is left as it is until she saves at a nest. Unattended runs never touch a player's save (the tours write `tour.sav`, the jars' test `ways.sav`, beside their evidence).

Under `%LOCALAPPDATA%\CaucasianEagle\` the engine stores its files and the game stores two, one for each of its games:

| File | Content |
|---|---|
| `PlayerPreferences.ini` | Graphics, audio, controls and interface settings (since 0.5.6 `CameraLock`: the camera free or locked) |
| `StartTimes.MapA_EaglesAscent.txt`, `StartTimes.RoadToAmirani.txt` | 0.5.6: how long each step of the last start took, for the next start's loading bar ([02-startup-config.md](02-startup-config.md), 5.1b) |
| `CharacterSnapshot.txt` | Engine character progression (level, experience, equipment) |
| `CharacterSnapshot.lock` | Prevents two running copies from sharing one save |
| `eagles-ascent.sav` | The Eagle's Ascent's save (above): written with H in a nest and when her souls give her a gear |
| `journey.sav` | The road's save (`--road`): one text line with a format number, arenas won, gold, Eagle Feathers, memories found, deaths, whether the journey is complete, seconds played, one character per chest (opened or not), and on a last line a number with one bit per city entered (absent in saves made before the cities; such a save counts every city behind the last arena won as entered) |

`journey.sav` is written after every arena won, every chest opened, every purchase in Nyxara's window and every potion drunk, and read at start. Its last line is her growth: crystals, potions, then the five levels (wings, swords, armour, power, defence). A launch continues at the last arena won. It is not written in unattended runs. Skill cooldowns, health and the exact position are not saved. A file that does not parse is ignored and the journey starts from the beginning [inferred from `Journey::Load`; not tested with a damaged file].

The line after her growth in `journey.sav` is what she carries: eight charm counts, links, the feather bits, three rune counts and the rune set in her blades (-1 none). Saves from before it load with nothing carried.

After that come two lines: the places she has found (one number, a bit per place) and the traps she has beaten (one number, a bit per trap in `TrapTable` order). Both are absent in older saves and then read as none. The format number is 2 since nine arenas became open clearings: a save of format 1 has its arena count converted on reading (the old count walks the `A` rows, clearings included, and the new count is the fights among them).

The last line is the save point: `x y z`, where she was when the game was last saved outside a fight (`Journey::CanMark`). It is absent in older saves, and then she wakes at the last arena won. `Journey::WakeAtSavePoint` uses x and z only: within the road's width she stands at the road's height, beyond it on the land or roof there.

What calls `Journey::Save`: a fight won, a chest opened, a place found, a trap beaten, a charm, rune or feather found, a city's gift, a purchase, a rune set or a potion drunk, the road completed, a new journey (F9), leaving through her menu, and F8.
