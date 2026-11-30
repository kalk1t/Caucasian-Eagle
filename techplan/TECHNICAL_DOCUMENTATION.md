# Caucasian Eagle: Technical Documentation

> **Scope.** This documents the game **as it is** at version **0.5.5** (released 2026-11-29; game commit `853d8a1`, engine commit `a1a95e6`), and, where a page says 0.5.6, the work since then, which is committed and not released (2026-11-30: a loading screen from the program's first moment, the camera free or locked, her souls hers from two metres, a sixth potion left where its jar stood; [02-startup-config.md](02-startup-config.md) 5.1b, [04-components.md](04-components.md) 7.8, [08-testing.md](08-testing.md) 11.2i). The Eagle's Ascent (Map A) is the main game, with the game's own start screen, Esc menu and settings window: Nyxara of two swords and wings, who goes on foot in the shadow dash at three times her paces as made, flies as an eagle with a body the map's collision holds, dashes with F, leaves her soul and returns to it with Q, shields herself with her wings (E), and fights in her gear's own way (her three in one, with a combo counter and four finishing kills, one kill in two); her growth by souls of wind, fire and ice into three gears; her three horses on the three rings, which are ways along cliffs with a city cut into the mountain beside each, townspeople in the cities and a stair to the top of every tower; the whole mountain walkable, off the way too; the creatures of the way, of the caves and around the way, and four bosses; every tree a 3D model, grass fields, the mountain in 3D and the detailed map (M, Tab); clay jars, potions as the only healing, and saving with H at the nine Eagle Nests. The road of 0.4.0 is still in the game (`--road`), its rules as they were: the sections written for it say so. All of **0.5.4**, which was committed and never released on its own, is in 0.5.5 and is described here with it. What was taken out is named only as history: the quests and the three kinds of crystals of 0.5.3 and 0.5.4 (gone from the Ascent in 0.5.5; the road keeps its own crystals), the nine levels bought at the nests in 0.5.2, the hidden places of 0.5 and 0.5.1. The Map Lab and the Character Lab (`testing/`, `Test-Map.cmd`, `Test-Characters.cmd`, `tools/map-lab.ps1`, `tools/character-lab.ps1`) are development tools kept out of git: the sections that describe them describe files that are on the development PC only.
> **Audience.** Whoever maintains, extends, packages or releases the game.
> **Repository.** `C:\Users\User\Projects\Caucasian-Eagle` (git remote `kalk1t/Caucasian-Eagle`; released versions are on `main`; the work since 0.5.2 is on the branch `trees-0.5.2`, and at the release of 0.5.5 both stand at `853d8a1`). All paths are relative to the repository root unless stated otherwise.
> **Engine.** The Doorways engine lives in its own repository (`kalk1t/Doorways-D3D11`) and is included here as the git submodule `engine/`. Engine internals are documented there, in `engine/techplan/`. This plan documents the game and the line between the two.

## Evidence labels

Every claim that is not obvious from a file citation carries one of these labels:

| Label | Meaning |
|---|---|
| **[confirmed]** | Read in the code or config, or observed by running it (the cited file is the source of truth) |
| **[inferred]** | Follows from the code, comments or docs, but wasn't directly observed |
| **[unknown]** | Not answerable from the repository; listed in [Coverage and open questions](12-coverage-open-questions.md) |

## Document map

This page is the index plus sections 1 to 3. Each remaining section has its own file.

| # | Section | File |
|---|---|---|
| 1 | Overview | this page |
| 2 | Technology stack | this page |
| 3 | Repository structure | this page |
| 4 | Architecture | [01-architecture.md](01-architecture.md) |
| 5 | Startup and configuration | [02-startup-config.md](02-startup-config.md) |
| 6 | Core workflows | [03-workflows.md](03-workflows.md) |
| 7 | Components and functions | [04-components.md](04-components.md) |
| 8 | Data: assets and saved state | [05-data.md](05-data.md) |
| 9 | Engine interface | [06-engine-interface.md](06-engine-interface.md) |
| 10 | Security and privacy | [07-security.md](07-security.md) |
| 11 | Testing | [08-testing.md](08-testing.md) |
| 12 | Build, package and release | [09-build-package-release.md](09-build-package-release.md) |
| 13 | Technical debt and risks | [10-tech-debt-risks.md](10-tech-debt-risks.md) |
| — | Constants and important values (table) | [11-constants.md](11-constants.md) |
| 14 | Coverage and open questions | [12-coverage-open-questions.md](12-coverage-open-questions.md) |

Other documents in this repository:

| Document | What it is |
|---|---|
| [`README.md`](../README.md) | Project front page: what the game is, how to build and run it |
| [`story/STORY.md`](../story/STORY.md) | Story bible (legend, premise, characters, chapter structure, open questions) |
| [`milestones/README.md`](../milestones/README.md) | Road from v0.1 to the installable v1.0 |
| [`docs/manual.md`](../docs/manual.md) | Player manual: controls, skills, combos |
| [`docs/changelog.md`](../docs/changelog.md) | What changed in each version |
| [`docs/glossary.md`](../docs/glossary.md) | Names used in code, assets and story |
| [`art/README.md`](../art/README.md) | Where the source art lives and how game assets are built from it |

---

## 1. Overview

**Caucasian Eagle** is a single-player third-person action game for Windows. The player is **Nyxara**, daughter of the eagle that feeds on the chained hero Amirani in the Georgian legend. The story is her seven-year road to the mountain to fight her father and free Amirani ([story](../story/STORY.md)).

What version 0.5.5 contains:

- **Two games in one program.** `CaucasianEagle.exe` starts **the Eagle's Ascent** (`EaglesAscentGame`, scene `MapA_EaglesAscent`); with `--road` it starts **the road to Amirani** of 0.4 (`Game`, scene `RoadToAmirani`). Both use the same hero, kit, HUD art, settings window, start screen and guide [confirmed: `game/src/main.cpp`, `EaglesAscentRequested` in `game/src/EaglesAscentGame.cpp`].
- **The mountain.** A way of streets, stairs and terraces 7,632 m long from the sea to Amiran's court at 4,200 m, three rings round the mountain (ways along cliffs, 31 gorges across them for a horse to leap), 95 caves, nine Eagle Nests, three cities cut into the cliffs, six stables and 33 towers with a stair to the top; the way and the whole mountain beside it can be walked [confirmed: `game/assets/Maps/EaglesAscent.txt` (`length`, `summit`, `ring`, `ringgap`, `cave`, `city`, `stable`, `towerstair` records) and `EaglesAscent.creatures.txt` (`nest`)].
- **One hero.** Nyxara: a winged fighter with two swords, her body built from Mixamo clips (`Characters/Nyxara/MixamoV1`) [confirmed: `HeroBundle` in `game/src/GameConstants.h`, `NyxaraKit::LoadBody`]. On foot the shadow dash; in the air the flight of an eagle, posed by code; F her dash, Q her soul, E her wing shield; each gear fights its own way [confirmed: `NyxaraKit`, `NyxaraFlight.h`, `NyxaraSoul`, `NyxaraFlair`; [04-components.md](04-components.md), 7.7].
- **Her growth.** 510 souls stand on the towers' tops, along the rings and in the cities and lie in the clay jars; 120 of wind, then of fire, then of ice make her THE HIGHLANDS, AMIRANI'S FIRE and MOONLIT, each stronger and longer in flight [confirmed: `AscentSouls`, `NyxaraSouls`, `AscentGrowth`, `Wayside`, the constants in [11-constants.md](11-constants.md)].
- **Creatures.** 60 groups on the way, 15 in the caves and 15 around the way, of eight kinds, and four bosses (the Gveleshapi, the Giant, the Devi Lord, the Eagle): 154 creatures, never more than three awake at once [confirmed: `EaglesAscent.creatures.txt`, `Journey` (its mountain part), the creatures' tour in [08-testing.md](08-testing.md)].
- **Horses and people.** A horse on each ring, kept at the stables at its ends (G); nine townspeople at work in each city [confirmed: `NyxaraHorse`, `NyxaraRide.h`, `CityFolk`].
- **Trees, plants and grass** drawn by the game from the map's data: every tree and ground plant a 3D model, grass in fields round the camera [confirmed: `AscentTrees`, `AscentGrass`].
- **Her windows.** The HUD (her bars as rings round her emblem, her slots, her combo counter), her window (I), her menu (Esc), the mountain in 3D and the detailed map (M, Tab), the settings (with a limit on frames a second), the guide [confirmed: `NyxaraHud`, `AscentGrowth`, `HerShowcase.h`, `MountainView.h`, `AscentMap`, `Settings`, `Guide`].
- **Saving.** H at a nest writes `eagles-ascent.sav`; a fall undoes everything since [confirmed: `EaglesAscentGame::WriteSave`, `RollBack`; [05-data.md](05-data.md), 8.4].
- **Tests.** Eighteen unattended runs of the Ascent, chosen by `CAUCASIAN_EAGLE_DEMO` [confirmed: `EaglesAscentGame::Prepare`; [08-testing.md](08-testing.md), 11.1].

The road to Amirani (`--road`), which was the whole game up to 0.4. The list below was written at 0.3.0; the hero and her kit are now the ones above (the same bundle and the same `NyxaraKit`, without her gears' ways of fighting, her souls and her horses, which only `EaglesAscentGame` sets up):

- **One hero.** Nyxara, as above (at 0.3.0: 31 authored animation clips, built from Meshy-generated parts in Blender; that body is kept as `Characters/Nyxara/EagleV1`) [confirmed: `HeroBundleBefore` in `game/src/GameConstants.h`; the script that built that body, `art/nyxara/blender/assemble.py`, was taken out of the repository on 2026-11-17 (`art/README.md`)].
- **One world.** A 6.3 km road through twelve regions to the mountain of Amirani, as one scene [confirmed: `game/src/GameConstants.h` `StartSceneId`, `game/assets/Compiled/Scenes/RoadToAmirani.dscene`, `art/world/build_world.py`].
- **Combat kit** (at 0.3.0). Alternating left/right sword slashes, a charged slash, three skills, six skill-plus-click combos, a sword swap, a two-sword barrier and a wing boost [confirmed then: `game/src/NyxaraKit.cpp` `Acts` table]. What the kit does now is in [04-components.md](04-components.md), 7.3 and 7.7.
- **Enemies.** Ten creatures of Caucasian folklore, three region bosses and the Eagle, in 25 arenas and 48 roaming packs, with nine traps on the road and 26 named places beside it; 81 breakable chests [confirmed: `game/src/Journey.cpp` `Kinds`, `Road.txt`]. The kit's original shade enemies remain in the code but are switched off.
- **The journey.** Gates, waves, rewards, story cards, the ending, a save file and an unattended test pilot [confirmed: `game/src/Journey.cpp`].
- **HUD.** Health and soul bars, an eight-slot skill bar with cooldowns, a combo prompt, enemy health bars and a skill-name banner [confirmed: `game/src/NyxaraHud.cpp`].
- **Story as text cards only.** No voice acting, cutscenes or dialogue choices. The start screen, her menu, the guide and the growth window are the game's own; and so is the settings window (the engine still applies and saves the values) [confirmed by running the game].
- **Placeholder sound.** Music, effects, ambience and a storyteller play from `game/assets/sounds` [confirmed: `game/src/Sound.cpp`]; every file is made by a script, not recorded.
- **Things she carries.** Creature charms, chain links, feathers of her father, city keepsakes and blade runes are picked up, saved and shown on the second page of her window [confirmed: `game/src/Collection.cpp`, `game/src/Journey.cpp`]; not yet played through.
- **Grass, trees and clouds.** Planted by rule round the camera from a height map of the land [confirmed: `game/src/Nature.cpp`, `art/world/build_nature.py`]; no collision.

**Status.** v0.5.5 builds and runs from the stage folder and is released as an installer and a zip, unsigned ([09-build-package-release.md](09-build-package-release.md)). Every unattended test of the Ascent passed on the build that was packaged ([08-testing.md](08-testing.md), 11.2h). Not tested: a climb by hand in which souls are gathered to a gear, the installer installed and run, a second computer. The road was run end to end by its test pilot at v0.2.0 and in parts since; the rest of milestone M2 is open ([milestones](../milestones/README.md)).

## 2. Technology stack

| Layer | Technology | Where |
|---|---|---|
| Language | C++20, MSVC toolset v145 (Visual Studio 2026) | `game/CaucasianEagle.vcxproj` |
| Engine | Doorways (Direct3D 11), linked as the static library `DoorwaysEngine.lib` | `engine/` submodule, `engine/src/DOORWAYS/DoorwaysEngine.vcxproj` |
| Graphics API | Direct3D 11, HLSL shaders compiled at run time by the engine | `engine/assets/shaders/` |
| Third-party code | DirectX Tool Kit (NuGet `directxtk_desktop_win10` 2026.5.8.1), restored into `engine/packages/` | `engine/src/DOORWAYS/packages.config` |
| Build | MSBuild solution `CaucasianEagle.slnx`; PowerShell scripts | `tools/build.ps1`, `tools/stage.ps1` |
| Art tools | Blender 5.2 (Python scripts), Meshy (generated meshes, rig and animation clips) | `art/` |
| Asset compiler | `DoorwaysAssetBuilder` (engine tool): glTF to the engine's compiled formats | `engine/Tools/DoorwaysAssetBuilder/` |
| Platform | Windows 10/11, x64 only | `CaucasianEagle.slnx` |

## 3. Repository structure

```
Caucasian-Eagle/
├── CaucasianEagle.slnx        solution: engine library + game executable
├── README.md
├── Play-EaglesAscent.cmd      starts the staged game (the Eagle's Ascent)
├── Play-TheRoad.cmd           starts the staged game with --road
├── engine/                    git submodule: the Doorways engine (kalk1t/Doorways-D3D11)
├── game/
│   ├── CaucasianEagle.vcxproj game executable project (CaucasianEagle.rc, CaucasianEagle.ico: its version and icon)
│   ├── src/                   game code: 71 files, about 40,200 lines at 0.5.5 (see 04-components.md)
│   └── assets/                ready-to-run game assets (see 05-data.md)
│       ├── Compiled/          Characters, Monsters, People, Horses, Landmarks, Cities, Places, Props, Effects,
│       │                      Textures, Materials, StaticMeshes, Collision, Scenes, World
│       ├── Maps/              the Eagle's Ascent's data: EaglesAscent.txt, .heights, .trees, .plants, two splat pictures, .creatures.txt
│       ├── Trees/             the tree and plant library (trees.txt in git; Models/ and Textures/ are built, not in git)
│       ├── sounds/, ui/, textures/
├── art/                       scripts that build the assets; heavy source files are not in git
│   ├── nyxara/                hero: Blender build from Mixamo clips, looks, flair, flight, gait, soul, effect textures
│   ├── map/                   ascent_creatures.py (the creatures' file), build_ascent_map.py (the detailed map's picture), the Eagle Nest
│   ├── trees/                 the tree and plant library's builders
│   ├── horses/, stables/, towers/, cliffcities/, people/   Meshy requests and the scripts that rig, open and bake the models
│   ├── monsters/, mountain/, places/, props/, cities/, world/, sky/   the road's and the shared models and world
│   ├── ui/, sounds/           HUD atlases, cursor, start screen, icon; the synthesised sounds
│   └── refine/, tools/        shared model refining and Meshy helpers
├── tools/
│   ├── build.ps1              restore, build, stage (one command)
│   ├── stage.ps1              assemble the runtime folder
│   ├── package.ps1            the zip and the Setup file (installer/CaucasianEagle.iss); release/ holds the release gate and signing
│   ├── map-to-game.ps1        brings a map built in the Map Lab into the game
│   ├── play-eagle.ps1, play-gear.ps1          start the staged game for a try by hand
│   └── *-test.ps1, boss-film.ps1              run the Ascent's unattended tests (see 08-testing.md)
├── story/STORY.md             story bible
├── techplan/                  this documentation
├── milestones/                road to v1.0
├── docs/                      manual, changelog, glossary, release-audits/, the plan of 0.5.3's gears (history)
├── build/                     generated, not in git: obj/, stage/CaucasianEagle/ (the runnable game)
├── dist/                      generated, not in git: the zip, the Setup file, their checksums, the release notes
└── testing/                   not in git, on the development PC only: the Map Lab (testing/MapLab, which builds Map A)
                               and the Character Lab (testing/CharacterLab), with Test-Map.cmd and Test-Characters.cmd
```

The v0.1 map, Moonlit Sanctuary, is not in the game any more and its Blender source (`art/moonlit-sanctuary`) is no longer in the repository; its compiled scene and collision are still under `game/assets/Compiled`.

The rule that keeps the split clean: **nothing under `engine/` is edited from this repository.** Engine changes are made in the engine repository, committed there, and brought in by moving the submodule pointer ([06-engine-interface.md](06-engine-interface.md), [03-workflows.md](03-workflows.md)).
