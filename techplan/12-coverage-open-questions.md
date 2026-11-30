# 14. Coverage and open questions

[← Index](TECHNICAL_DOCUMENTATION.md)

## 14.1 What this plan covers

| Area | Coverage | Basis |
|---|---|---|
| Game source (`game/src`) | All files of 0.1 to 0.4 read. For 0.5.5 (71 files, about 40,200 lines at `853d8a1`) the pages were checked on 2026-11-29 against the parts they cite: `GameConstants.h` whole (every constant compared with [11-constants.md](11-constants.md) by a script), `EaglesAscentGame`, `EaglesAscent`, `AscentGrowth`, `NyxaraKit` and the files of 0.5.4 and 0.5.5 in the functions the pages name. None of the large files was read line by line | Written and moved during the split; the audit of 2026-11-29 |
| Build, stage and package scripts (`tools/`) | All files read at v0.1.0. For 0.5.5 `stage.ps1`, `package.ps1` and `map-to-game.ps1` were read again whole; the tests' runners (`tools/*-test.ps1`), `play-eagle.ps1`, `play-gear.ps1` and `tools/release` by their headers and switches | Written for v0.1.0; build, stage and package are run for every release since 0.3.0 |
| Engine interface (`DoorwaysGame.h`, `DoorwaysApplication`, `AppGame.cpp`) | All read; `DoorwaysGame.h` again at engine `a1a95e6` for 0.5.5 | Written during the split |
| Engine internals | Only the parts the game touches | The engine's own plan is in `engine/techplan/` |
| Hero art scripts (`art/nyxara`) | The scripts of the first body (`assemble.py`, read in full; `build_base.py`, `meshy.py`, `make_vfx_textures.py`) were taken out of the repository on 2026-11-17 (`art/README.md`). Of what builds her now, `blender/build_from_mixamo.py`, `looks/` and `flair/` were read by their headers only | |
| Map art (`art/moonlit-sanctuary`) | Export script read; build scripts not read for this plan. The folder is no longer in the repository at 0.5.5 | |
| World, creature and prop scripts (`art/world`, `art/monsters`, `art/props`) | All read | Written for v0.2.0 |
| The Ascent's art scripts (`art/map`, `art/trees`, `art/horses`, `art/people`, `art/towers`, `art/stables`, `art/cliffcities`, `art/ui`) | Headers and usage read for [03-workflows.md](03-workflows.md); the bodies not | Written for 0.5 to 0.5.5 |
| The Map Lab and the Character Lab (`testing/`, `Test-Map.cmd`, `Test-Characters.cmd`) | Not covered: they are not in git. The plan describes only what they give the game (the map's files, her bundle) and how that reaches it | |
| The game's assets and the map's data (`game/assets`) | Counted and measured from git at `853d8a1` for [05-data.md](05-data.md); the map's records counted from `Maps/EaglesAscent.txt` | |
| The player's pages (`docs/manual.md`, `docs/glossary.md`) | Checked against the code of 0.5.5 on 2026-11-29. `README.md`, `docs/changelog.md` and the in-game guide (`Guide.cpp`) were read and not changed | |
| The work of 0.5.6 (not released) | Written on 2026-11-30 from the working tree as each part was made and tested: the loading screen ([02-startup-config.md](02-startup-config.md), 5.1b), the camera's lock, souls from two metres, a potion left ([04-components.md](04-components.md), 7.8), their numbers ([11-constants.md](11-constants.md)) and tests ([08-testing.md](08-testing.md), 11.2i). The manual's Moving table was corrected with it (A and D turn her, W goes the way she faces: so since 2026-11-18). The guide's seven pages were looked at as the game draws them, each within its panel. `README.md` is changed only at a release | |
| Story | Author's premise recorded; the rest is proposal | [story/STORY.md](../story/STORY.md) |

## 14.2 Open questions

Technical:

| # | Question | Why it matters | Where to look / who answers |
|---|---|---|---|
| Q1 | Which engine assets are required at start-up? | Package size (D1) | Trace file opens during start-up, or remove folders from the stage until it fails |
| Q2 | Does a release build restrict the engine's developer and validation modes for players? | A shipped game should not expose them | Engine access model (`engine/src/DOORWAYS/DoorwaysAccess.*`) |
| Q3 | What do the engine menu's "Website" and "Forum" entries open? | They must point at the game's pages or be removed. The game does not show that menu since it draws its own start screen (`OwnStartScreen`), so this matters only if the engine's menu comes back | Engine UI host |
| Q4 | Does the game run on a PC without Visual Studio installed? | Runtime dependencies (R4). Still open at 0.5.5: the installer installed and run on another PC is listed as not tested ([08-testing.md](08-testing.md), 11.2h) | Clean-machine test |
| Q5 | Does the asset builder build and run from inside the `engine/` submodule? | Art workflow from the game repository (D14) | Try it |
| Q6 | What is the frame time in the showcase on a mid-range GPU? | Minimum requirements for the store page | Measure |
| Q7 | Under which plans and licences were the generated and downloaded assets made: Meshy (creatures, props, horses, buildings, townspeople), Mixamo (her body's clips), Hyper3D Rodin (her looks), Windows' voices (the spoken lines)? | Commercial release (R5; [07-security.md](07-security.md), 10.4) | The author's accounts |
| Q8 | Is the road winnable and fair for a person at the current health and damage scales? | The main unknown of v0.2.0 (D20) | Play it |
| Q9 | Does death, respawn and the return to the last arena work as written? | Could not be tested unattended (D21) | Die on purpose in the first region |
| Q10 | What is the frame rate at 1080p and above on the author's and on a mid-range GPU? | The pilot ran at the 60 fps cap in a 1280 x 720 window on the development PC. At 0.5.5 the Ascent's memory and GPU memory were measured there ([08-testing.md](08-testing.md), 11.2h), and `tools/fps-test.ps1` times its frames; nothing was measured on another computer | Measure |
| Q11 | Is the Eagle's Ascent winnable and fair for a person: the creatures' strength, 120 souls for each gear of the 510 on the mountain, the length of the climb? | No one has climbed it by hand gathering souls (D29) | Play it |
| Q12 | What does the game do when it is built from a fresh clone, without the map's render mesh and the tree library? | A second developer's first hour (R13; [03-workflows.md](03-workflows.md), 6.1) | Try it |
| Q13 | How does the map stay under GitHub's limit of 100 MiB for one file as it grows? | The collision is at 98.2 MB (R12) | Git LFS, or the collision in several files |
| Q14 | Does the road (`--road`) still work with the kit as it is at 0.5.5? | It is in every package and was last seen at 0.5.1 (R15) | Run the test pilot |
| Q15 | Are the map's `ringwalk`, `rampart` and `grade` records the Map Lab's own, and what do `terrain` and `ranges` mean exactly? | [05-data.md](05-data.md) marks them [inferred] | The Map Lab's sources |

Product (for the author):

| # | Question |
|---|---|
| P1 | The story questions in [story/STORY.md](../story/STORY.md) section 6, and whether the road as built (section 5) is the story the author wants |
| P2 | Is v1.0 a paid game, a free game or a demo, and where is it distributed (itch.io, Steam, own site)? This decides signing, store assets and legal pages. |
| P3 | Languages: English only, or Georgian as well (text, voice)? The engine's font atlas covers ASCII 32 to 126 only, so Georgian text needs engine work. |
| P4 | How long should v1.0 be? The road of v0.2.0 and v0.3.0 is about two hours. |
| P5 | (Answered November 2026 for the inventory: the game has its own growth window and suppresses the engine's.) Should the engine's level and experience system be hidden too? |
| P6 | (Set for v0.3.0, to be approved: publisher "Giorgi Samkharadze"; icon the Eagle before the moon.) Publisher name and game icon for the installer. |
| P8 | (0.5.6; answered 2026-11-30: the whole screen, built in 0.5.6) A new player's first start was a window of 1280 x 720 (the engine's first settings: `WindowMode` Windowed). Should the game's first start be the whole screen instead? |
| P9 | (0.5.6; answered 2026-11-30: 2.9 times as large in every way, the same look; built in 0.5.6) The towers' stairs three times as wide (asked for 2026-11-29) need towers about 2.9 times as wide at the shaft: taller with it, or wider only? |
| P10 | (0.5.6; answered 2026-11-30: raised inside them, the railing at her chest, 1.2 m over the floor; built in 0.5.6) With the towers 2.9 times as large their tops' railings are too: 3.0 m over the stone tower's top floor, 3.7 m round the frost tower's, 3.9 to 5.2 m round the fire tower's crown, and she cannot see over them. Should the top floors be raised inside them, the railing about waist high again (the stair a little longer), or stay as the models have them? |
| P7 | Does the road of 0.4 stay in the game (`CaucasianEagle.exe --road`, its shortcut and `Play-TheRoad.cmd`), now that the Eagle's Ascent is the game? It costs testing each release (R15) and its assets are in every download. |

## 14.3 Keeping this plan true

- When a value in [11-constants.md](11-constants.md) changes in code, change the table in the same commit.
- When a debt item is paid, move it to the changelog and delete the row.
- When a question is answered, replace the `[unknown]` label where it appears and delete the row here.
- The scope line at the top of [TECHNICAL_DOCUMENTATION.md](TECHNICAL_DOCUMENTATION.md) names the version the plan was last checked against.
- A section that describes an older version is kept as a record and says so in a line under its heading; its numbers are of its date. What the game is now is in the sections named for the Eagle's Ascent and for 0.5.5.
