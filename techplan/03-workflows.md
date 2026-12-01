# 6. Core workflows

[← Index](TECHNICAL_DOCUMENTATION.md)

Commands are run from the repository root in PowerShell unless stated otherwise.

## 6.1 Get the project on a new machine

```powershell
git clone --recurse-submodules https://github.com/kalk1t/Caucasian-Eagle.git
cd Caucasian-Eagle
powershell -ExecutionPolicy Bypass -File tools\build.ps1 -Run
```

Needs Visual Studio 2026 with "Desktop development with C++" and the Windows SDK 10.0.26100. `build.ps1` restores the engine's NuGet package, builds, stages and (with `-Run`) starts the game.

**What a clone does not hold (since 0.5).** `CaucasianEagle.exe` starts the Eagle's Ascent, and two things it draws are git-ignored: the mountain's render mesh (`game/assets/Compiled/StaticMeshes/MapA_EaglesAscent/MapA_EaglesAscent.dmesh`, 318,813,912 bytes at 0.5.5, over GitHub's limit of 100 MiB for one file; only the Map Lab makes it, and the Map Lab is not in git) and the tree library's models and textures (`game/assets/Trees/Models`, `game/assets/Trees/Textures`; made by `art/trees/build_trees.py`, see the end of this page). The map's scene, collision and data are in git. A released package holds both under its `assets` folder, because `tools/package.ps1` copies all of the development PC's `game/assets`: they can be taken from an unpacked release of the same version [inferred from the script; not tried: a build from a fresh clone at 0.5.5, and what the game does without the two]. The road (`--road`) needs neither.

## 6.2 Change game code

1. Edit files under `game/src/`.
2. `tools\build.ps1 -Run`.
3. Commit in this repository.

Only the game executable recompiles; the engine library is reused.

## 6.3 Change the engine

The engine is never edited through `engine/` here.

```mermaid
sequenceDiagram
    participant E as Doorways-D3D11 repo
    participant G as Caucasian-Eagle repo
    E->>E: edit engine, build Doorways.slnx, run sandbox
    E->>E: commit + push
    G->>G: git -C engine fetch && git -C engine checkout <commit>
    G->>G: tools\build.ps1 (engine library rebuilds)
    G->>G: test the game
    G->>G: git add engine && git commit ("engine: bump to <commit>")
```

If the game needs something the engine does not offer, add a general option or callback to `engine/src/DOORWAYS/DoorwaysGame.h` in the engine repository. Do not add game names or game-specific branches to engine code ([06-engine-interface.md](06-engine-interface.md)).

## 6.4 Rebuild the hero (Nyxara)

*What follows built the body before (`EagleV1`: the game's body in 0.1 to 0.3; 0.4 loaded `EagleV3`, 0.5 and later `MixamoV1`) and is kept as a record: `assemble.py` and the 31 clips named below are not what the game loads now, and `assemble.py` itself was taken out of the repository on 2026-11-17 (`art/README.md`), so these commands cannot be run from a clone. Her body at 0.5.5 is `Characters/Nyxara/MixamoV1`: see "Her body from Mixamo" in the section on the Eagle's Ascent at the end of this page.*

Source files live under `art/nyxara/` on the workstation; the heavy ones are not in git ([art/README.md](../art/README.md)).

```powershell
# 1. Assemble body + wings + swords, author the 31 clips, export the glTF
& "C:\Program Files\Blender Foundation\Blender 5.2\blender.exe" -b -P art\nyxara\blender\assemble.py

# 2. Compile into the engine formats (delete the old bundle first)
Remove-Item -Recurse -Force game\assets\Compiled\Characters\Nyxara\EagleV1
engine\Tools\DoorwaysAssetBuilder\x64\Debug\DoorwaysAssetBuilder.exe character-pipeline `
    art\nyxara\blender\Nyxara_game.glb game\assets\Compiled\Characters\Nyxara\EagleV1 `
    Idle BasicAttack Walk Run StrafeLeft StrafeRight WalkBackward Jump JumpAirborne JumpLanding `
    SlashLeft HeavyAttack Dodge HitReact Death Respawn Skill1 Skill2 Skill3 `
    Combo1L Combo1R Combo2L Combo2R Combo3L Combo3R Guard SwordSwap `
    FlightHover FlightTravel FlightTakeoff FlightLanding BowShot

# 3. Stage and run
tools\build.ps1 -Run
```

The pipeline must print `[PASS] Native character pipeline; signature=DoorwaysRig_v1_116d1b0e1935a8eb`. A different signature means the skeleton changed and the clip list or the kit may need updating. The asset builder is an engine tool and is built from the engine repository's solution [confirmed for the engine repository checkout; building it inside the submodule has not been tried].

## 6.5 Rebuild the map (Moonlit Sanctuary alone; version 0.1 only, not part of the game any more)

*A record: `art/moonlit-sanctuary` is no longer in the repository (0.5.5), so these commands cannot be run from it; the compiled scene, mesh and collision are still under `game/assets/Compiled`.*

```powershell
& "C:\Program Files\Blender Foundation\Blender 5.2\blender.exe" -b art\moonlit-sanctuary\Moonlit_Sanctuary_v01.blend `
    -P art\moonlit-sanctuary\Export\export_game_glb.py -- art\moonlit-sanctuary\Export\MoonlitSanctuary_Game_v01.glb

engine\Tools\DoorwaysAssetBuilder\x64\Debug\DoorwaysAssetBuilder.exe scene-pipeline `
    art\moonlit-sanctuary\Export\MoonlitSanctuary_Game_v01.glb game\assets\Compiled MoonlitSanctuary
```

This writes the scene, static mesh, materials and collision files under `game/assets/Compiled/` [inferred from the engine-repository workflow; this exact command has not been run from the game repository yet].

## 6.6 Capture the scripted showcase

```powershell
$env:CAUCASIAN_EAGLE_DEMO = '1'
build\stage\CaucasianEagle\CaucasianEagle.exe
```

The game plays a fixed sequence of skills, combos and movement for about 30 seconds. It is the quickest visual check after a change.

To capture the mountain instead, also set `$env:CAUCASIAN_EAGLE_VISTA = '1'`: the camera is held on it and the combat effects and HUD are hidden. The run only advances while the game window is in front.

## 6.8 Rebuild the night sky

```powershell
python art\sky\make_sky_textures.py game\assets\textures\caucasus
```

Writes `NightSky.jpg` and `Moon.jpg`. Needs Python with numpy and Pillow. The result is deterministic. The game no longer draws a moon; `Moon.jpg` is used only by the start picture (`art/ui/render_cover.py`).

## 6.9 Rebuild the mountain of Amirani

```powershell
# 1. Mountain mesh, colour map and Mountain.json
& "C:\Program Files\Blender Foundation\Blender 5.2\blender.exe" -b -P art\mountain\build_mountain.py -- art\mountain\export

# 2. Figures: rename mesh nodes for the importer, write 1024 px colour maps (needs art\mountain\meshy\out)
python art\mountain\prepare_models.py art\mountain\meshy\out art\mountain\export game\assets\Compiled\Landmarks\AmiraniMountain

# 3. Compile each mesh into a fresh folder, then copy the .dmesh next to the colour maps
foreach ($n in 'Mountain','Amirani','Eagle','Dog') {
    engine\Tools\DoorwaysAssetBuilder\x64\Debug\DoorwaysAssetBuilder.exe static-pipeline art\mountain\export\$n.glb build\landmark\$n
    Copy-Item build\landmark\$n\$n.dmesh game\assets\Compiled\Landmarks\AmiraniMountain\
}
Copy-Item art\mountain\export\MountainBaseColor.png game\assets\Compiled\Landmarks\AmiraniMountain\
```

`static-pipeline` refuses an output folder that already exists; delete `build\landmark` first. After step 1, copy `ledgeY`, `ledgeHalfWidth` and `ledgeBackZ` from `Mountain.json` into `GameConstants.h` if they changed. The importer only accepts render nodes whose names start with `Doorways_`.

## 6.10 Rebuild the world (the road and the land), creatures and props

```powershell
# 1. World: geometry, collision, textures, Road.txt  (about 2 minutes)
& "C:\Program Files\Blender Foundation\Blender 5.2\blender.exe" -b `
    -P art\world\build_world.py -- art\world\export\RoadToAmirani.glb art\world\export\Road.txt art\world\export\textures

# 2. Delete the old compiled world, then compile
foreach ($d in 'StaticMeshes','Materials','Collision','Textures') { Remove-Item -Recurse -Force game\assets\Compiled\$d\RoadToAmirani -ErrorAction SilentlyContinue }
Remove-Item game\assets\Compiled\Scenes\RoadToAmirani.dscene -ErrorAction SilentlyContinue
<asset builder> scene-pipeline art\world\export\RoadToAmirani.glb game\assets\Compiled RoadToAmirani   # give Blender and the builder full paths; an asset builder older than November 2026 has no scene-pipeline
Copy-Item art\world\export\Road.txt game\assets\Compiled\World\Road.txt

# 2a. The seven cities, then the world map (needed whenever Road.txt changes; about 1 minute, no Blender)
python art\cities\build_cities.py <asset builder>
python art\map\build_map.py

# 3. Creatures and props (only when a Meshy model changes; needs the meshy\out folders)
# 3a. Refine the Meshy models in Blender first (weld, remove fragments, normals, per-model settings; pictures in art\refine\out;
#     the QA gate's verdicts in art\refine\qa_report.txt). The prepare step writes the colour and normal maps beside each
#     model; with --maps-only (and any word for <asset builder>) it writes only those, and no rig_models.py is needed.
& "C:\Program Files\Blender Foundation\Blender 5.2\blender.exe" -b -P <repo>\art\refine\refine_assets.py -- <repo>
python art\monsters\prepare_models.py art\monsters\meshy\out game\assets\Compiled\Monsters <asset builder> Chinka=chinka Ali=ali ...
python art\monsters\prepare_models.py art\props\meshy\out game\assets\Compiled\Props <asset builder> DeadTree=deadtree Fir=fir Rocks=rocks Tower=tower
python art\monsters\rig_models.py game\assets\Compiled rig-preview.png
```

`<asset builder>` is `DoorwaysAssetBuilder.exe` from the engine repository checkout (`Tools\DoorwaysAssetBuilder\x64\Debug`). The city script places each city at a distance along the road given in its `CITIES` table and stops with a message if a city would overlap an arena; move the city when the road changes. Its building models, palettes and landmarks are all in that file. The world script is deterministic (fixed random seeds). Everything that shapes the road is in the tables at the top of `build_world.py`: the twelve regions (`STAGES`), the waypoints (`W`), the arenas (`ARENAS`) and the sizes. The game reads positions from `Road.txt`, so the code does not change when the road does, except `MountainZ` and the `LedgeWalk*` constants if the mountain moves.

### After the world: the land for grass and trees

```powershell
python art\world\build_nature.py
```

Plain Python (numpy, Pillow), no Blender. It repeats the terrain formula from `build_world.py`, checks the result against the heights of the props in `Road.txt` (it stops if they differ), and writes `game/assets/Compiled/World/Terrain.bin` and the four pictures in `game/assets/textures/nature`. Run it every time `build_world.py` has been run, or grass and trees will stand above or below the ground.

## 6.11 Test the journey without playing it (test pilot)

```powershell
$env:CAUCASIAN_EAGLE_DEMO = '1'; $env:CAUCASIAN_EAGLE_PILOT = '1'
$env:CAUCASIAN_EAGLE_SPEED = '8'     # optional: simulation speed, 1 to 12
$env:CAUCASIAN_EAGLE_START = '24'    # optional: start as if this many arenas were already won (25 or more: start at the chain, after the Eagle)
$env:CAUCASIAN_EAGLE_MAP = '1'       # optional: hold the world map (M) open, for a screen capture
$env:CAUCASIAN_EAGLE_TROUBLE = '2'   # optional, with the pilot: stands her before trouble 2 (cursed ground, stones, wisps come in turn); -2 stands her 30 m off the road beside it, to see the compass. Add CAUCASIAN_EAGLE_MORTAL=1 or the pilot heals every frame
$env:CAUCASIAN_EAGLE_TRAP = '1'      # optional, with the pilot: stands her before trap 1 (1..9, the order of TrapTable in Journey.cpp); -1 stands her in its middle
$env:CAUCASIAN_EAGLE_AT = '1720'     # optional, with the pilot: stands her this many metres along the road, and she stays there
$env:CAUCASIAN_EAGLE_GO = '1'        # optional, with AT, TRAP or TROUBLE: the pilot goes on from there; 2: goes on and fights nothing
$env:CAUCASIAN_EAGLE_SAVE = 'C:\temp\test.sav'   # optional: this file is the save, read and written in unattended runs too (the player's save is never touched)
$env:CAUCASIAN_EAGLE_SAVEKEY = '8'   # optional, unattended: F8 is pressed after this many seconds
$env:CAUCASIAN_EAGLE_LOOK = '180'    # optional, with the pilot standing (AT, TRAP, TROUBLE): turns the view by this many degrees, to capture what is behind her
$env:CAUCASIAN_EAGLE_ROAM = '45'     # optional, with the pilot: it weaves up to 45 m off the road, over the land
$env:CAUCASIAN_EAGLE_PAUSE = '1'     # optional: hold her menu (Esc) open, for a screen capture
$env:CAUCASIAN_EAGLE_GUIDE = '1'     # optional: hold the guide open on page 1 to 7, for a screen capture (without DEMO: over the start screen)
$env:CAUCASIAN_EAGLE_GROWTH = '1'    # optional: hold Nyxara's window (I) open with sample crystals, for a screen capture; '2' shows its second page with sample items
$env:CAUCASIAN_EAGLE_MORTAL = '1'    # optional: the pilot can die; it then asks the engine for a respawn (tests death and the return to the last arena)
build\stage\CaucasianEagle\CaucasianEagle.exe
```

The game plays itself: it starts at the head of the road, follows it, fights every wave, breaks every chest in reach, fights the bosses and the Eagle, breaks the chain. Unless `CAUCASIAN_EAGLE_MORTAL` is set the pilot cannot die (its health is refilled every frame), so it tests the journey's logic and gives a lower bound for its length; it says nothing about difficulty. It never reads or writes `journey.sav` and never sends input to the desktop. Progress goes to the debugger output as `[JOURNEY]` and `[PILOT]` lines (view with Sysinternals DebugView or a debugger); the run is finished when `[JOURNEY] COMPLETE` appears.

## 6.7 Release a version

See [09-build-package-release.md](09-build-package-release.md).

## Rebuild the sounds

```powershell
python art\sounds\build_sounds.py     # effects, loops, music (86 files at 0.5.5); with the word horses after it, only her horses' sounds
python art\sounds\build_voice.py      # spoken lines (36 files at 0.5.5), read from game\src\Story.cpp
```

Needs Python with NumPy and SciPy; the voices need Windows with the "Microsoft David" and "Microsoft Zira" voices (installed with English Windows). Both scripts write into `game\assets\sounds` and overwrite files of the same name, including recordings put there by hand. Run `build_voice.py` again after the story text in `Story.cpp` changes; it stops with "Story.cpp changed shape" if the number of chapters, cities, memories or passages changed.

To replace a sound with a recording: save it as WAV, PCM 16-bit, under the same name. See `game\assets\sounds\README.md` for the names.

## Looking at Nyxara in a test run (2026-11-13)

With the pilot standing (`CAUCASIAN_EAGLE_DEMO=1`, `_PILOT=1`, `_AT=<m>`, no `_GO`):

| Switch | Effect |
|---|---|
| `CAUCASIAN_EAGLE_VIEW=<m>` | The camera stands that far from her, turned by `CAUCASIAN_EAGLE_LOOK=<degrees>` from behind her |
| `CAUCASIAN_EAGLE_ARMS=1`, `2`, `3`, `5` | (Bow and axe swap: she has neither now; these press Q / G, which do nothing) |
| `CAUCASIAN_EAGLE_ARMS=4` | She slashes |

| `CAUCASIAN_EAGLE_ARMS=6`, `7`, `8` | F, V, C once, 3 s after she stands (the slide, the thrown swords, the feather storm) |
| `CAUCASIAN_EAGLE_HERO=<bundle>` | Another build of her body in `Characters/Nyxara` (it needs the Mixamo build's clips; `MixamoV1` is the default) |

## Map Lab (2026-11-13)

`Test-Map.cmd` (`tools/map-lab.ps1`) builds and runs `testing/MapLab/MapLab.cpp` in `build/map-lab` with its own copy of the engine library, like the Character Lab in `build/character-lab`; neither touches `build/stage`. Switches: `-Map <id>` (from `testing/MapLab/maps.tsv`), `-Build`, `-PrepareAssets` with `-MapOptions 'NAME=value',...` (rebuilds the chosen map with `testing/MapLab/build_mountain.py` and compiles it with `scene-pipeline`), `-StageOnly`, `-Station <n>`, `-Smoke`. It stages the engine's assets and the game's without the campaign world (scenes, world, cities, places, landmarks, monsters, props and the other bodies are left out). The keys, the screen, the map's data file and how to add a map are in `testing/MapLab/README.md`.

**Character Lab (since 2026-11-19).** `Test-Characters.cmd` (`tools/character-lab.ps1`) builds `testing/CharacterLab` when her code (`game/src`, the lab's own) is newer than the program, stages the game's assets it needs (her bundle `MixamoV1`, the creatures, effects, sounds, HUD art) into `build/character-lab/runtime` and opens it: the game's Nyxara (`NyxaraKit`, the game's controls and HUD) on a flat arena in the Eagle's Ascent's light (F5: day, dawn, night) with the dummy and one creature of each kind (`Journey::InitializeCreatureStations`). `-Build` also makes its engine snapshot (`build/character-lab/engine-compatible-v04`, stamped with the hash of the `DoorwaysGame.h` it was built from). Unattended (her scripted travel along her facing, `ScriptedAlongFacing`): `-NyxaraCheck` (her rows of cuts, guard, three skills, three gaits measured by her place, a jump, a take-off, a flight, a landing, her death and rising: `CHECK_PASS`), `-Fight <station>`, `-Preview <clip> [-Time <s>]`, with `-Film <s> -Camera <degrees> -Distance <m> -Light <0|1|2>` for pictures (never with the HUD: the engine copies the frame before the HUD is drawn) and `-Wait` for the verdict. Its keys and the rest: `testing/CharacterLab/README.md`.

For pictures without a person: `CAUCASIAN_EAGLE_MAPLAB_STATION`, `_PITCH` (rad), `_VIEW` (m), `_LIGHT` (0 day, 1 dawn, 2 night), `_FOG` (0 to 2), `_NOHUD=1`, `_UNATTENDED=1`. In unattended runs the engine still reads the real keyboard, so a person at the PC can move her.

**Later on 2026-11-13.** The lab's default map is `MapA`. `maps.tsv` has three columns: map, scene, and the map's `map.json` (or `-`). `-Walk` runs her along the whole trail on foot, unattended (`-Speed 0`, `1`, `2` for x1, x3, x8); the evidence file ends with `WALK_PASS` or `WALK_FAIL`. `CAUCASIAN_EAGLE_MAPLAB_WALK=1` and `_SPEED` are the switches behind them.

The start screen's picture: `python art/ui/set_start_screen.py [picture]` scales a painting to cover 1920 x 1080 and writes `game/assets/ui/Menu/StartScreen.png`. `art/ui/build_start_screen.py` painted the picture before it and is no longer what the game shows.

`Test-Map.cmd -Walk -Fast 30` is the quick whole-path check (about a minute). `-MapOptions` takes options separated by commas. `blender -b --factory-startup -P testing/MapLab/prepare_pieces.py -- testing/MapLab/pieces Name=<glb>:<triangles> ...` turns generated models into map pieces.

`Test-Map.cmd -Along <m>` starts the Map Lab at a distance along the path: the way to look at one cliff, break or rampart (`grep "^fly\|^rampart" build/map-lab/source/MapA.txt` gives the distances).

## The Eagle's Ascent: the map, the creatures, the models (0.5 to 0.5.5)

Written 2026-11-29 from the scripts as they are at `853d8a1`. The Map Lab and the Character Lab (`testing/`, `Test-Map.cmd`, `Test-Characters.cmd`, `tools/map-lab.ps1`, `tools/character-lab.ps1`) are on the development PC only (`.gitignore`; their sources have a local history of their own there, written by `build/map-lab/lab-commit.sh`, never pushed): a fresh clone cannot rebuild the map, and it lacks two things the Ascent draws (6.1).

**A new build of the mountain into the game.**

```powershell
Test-Map.cmd -Map MapA -PrepareAssets     # the Map Lab builds Map A (testing\MapLab\build_mountain.py and its parts) and compiles its scene
                                          # then its own tests on that build: -Smoke, -Cross, -Walk, -Miss, -Cities
tools\map-to-game.ps1                      # copies the build from build\map-lab\content\assets into game\assets
tools\build.ps1                            # stages it
```

`tools/map-to-game.ps1` mirrors `Compiled\StaticMeshes`, `Materials`, `Collision` and `Textures` of the scene `MapA_EaglesAscent` (files an older build named differently are removed) and its `.dscene`, copies the map's data to `Maps\EaglesAscent.txt` with its `.heights`, `.trees`, `.plants` and the two splat pictures, and then runs two scripts on what it copied:

- `python art\map\build_ascent_map.py`: the detailed map's picture (`game/assets/ui/Map/AscentMap.jpg`, `AscentMap.txt`), made from the map's heights, paint, trees, cities and towers (the owner, 2026-11-28: "make sure when we update map the current map view M are also updated"). Needs NumPy, Pillow and SciPy.
- **The caves are kept (since 0.5.6).** `testing/MapLab/maps/MapA_EaglesAscent/caves.json` holds the map's 95 caves as `caves.py` planned them for 0.5.5; the build reads them from it instead of planning them again (`CAVES_KEPT=1`, the default) and checks each against the land as built (the log's `CAVES kept, checked` line: the land over every tunnel and round every mouth within 0.05 m of the land they were planned in, and no face mouth in a cliff way's cut; a cave at fault is said there). `caves.plan` draws its mouths from all the rock where a mouth may open, in one shuffle, so a change of the land anywhere moved most of them (the towers made 2.9 times as large moved 78 of the 95), and with them the creatures' groups (below). `CAVES_KEPT=0` plans them again (then the creatures' file must be written again); `CAVES_SAVE=1` writes the caves planned or kept to the file, their records beside the map's data (`<data>.caves.txt`), and stops the build.
- **The cliff ways' pictures** (`cliffway.picture`: each ring's paving, planks and timber) are drawn from a seed of their kind and style (CRC-32), the same in every build since 0.5.6; until then from Python's `hash()`, salted anew in each run, so the eight pictures changed with every map. The paths' pictures (`build_mountain.path_material`) too, from their names since 2026-12-01; until then from the number of materials made before them, so a new material drew them anew.
- **The dressed stone** (`testing/MapLab/dressed.py`, since 0.5.6): the cities', the towers' and the arch walks' stone, four pictures for each style (flags, ashlar, tread, plain), drawn from seeds of their kind and style, with their relief as normal maps (DirectX: green down the picture). The engine makes a mesh's tangents with no sign for a mirrored picture, so the build turns every dressed face's picture to read unmirrored from its front (`build_mountain.unmirror`); a tread's picture has its nosing in its top row, v = 1 at the step's front edge. Only what is drawn changed: the collision and the map's data are the same to the byte.
- `python art\map\ascent_creatures.py`: the creatures' file (`game/assets/Maps/EaglesAscent.creatures.txt`). The file names each cave's group by the number of its cave among the map's `cave` records, so it must be written again whenever the caves change: 0.5.4's map had them in another order, the file was not written again, and no cave's group woke (found by the creatures' tour, 2026-11-29). The groups around the way are kept as they were (`KEPT_AROUND` in the script); the `level` lines are written no more since 0.5.6. `--pictures <folder>` also draws the placing plan.

Nothing is committed by the tool. The render mesh it copies (`Compiled/StaticMeshes/MapA_EaglesAscent/MapA_EaglesAscent.dmesh`) is not in git. After a new map, run the game's tests on the staged build ([08-testing.md](08-testing.md), 11.1): at the least the souls' ledger (it checks that every cave's group is in its own cave, and that every soul has ground and room), the creatures' tour and the climb.

**The tree and plant library.** `python -I art/trees/build_trees.py [only=fir,beech] [textures=build/trees/textures] [out=game/assets/Trees]` writes `trees.txt`, `Models/` and `Textures/` (`textures.py` must have run first; `plants.py` makes the ground's plants, `impostors.py` the trees' pictures, in Blender). The meshes are generated and not kept in git: **run it after a fresh clone**, or the Ascent has no trees to draw.

**Her body from Mixamo.** `blender --factory-startup -b --python art/nyxara/blender/build_from_mixamo.py` reads the Mixamo downloads in `art/nyxara` and writes `Nyxara_mixamo.glb` and `Nyxara_mixamo.blend` beside the script, and `game/src/NyxaraClips.h` (the clips' numbers the kit needs). The engine's character pipeline then compiles the model into `game/assets/Compiled/Characters/Nyxara/MixamoV1` [the exact command is the Character Lab's and was not traced for this page]. Her looks (`Looks.txt` and `Looks/` in the bundle) come from `art/nyxara/looks` (`Looks.txt`, `assemble.py`, `make_textures.py`, `bake_maps.py`, `slim_textures.py`; its `README.md` has the steps).

**Models made with Meshy** (each needs `MESHY_API_KEY` in the environment; the downloads go to the script's `meshy/out`, not in git):

| What | Made by | Then |
|---|---|---|
| Her six horses | `art/horses/meshy` | `art/refine/refine_assets.py` (each turned and set on its hooves), the asset builder, then `art/horses/rig_horses.py`: joint weights into the `.dmesh` and `<Name>.rig` in `game/assets/Compiled/Horses` |
| The fifteen townspeople | `python art/people/meshy/make_people.py concepts`, `models`, `rigs` (a concept picture, a model, a skeleton with a walk and a run and four of Meshy's animations each; `balance` prints the credits left) | `python art/people/bake_people.py <meshy out folder> <game compiled People folder> <asset builder exe> [--preview <folder>] [name ...]` writes `<Name>.dmesh`, its textures and `<Name>.folk` |
| The three towers | `art/towers/meshy` | `python -I art/towers/open_towers.py <testing/MapLab> <game/assets/Compiled/Landmarks/Towers> <uncut folder>` cuts each model open for its stair, from its uncut copy |
| The three stables, the nine city buildings | `art/stables/meshy`, `art/cliffcities/meshy` | compiled into `Landmarks/Stables` and `Landmarks/CliffCity`; the Map Lab places them and builds their collision into the map |

**Her flair and the HUD's art.** `python art/nyxara/flair/make_flair_textures.py <out folder> [preview.jpg]` (the flair's atlas and noise, into `game/assets/Compiled/Effects/Nyxara/Flair`); `python art/ui/build_soul_hud.py [--sheet X]` (her souls' ring: `SoulHud.png` and `game/src/SoulHudAtlas.h`); `python art/ui/build_hud.py [--sheet X]` (`HudAtlas.png`, `HudAtlas.h`); `python art/ui/build_cursor.py [--sheet X]` (the pointer).

**Trying the game by hand without the climb.** `tools\play-gear.ps1 -Gear <0..3>` starts the staged game with her in that gear (`CAUCASIAN_EAGLE_GEAR`; a save at a nest then writes it). `tools\play-eagle.ps1 [-Gear 0..3] [-Nest 1..9]` starts it at an Eagle Nest (the last one by default, a short climb below the Eagle's court) with five potions, on a save of its own in Temp: the player's save is never read or touched.

**The unattended tests.** Each has a runner in `tools/` that sets the switches, runs the staged game and reads the evidence: `ways-test.ps1`, `nature-test.ps1`, `gather-test.ps1`, `boss-film.ps1`, `camera-test.ps1`, `side-test.ps1`, `soul-test.ps1`, `ride-test.ps1`, `folk-test.ps1`, `tower-test.ps1`, `load-test.ps1`, `fps-test.ps1` ([08-testing.md](08-testing.md), 11.1).
