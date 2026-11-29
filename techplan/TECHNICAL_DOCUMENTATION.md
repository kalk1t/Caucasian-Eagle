# Caucasian Eagle: Technical Documentation

> **Scope.** This documents the game **as it is** at version **0.5.3** (2026-11-25): the Eagle's Ascent (Map A) as the main game (since 0.5.1 with the game's own Esc menu and settings window), with Nyxara of two swords, her combo, the wing shield (E) and four finishing kills, her quests (Q, anywhere) bought with three kinds of crystals and the three gears they earn (since 0.5.5: her souls, below), the Eagle's own fight in the air, the mountain walkable off the way (the engine's steep walls), a camera that looks up close behind her, every tree a 3D model, the mountain in 3D and the detailed map (M, Tab), clay jars, potions as the only healing, and saving with H at the Eagle Nests; the road of 0.4.0 is still in the game. **0.5.5** (2026-11-29) is described where it changed what is here: the quests and the crystals are gone from the Ascent, and she grows by her souls, wind, fire and ice, which stand on the towers' tops, along the rings and in the cliff cities and lie in a few of the clay jars (`AscentSouls`, `NyxaraSouls`, `Wayside`; the save's `rules 4`; their constants in `11-constants.md`, *The Eagle's Ascent 0.5.5: her souls*). **0.5.4's** additions (her flight as an eagle, her dash F, her soul Q, the shadow dash, her horses and the rings as cliff ways, the cliff cities and their people, the towers open to their tops, the whole map's collision) are in the changelog and the manual, not yet here. The Map Lab and the Character Lab (`testing/`, `Test-Map.cmd`, `Test-Characters.cmd`, `tools/map-lab.ps1`, `tools/character-lab.ps1`) are development tools kept out of git: the sections that describe them describe files that are on the development PC only.
> **Audience.** Whoever maintains, extends, packages or releases the game.
> **Repository.** `C:\Users\User\Projects\Caucasian-Eagle` (git remote `kalk1t/Caucasian-Eagle`, branch `main`). All paths are relative to the repository root unless stated otherwise.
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

What version 0.3.0 contains:

- **One hero.** Nyxara: a winged fighter with two swords, 31 authored animation clips, built from Meshy-generated parts in Blender [confirmed: `art/nyxara/blender/assemble.py`, `game/src/CaucasianEagleGame.cpp`].
- **One world.** A 6.3 km road through twelve regions to the mountain of Amirani, as one scene [confirmed: `game/src/GameConstants.h` `StartSceneId`, `game/assets/Compiled/Scenes/RoadToAmirani.dscene`, `art/world/build_world.py`].
- **Combat kit.** Alternating left/right sword slashes, a charged slash, three skills, six skill-plus-click combos, a sword swap, a two-sword barrier and a wing boost [confirmed: `game/src/NyxaraKit.cpp` `Acts` table].
- **Enemies.** Ten creatures of Caucasian folklore, three region bosses and the Eagle, in 25 arenas and 48 roaming packs, with nine traps on the road and 26 named places beside it; 81 breakable chests [confirmed: `game/src/Journey.cpp` `Kinds`, `Road.txt`]. The kit's original shade enemies remain in the code but are switched off.
- **The journey.** Gates, waves, rewards, story cards, the ending, a save file and an unattended test pilot [confirmed: `game/src/Journey.cpp`].
- **HUD.** Health and soul bars, an eight-slot skill bar with cooldowns, a combo prompt, enemy health bars and a skill-name banner [confirmed: `game/src/NyxaraHud.cpp`].
- **Story as text cards only.** No voice acting, cutscenes or dialogue choices. The start screen, her menu, the guide and the growth window are the game's own; and so is the settings window (the engine still applies and saves the values) [confirmed by running the game].
- **Placeholder sound.** Music, effects, ambience and a storyteller play from `game/assets/sounds` [confirmed: `game/src/Sound.cpp`]; every file is made by a script, not recorded.
- **Things she carries.** Creature charms, chain links, feathers of her father, city keepsakes and blade runes are picked up, saved and shown on the second page of her window [confirmed: `game/src/Collection.cpp`, `game/src/Journey.cpp`]; not yet played through.
- **Grass, trees and clouds.** Planted by rule round the camera from a height map of the land [confirmed: `game/src/Nature.cpp`, `art/world/build_nature.py`]; no collision.

**Status.** v0.3.0 builds and runs from the stage folder and is released as an installer and a zip ([09-build-package-release.md](09-build-package-release.md)). The journey was run end to end by the test pilot at v0.2.0 and in parts since ([08-testing.md](08-testing.md)). The installer was tried on the development PC only; the rest of milestone M2 is open ([milestones](../milestones/README.md)).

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
├── engine/                    git submodule: the Doorways engine (kalk1t/Doorways-D3D11)
├── game/
│   ├── CaucasianEagle.vcxproj game executable project
│   ├── src/                   game code (see 04-components.md)
│   └── assets/Compiled/       ready-to-run game assets (see 05-data.md)
├── art/                       scripts that build the assets; heavy source files are not in git
│   ├── nyxara/                hero: Meshy requests, Blender assembly, effect textures
│   └── moonlit-sanctuary/     the v0.1 map (not in the game any more): Blender scene, build and export scripts
├── tools/
│   ├── build.ps1              restore, build, stage (one command)
│   └── stage.ps1              assemble the runtime folder
├── story/STORY.md             story bible
├── techplan/                  this documentation
├── milestones/                road to v1.0
├── docs/                      manual, changelog, glossary
└── build/                     generated, not in git: obj/, stage/CaucasianEagle/ (the runnable game)
```

The rule that keeps the split clean: **nothing under `engine/` is edited from this repository.** Engine changes are made in the engine repository, committed there, and brought in by moving the submodule pointer ([06-engine-interface.md](06-engine-interface.md), [03-workflows.md](03-workflows.md)).
