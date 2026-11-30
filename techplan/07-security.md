# 10. Security and privacy

[← Index](TECHNICAL_DOCUMENTATION.md)

Caucasian Eagle is an offline single-player game. Its security surface is small; this page records it so it stays small on purpose. Written for 0.1; checked again for 0.5.5 on 2026-11-29 (game `853d8a1`, engine `a1a95e6`).

## 10.1 What the game does and does not do

| Area | At 0.5.5 | Evidence |
|---|---|---|
| Network | The game code opens no connections | [confirmed: no socket, HTTP, WinINet, WinHTTP or `ShellExecute` use in `game/src` at `853d8a1`] |
| Accounts, telemetry, analytics | None | [confirmed: `game/src`] |
| Engine menu items "Website" and "Forum" | In the engine's main menu, which the game does not show: with `OwnStartScreen` the engine's main menu root is neither built nor drawn. What the items open has not been checked | [confirmed: `DoorwaysGameSession::OwnStartScreen` in `DoorwaysGame.h`; the items themselves unknown] |
| Files written | In play only under `%LOCALAPPDATA%\CaucasianEagle\`: the engine's settings, the road's `journey.sav`, and the Ascent's `eagles-ascent.sav`, written only when she saves at an Eagle Nest; since 0.5.6 also the start's step times (`StartTimes.<scene>.txt`, written by the engine as each start ends and read at the next for its loading bar: a line is taken only if it is a number from 0 to 3,600 and a name, at most 256 lines, so a spoilt file can only make the bar go wrongly). Nothing is written into the game's own folder in play | [confirmed: `engine/src/DOORWAYS/DoorwaysSettingsPaths.cpp`, `Journey::Save`, `EaglesAscentGame::LoadSave` and `WriteSave`; every `ofstream` in `game/src` at `853d8a1` is one of these or belongs to a test or a development switch (below)] |
| Files read as data | The road: `assets/Compiled/World/Road.txt` and `journey.sav`, both parsed with stream extraction into fixed fields; values are clamped (`Journey::Load`), a bad save is ignored. The Ascent: the map's own files (`assets/Maps/EaglesAscent.txt`, `.heights`, `.trees`, `.plants`, `.creatures.txt`), the tree library's list, her looks' list, and `eagles-ascent.sav`. The save is read word by word: a word it does not know skips its line, a nest's number that is no nest of the map becomes the shore, her gear, souls and potions are clamped (`AscentGrowth::Clamp`), and a save written under older rules (below 4) is not used: the climb starts again. The other files are the game's own, in its own folder; their readers were not examined against altered files | [confirmed: `Journey::LoadRoad`, `Journey::Load`, `EaglesAscentGame::LoadSave`; the map's readers [unknown]] |
| Environment variables | About ninety development and test switches (`CAUCASIAN_EAGLE_...`; [02-startup-config.md](02-startup-config.md), 5.3). Some name a file or a folder the game then writes: a test's evidence (`CAUCASIAN_EAGLE_MAP_LOG`; without it a test writes `eagles-ascent-evidence.tsv` in the game's folder), a save of its own (`CAUCASIAN_EAGLE_ASCENT_SAVE`), a test's pictures, the logs of her kit. They give nothing beyond the rights of whoever starts the game. An unattended run never writes the player's save: the road's test pilot cannot save, and the Ascent's `WriteSave` returns at once unless the run was given a save of its own | [confirmed: `Journey::Initialize`, `Journey::Save`, `EaglesAscentGame::WriteSave`] |
| Administrator rights | Not needed to run, nor to install: the installer is per user (`PrivilegesRequired=lowest`, into `%LOCALAPPDATA%\Programs\Caucasian Eagle`) | [confirmed: `tools/installer/CaucasianEagle.iss`; inferred for running: user-profile writes only] |
| Input | Keyboard, mouse and controller state, read while the game owns input through the engine's `IsDoorwaysKeyDown` (the key, or the controller button bound to it; [06-engine-interface.md](06-engine-interface.md), 9.5a) | [confirmed: `NyxaraKit::ReadKeys`, `EaglesAscentGame::Press`] |

## 10.2 Secrets

- The Meshy API key used to generate art is **never** stored in this repository. `art/tools/meshy.py` reads it from the environment (`MESHY_API_KEY`), and the `make_*.py` scripts under `art/*/meshy` say the same of theirs [confirmed by scanning the tracked files for key patterns before the first commit, and again at `853d8a1` on 2026-11-29: no file holds a string of a Meshy key's form]. Hyper3D Rodin (her looks) is ordered through its own command-line program (`art/nyxara/looks/rodin_order.py` runs `hyper3d`): no key of it is in a script.
- `art/tools/task_log.jsonl` (task ids and download links; before 2026-11-17 `art/nyxara/meshy/task_log.jsonl`) and every `meshy/out` folder are ignored by git.
- **Request records hold signed links.** The requests sent to Meshy are kept in git (`art/*/meshy/req/*.json`). The record of a model made from a picture names that picture by a signed link (`image_url` on `assets.meshy.ai`, with `Expires`, `Signature` and `Key-Pair-Id`): whoever has the link can fetch the picture until the link expires, a few days after it was made. Everything pushed to GitHub is to be treated as published, so the rule is to cut the link's query string out of a record before it is committed. At `853d8a1` 24 records still have theirs: 11 in `art/monsters/meshy/req`, 3 in `art/mountain/meshy/req` and 4 in `art/props/meshy/req` (expired 2026-11-14), and 6 in `art/horses/meshy/req` (they expire 2026-11-30) [confirmed: a search of the tracked files, 2026-11-29]. The pictures are concept art of creatures, props, the mountain's figures and horses. No API key is in a link; its path carries two identifiers of Meshy's, and what they name was not examined.
- No signing certificate exists yet (the owner gets one at 1.0.0). When one is obtained it must stay outside the repository ([09-build-package-release.md](09-build-package-release.md)): `tools/release/signing.local.json`, `*.pfx` and `*.p12` are ignored by git, and `tools/release/signing.template.json` names only a mode, a certificate's thumbprint or Microsoft Artifact Signing's two files, and a timestamp address.

## 10.3 Release integrity

| Item | Status |
|---|---|
| Code-signed executable and installer | Not done: releases stay unsigned until version 1.0.0 (the owner's decision, 2026-11-20), so Windows SmartScreen warns. The tools are in place since 0.5.1 (`tools\package.ps1 -Sign`, `tools\release\Sign-Files.ps1`); what is missing is the owner's signing identity (risk R3). |
| Checksums published with each release | Done since v0.3.0: `tools/package.ps1` writes a `.sha256` file for the zip and for the Setup file; both are attached to the release. |
| The release gate | `tools\release\Test-Release.ps1`, since 0.5.1, run after packaging and again after publishing: the versions, each `.sha256` against its file, that the package holds no program but the game, Microsoft's three runtime DLLs and `Play-TheRoad.cmd`, the signatures (`-AllowUnsigned` reports ours instead of failing), `-Scan` a Defender scan of copies, `-Published` every download link of the GitHub release against its listed size and checksum ([09-build-package-release.md](09-build-package-release.md), 12.4). A version, once published, is never changed. |
| Engine diagnostics and validation modes disabled for players | The engine has an access model (player / developer audiences). How a release build is locked to the player audience has not been verified for the game. [unknown] |

## 10.4 Third-party content and licences

| Item | Source | Note |
|---|---|---|
| Nyxara's body, skeleton and 31 clips | Built from Mixamo downloads (`art/nyxara/blender/build_from_mixamo.py`), since 0.5 | Mixamo's terms for a sold game are not recorded in the repository [unknown]. The bodies before (`EagleV1` to `EagleV3`: Meshy parts assembled in Blender; `RodinV1`) are in git and not in the package |
| Her looks (the wings, swords and armour of her gears) | Hyper3D Rodin models, put together by `art/nyxara/looks` (its `README.md`, `GENERATIONS.tsv`) | Terms not recorded [unknown] |
| Creatures, props, the figures on the mountain, her horses, the stables, the towers, the cities' buildings, the townspeople (their skeletons and moves too) | Generated with Meshy under the author's account (`art/*/meshy`) | Licence terms depend on the Meshy plan in force when generated. [unknown: not recorded in the repository] (risk R5) |
| The trees' and ground plants' pictures | Photo sets of ambientCG and Poly Haven, all CC0 1.0 | Each set is listed in `art/trees/LICENSES.md`; no credit is required, the authors are credited there anyway. The trees' shapes are grown by the project's own code (`art/trees`) |
| Sounds, music and spoken lines | Made by the project's scripts (`art/sounds`): synthesised effects and music; the voices are Windows' own ("Microsoft David", "Microsoft Zira") | Placeholders (debt D10). Whether Windows' voices may be shipped in a sold game is not recorded [unknown] |
| The start screen's picture | A finished painting, scaled by `art/ui/set_start_screen.py`; its source file is in the Map A package (`art/map/MapA_MapLab_Package/references/background.png`), which is not in git | Where the painting came from is not recorded in the repository [unknown] |
| Visual C++ runtime (`msvcp140.dll`, `vcruntime140.dll`, `vcruntime140_1.dll`) | Microsoft, from the Visual Studio redistributable folder | Shipped beside the executable since 0.3.0; they keep Microsoft's signatures |
| DirectX Tool Kit | Microsoft, MIT licence | Restored by NuGet, linked statically |
| Fonts and UI artwork | Engine assets (`engine/assets/ui`) | Licence recorded in the engine repository, not re-checked here [unknown] |

A licence and credits file for the shipped game is part of M6: at 0.5.5 the repository has none (no licence file in its root).
