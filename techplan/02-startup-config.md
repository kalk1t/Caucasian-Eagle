# 5. Startup and configuration

[← Index](TECHNICAL_DOCUMENTATION.md)

## 5.1 Startup sequence

[confirmed: `game/src/main.cpp`, `game/src/CaucasianEagleGame.cpp`, `game/src/EaglesAscentGame.cpp`, `engine/src/DOORWAYS/DoorwaysApplication.cpp`, `AppGame.cpp`]

1. `WinMain` (`game/src/main.cpp`) holds both games and registers one of them with `Doorways::RegisterDoorwaysGame`: `EaglesAscentGame` (the Eagle's Ascent) unless the road is asked for, then `Game`. `EaglesAscentRequested()` decides: `CAUCASIAN_EAGLE_ASCENT=1` or `--eagles-ascent` the Ascent; `CAUCASIAN_EAGLE_ASCENT=0`, `CAUCASIAN_EAGLE_ROAD=1`, `CAUCASIAN_EAGLE_PILOT=1` or `--road` the road; with none of them the Ascent (since 0.5). The two switches are cut from the command line before the engine reads it. Steps 2 and 4 describe the road's `Game`; the Ascent's own are in 5.1a.
2. Registration immediately calls `Game::Configure`, which sets the options that must be known before the engine starts:
   - `SceneId = "RoadToAmirani"`: the scene the engine loads
   - `SceneCollision = true`: the scene's walkable meshes and blockers rule movement
   - `WindowTitle = "Caucasian Eagle"`
   - `UserDataFolder = "CaucasianEagle"`: settings and saves go to `%LOCALAPPDATA%\CaucasianEagle`
3. `Doorways::RunDoorwaysApplication` parses the command line, initialises COM, creates the engine `App` and initialises it (window, Direct3D device, shaders, scene, physics, audio, UI).
4. On a normal launch (no validation mode on the command line) the engine calls `Game::Prepare`. It:
   - loads Nyxara's character bundle and replaces the engine's default player visual
   - sets the session options: Ctrl walk speed, Shift boost multiplier, the orbit camera numbers, and the list of engine actions whose keys the game reads itself
   - loads her body (`NyxaraKit::LoadBody`, bundle `MixamoV1`) and initialises `NyxaraKit` (effect meshes and textures)
   - initialises `AmiraniMountain` (sky, mountain, figures) and `Journey` (reads `Road.txt`, loads creature and prop models, reads `journey.sav`)
   - if the environment variable `CAUCASIAN_EAGLE_DEMO` is `1`, starts the scripted showcase
5. The start screen is the game's own (`GameSession().OwnStartScreen`, set in `Game::Prepare`): while the engine's main menu root would show, the engine builds no buttons for it and calls `Game::DrawStartScreen` every frame, which calls `StartScreen::Draw` (`StartScreen.cpp`). That draws the picture `assets/ui/Menu/StartScreen.png` (rendered in Blender by `art/ui/render_cover.py`, titled by `art/ui/build_start_screen.py`) scaled to cover the window, a panel at the left with five rows, and the makers' line along the bottom; it reads the keyboard and the mouse itself (the game's `Update` does not run on the start screen). **Begin / Continue** sets `StartRequest = Play` (the session starts in Moonlit Sanctuary, or at the last arena won if a save exists), **Settings** sets `StartRequest = Settings` (the engine's settings screens; Back returns), **Leave** sets `StartRequest = Exit`. **Guide** and **Credits** open `Guide::Draw` over the start screen (page 1 and the last page) without starting a session. `Menu*` fields are still set, so the engine's own Credits screen and menu would be right if `OwnStartScreen` were turned off.

If `Prepare` fails, the engine shows the error in a message box and exits with code 1.

## 5.1a The Eagle's Ascent's start (0.5.5)

[confirmed: `EaglesAscentGame::Configure`, `Prepare`, `ReadyAtStart` at `853d8a1`; the times from [08-testing.md](08-testing.md), 11.2h]

`EaglesAscentGame::Configure` sets `SceneId = "MapA_EaglesAscent"`, `SceneCollision`, `CameraStopsAtGround`, the window's title ("Caucasian Eagle - The Eagle's Ascent"), `UserDataFolder = "CaucasianEagle"` (the same settings as the road; a test gives another with `CAUCASIAN_EAGLE_USER_FOLDER`) and, for an unattended run, `UnattendedFrameRateLimit`.

`EaglesAscentGame::Prepare` loads everything before the start screen shows, in this order (each stage is written with its time to the file named by `CAUCASIAN_EAGLE_LOAD_LOG`: `LoadMark`):

1. The map's data (`EaglesAscent::Load`: `assets/Maps/EaglesAscent.txt` and the files beside it) and the creatures' file (`LoadCreatures`).
2. Her body (`NyxaraKit::LoadBody`, bundle `MixamoV1`) and her looks (`NyxaraLooks::Load`).
3. Her controls, shared with the road (`PrepareNyxaraControls`), then the Ascent's own: no flight ceiling, the run's pace, her real jump, `WalkOffLedges`, `SteepGroundBlocks`, her flying body, the far plane at 14,000 m.
4. The HUD's art, the detailed map's picture, the kit (`NyxaraKit::Initialize`), the map's models (`LoadModels`).
5. The jars' models, her souls' light (`NyxaraSouls`, design `SoulDesign`), the grass, the trees, the townspeople.
6. Her horses (the kinds of `RingHorse`, for the rings that have both stables), and her feet on the stair treads.
7. The test asked for by `CAUCASIAN_EAGLE_DEMO`, if any.
8. Her save (`LoadSave`), the creatures (`Journey::InitializeMountain`, `StartCreatures`), where she begins (the saved nest, `OwnSpawn`), `OwnDeath`, the game's own menu, settings window and start screen (`StartScreen::SetPlay` with the Ascent's words).
9. The sounds and the menu's music; her combo and her flair's switches.
10. `ReadyAtStart`: the groups around the way placed on the ground, the engine's steep walls and her flying body's solid found, the jars laid, her souls laid, the townspeople placed, her gear's look put on. Before 2026-11-28 this waited for the climb's first frame (the picture stood for some seconds after Play); `CAUCASIAN_EAGLE_LOAD_AT_PLAY=1` still does it so.

Measured on the development PC at 0.5.5 (`tools/load-test.ps1`): the start screen shows 19.1 s after the program starts (of it 3.3 s for laying the souls); the first frame comes 0.02 s after Play. There is no loading screen at 0.5.5: until the start screen shows, the window is blank. Since 0.5.6 there is one (5.1b).

## 5.1b The loading screen, and the window at the start (0.5.6, not released)

[confirmed: the engine's `DoorwaysLoading.h`, `App.cpp` (`App::Initialize`, `InitWindow`), `AppGame.cpp` (`ShowLoadingScreen`, `LoadingFrame`, `EndLoadingScreen`), `Renderer::BuildShaders`; the game's `StartScreen.cpp` (`DrawLoading`, `LoadingSteps`, `LoadingLine`), `EaglesAscentGame::Configure` and `Prepare`, `Game::Configure` and `Prepare`; the times from [08-testing.md](08-testing.md), 11.2i]

The owner, 2026-11-29: "when .exe file is running everything loads but we see white frozen two windows one full screen and one its normal client before it gets full screen and i want the loading screen and loading bar when .exe file is starting", and: "also the game doesnt start with right resolution and it needs to be fixed also".

Until 0.5.5 the engine showed its window as soon as it was made, at the engine's first size (1280 x 720 of client), built its renderer, loaded the scene and prepared the game, and only then read the player's settings and gave the window their mode and size: an empty window at the first size, then an empty one at its own, for as long as the start took (19 s).

Both games now set `GameSession().LoadingScreen` in `Configure` (`CAUCASIAN_EAGLE_LOADING_SCREEN=0`: not, the start as it was) and give `LoadingSteps` (`StartScreen::LoadingSteps`). With it the engine:

1. makes its window without showing it (`InitWindow`) and its Direct3D device (`Renderer::Initialize`);
2. reads and applies the player's settings at once (`InitializeSettings`: before the renderer's long builds; without a loading screen it comes after them, as ever), so that the window has its settings' mode, size and place before it is seen. At a new player's first start (no settings file, and none older to take them from: `DoorwaysSettingsService::FreshPlayer`) a game that asks for it (`GameSession().FirstStartWholeScreen`, both games since 0.5.6) has its settings made the whole screen (`Borderless`, at the screen's own size) before they are applied, so the window is first seen so and the new settings file says so; not in a test's own settings folder unless `CAUCASIAN_EAGLE_FIRST_START=whole` (`tools/load-test.ps1 -FirstStart`), nor in the engine's display check or an interface fixture;
3. draws a first loading frame and only then shows the window (`ShowLoadingScreen`): it is never seen empty, and never at another size than its own;
4. goes on with its start, each part a named step (`BeginLoadingStep`: the engine's stages, then the game's own in `Prepare`, "ascent: map" to "ascent: last", or "road: nyxara" to "road: journey"). The shaders are compiled on a worker thread while the loading screen is drawn (`Renderer::BuildShaders`); inside the long steps `LoadingTick` is called often (the loaders' great reads through `AssetReadTick`; the game's loops that lay the souls and the jars, read the trees and place the groups around the way), and a tick lets the window answer Windows and draws the loading screen again once a frame's time has gone by;
5. ends it when the game is prepared (`EndLoadingScreen`): this start's step times are written to `StartTimes.<scene>.txt` beside the settings, and the start screen shows.

How far the start has come (`LoadingProgress`, 0 to 1) is reckoned from how long each step took the last time the program started on that computer (the file of step 5), or the first time from the game's table (`StartScreen::LoadingSteps`: measured 2026-11-29 with a warm disk, 15.5 s in all for the Ascent, 8 s for the road). A step goes on evenly through its time and waits at its end if it takes longer; the bar never goes back. `IDoorwaysGame::DrawLoadingScreen` (both games: `StartScreen::DrawLoading`) draws the start screen's picture and panel, LOADING, the bar and a line of what is being made ready (`LoadingLine`: the engine, the mountain, Nyxara, the trees, the creatures, the souls). While it shows, the window's procedure takes no key and no click (`MainWndProc`).

Measured on the development PC (2026-11-29 and 30, `tools/load-test.ps1`, the Eagle's Ascent): at a new player's first start (`-FirstStart`, build 15) the window is first seen 0.44 to 0.46 s after the program starts, 1920 x 1080 at 0,0, the whole screen, with the loading screen in it, and the settings file it makes says `WindowMode=Borderless` (its window's size kept at 1280 x 720 for when a window is chosen); with a copy of the owner's settings (`Borderless`) 0.43 to 0.44 s after it, the same, and the loading screen's own pictures are 1920 x 1080 from the first; with settings for a window of 1280 x 720 (a test's own folder), 0.43 to 0.46 s after it, 1296 x 759 in all at 312,136 on a screen of 1920 x 1080. The start screen shows 15.5 to 17.5 s after the start (until 0.5.5 the window stood empty for about 19 s); 281 to 305 loading frames are drawn, 30 a second at most, and the longest wait between two is 0.57 to 0.68 s (while Nyxara's body is read).

## 5.2 Configuration surfaces

| What | Where | How it changes | Notes |
|---|---|---|---|
| Game identity, start scene, hero bundle, camera, movement tuning | `game/src/GameConstants.h` | Edit and rebuild | Listed in [11-constants.md](11-constants.md) |
| Skill timings, damage, cooldowns, enemy stats | `game/src/NyxaraKit.cpp`, `NyxaraKit.h` | Edit and rebuild | Listed in [11-constants.md](11-constants.md) |
| Key bindings for her skills (F, Q; V and C only where `SetSkillsVC(true)` is called: the Character Lab), her wing shield (E), mouse buttons, A / D steering, Space | `NyxaraKit::ReadKeys` in `game/src/NyxaraKit.cpp` | Edit and rebuild | Read with the engine's `IsDoorwaysKeyDown` (keyboard, mouse, or the controller button bound to the key); not yet rebindable by the player |
| The Eagle's Ascent's own keys (M, Tab, I, Esc, Backspace, R, Z, G, H) | `EaglesAscentGame::Update` | Edit and rebuild | |
| Movement keys (WASD, Space, Ctrl, Shift) | Engine input map defaults; the game offers no rebinding | Fixed | Engine-owned |
| Window (the whole screen at a new player's first start, since 0.5.6), vertical sync, the most frames a second (30, 60, 120, no limit; 60 at first), shadows, volumes, mouse speed, reversed look, the camera free or locked (0.5.6; free at first), interface size, frame counter | The game's settings window (`Settings.cpp`), through `GameSession().Settings` | Player setting, stored by the engine in `%LOCALAPPDATA%\CaucasianEagle\PlayerPreferences.ini` | Game shows and asks; engine validates, applies, saves [confirmed: `engine/src/DOORWAYS/AppSettings.cpp` `UpdateGameSettings`] |
| Character save | `%LOCALAPPDATA%\CaucasianEagle\CharacterSnapshot.txt` | Written by the engine | Engine progression system; the game adds nothing to it |
| Journey save | `%LOCALAPPDATA%\CaucasianEagle\journey.sav` | Written by the game after every arena and chest | Delete it, or hold F9 in the game, to start again ([05-data.md](05-data.md), 8.4) |
| The Eagle's Ascent's save | `%LOCALAPPDATA%\CaucasianEagle\eagles-ascent.sav` | Written by the game with H in an Eagle Nest, and when her souls give her a gear | "A new climb" in her menu starts again ([05-data.md](05-data.md), 8.4) |
| Journey tuning (creature health and damage scales, rewards, draw distances) | `game/src/GameConstants.h`, journey block | Edit and rebuild | [11-constants.md](11-constants.md), section J |
| Creatures, rosters, waves, story text | Tables at the top of `game/src/Journey.cpp` | Edit and rebuild | |
| The road itself (route, regions, arenas, scenery) | Tables at the top of `art/world/build_world.py` | Rerun the world build ([03-workflows.md](03-workflows.md), 6.10) | |
| The Eagle's Ascent's tuning (her gears, souls, jars, paces, flight, horses, townspeople, towers, creatures on the mountain) | `game/src/GameConstants.h`, `EaglesAscent.h`, `EaglesAscentGame.h`, `NyxaraKit.cpp`, `NyxaraHorse.cpp`, `CityFolk.h`, `Journey.cpp` | Edit and rebuild | [11-constants.md](11-constants.md), the sections on the Eagle's Ascent |
| The Eagle's Ascent's mountain (the way, the rings, the caves, the cities, the towers, the trees) | The Map Lab's builder (`testing/MapLab/build_mountain.py` and its parts; not in git) | Build the map in the Map Lab, then `tools/map-to-game.ps1` ([03-workflows.md](03-workflows.md)) | The map's files in the game say "do not edit" |
| The Eagle's Ascent's creatures (which groups, where) | `art/map/ascent_creatures.py` | Run it (`tools/map-to-game.ps1` does, with each map) | Writes `assets/Maps/EaglesAscent.creatures.txt` |
| Test variables | The road: `CAUCASIAN_EAGLE_DEMO`, `_PILOT`, `_SPEED`, `_START`, `_VISTA`. The Ascent: `CAUCASIAN_EAGLE_DEMO=1` to `19` and the switches of 5.3 | Environment | Development only ([03-workflows.md](03-workflows.md), 6.6 and 6.11; [08-testing.md](08-testing.md), 11.1) |

There is no game configuration file yet. Moving tuning values out of code into data is milestone M4 ([milestones](../milestones/README.md)).

## 5.3 Command line and environment

| Input | Effect | Owner |
|---|---|---|
| (none) | Normal launch: main menu, then play | Game |
| `--road` (command line) or `CAUCASIAN_EAGLE_ROAD=1` | Since 0.5: the road of 0.4 (`Game`); without it `CaucasianEagle.exe` starts the Eagle's Ascent (`EaglesAscentGame`; `CAUCASIAN_EAGLE_ASCENT=0` and `CAUCASIAN_EAGLE_PILOT=1` also give the road). The switch is taken out before the engine reads its command line |
| `CAUCASIAN_EAGLE_DEMO=1` (environment) | (On the road, with `--road`; on the Ascent its own smoke run.) Scripted showcase: starts play without the menu and drives the kit from a fixed 30-second timeline; does not need window focus. Used for automated captures. | Game [confirmed: `NyxaraKit::ReadKeys`] |
| Engine validation modes (`--ui-preview`, `--interface-validation`, and others) | Engine self-tests. The game is not prepared in these modes. Access to some modes depends on the engine's access build. | Engine [confirmed: `DoorwaysApplication.cpp`] |

**The Eagle's Ascent's environment switches** (all development only; none is needed to play) [confirmed: the `Env(...)` reads of `EaglesAscentGame.cpp` and the files named, at `853d8a1`]:

| Switch | Effect |
|---|---|
| `CAUCASIAN_EAGLE_DEMO=1` ... `19` | One of the nineteen unattended tests (19, the camera's lock, since 0.5.6) ([08-testing.md](08-testing.md), 11.1). Each has its own switches: `_TOUR_FINISH`, `_TOUR_SHOTS`, `_WAYS_DASH`, `_BOSS`, `_BOSS_SECONDS`, `_BOSS_EVERY`, `_BOSS_FIGHT`, `_BOSS_KEYS`, `_CAMERA_EVERY`, `_CAMERA_WALK`, `_SIDE_EVERY`, `_SIDE_FROM`, `_SIDE_TO`, `_SIDE_FILM`, `_SIDE_FILM_EVERY`, `_SIDE_TRACE`, `_SIDE_AHEAD`, `_SIDE_JOG`, `_SIDE_DASH`, `_SOUL_EVERY`, `_SOUL_FROM`, `_RIDE_SHOTS`, `_TOWERS`, `_CLIMB_CAREFUL` |
| `CAUCASIAN_EAGLE_MAP_LOG=<file>` | Where a test writes its evidence (default: `eagles-ascent-evidence.tsv`, where the engine's `ResolveDoorwaysRuntimePath` puts it). A test that saves writes its own save beside it (`tour.sav`, `ways.sav`, `boss.sav`, `camera.sav`, `side.sav`, `soul.sav` and so on), never the player's |
| `CAUCASIAN_EAGLE_USER_FOLDER=<name>` | Another folder under `%LOCALAPPDATA%` for settings and saves, so that a test leaves the player's alone |
| `CAUCASIAN_EAGLE_ASCENT_SAVE=<file>` | The save file to read and write in place of the player's (`tools/play-eagle.ps1` makes one in Temp to begin at a nest) |
| `CAUCASIAN_EAGLE_START=<station>`, `CAUCASIAN_EAGLE_GEAR=<0..3>` | Begin at that station; her gear set over her save (`tools/play-gear.ps1`) |
| `CAUCASIAN_EAGLE_FRAME_LIMIT=<n>` | An unattended run held to n frames a second (-1: the player's own setting) |
| `CAUCASIAN_EAGLE_LOAD_TEST=1`, `CAUCASIAN_EAGLE_LOAD_LOG=<file>`, `CAUCASIAN_EAGLE_LOAD_AT_PLAY=1` | The start as a player's: Play pressed 3 s after the start screen shows, 12 s of the climb, then out, each stage's time written to the log (`tools/load-test.ps1`); the last one loads at Play, as before 2026-11-28 |
| `CAUCASIAN_EAGLE_LOADING_SCREEN=0`, `CAUCASIAN_EAGLE_LOADING_SHOTS=<folder>` | 0.5.6: no loading screen (the start as it was until 0.5.5: the window shown at once, the settings applied last); pictures of the loading screen, its own frames, as its bar passes 0, 25, 50, 75 and 97 in a hundred (`tools/load-test.ps1 -Shots`) |
| `CAUCASIAN_EAGLE_CAMERA_LOCK=1`, `=0` | 0.5.6: the camera locked, or free, whatever the settings say (`NyxaraKit::SetCameraLock`), so that a test played as a player (the souls' test, the towers' test) can be run with it locked |
| `CAUCASIAN_EAGLE_START_SHOT=<file.bmp>`, `CAUCASIAN_EAGLE_START_SHOT_AFTER=<seconds>` | 0.5.6, both games: the start screen as drawn so many seconds after it first shows (6; with the guide or the settings window open in it: `CAUCASIAN_EAGLE_GUIDE`, `CAUCASIAN_EAGLE_SETTINGS=1` and `CAUCASIAN_EAGLE_SETTINGS_KEYS`), written there, the program's own frame; then the program ends (`tools/start-shot.ps1`) |
| `CAUCASIAN_EAGLE_FRAME_TIMES=<file>`, `CAUCASIAN_EAGLE_SLOW_MS=<ms>` | Each frame's time written (`tools/fps-test.ps1`); every frame made that much longer (a slow computer's frames) |
| `CAUCASIAN_EAGLE_CREATURES=0`, `_FOLK=0`, `_HORSES=0`, `_GAME_TREES=0`, `_GRASS=0`, `_TREES=0` | None of the creatures, the townspeople, her horses, the drawn trees, the grass; `_TREES=0` reads the trunks and holds no one |
| `CAUCASIAN_EAGLE_TREE_WIND` | How much the Eagle's Ascent's trees move in the wind (0.5.6): `0` none (before/after pictures), `1` as made (not set), up to `4` |
| `CAUCASIAN_EAGLE_STEEP_WALLS=0`, `_ROCK_RULES=0`, `_LONG_STEPS=0`, `_SOUL_PUT=0`, `_FLIGHT_BODY=0`, `_JUMP_CLIMB=0`, `_PIVOT_LAG=0`, `_CAMERA_OLD=1` | A rule switched off, or the old one back, for a test's baseline: the engine's steep walls, the map's rock rules, long steps gone over in short ones, her soul's way back kept off the map's rules, her flying body, the jump up a slope, the camera pivot's limit, the camera of before 0.5.3 |
| `CAUCASIAN_EAGLE_NYXARA_FLAIR=0`, `=third`, `=blue` | Her light and combo as before her flair; each gear's flowing third alone; before her first gear SKY WHEEL in her own blue |
| `CAUCASIAN_EAGLE_MOUNTAIN_VIEW=1` | The mountain in 3D open at the start, turning by itself |
| `CAUCASIAN_EAGLE_HERO=<name>`, `CAUCASIAN_EAGLE_GUIDE=<page>` | Another of her bundles under `Characters/Nyxara`; the guide held open at that page on the start screen (both games) |
| `CAUCASIAN_EAGLE_NYXARA_LOG=<file>`, `_NYXARA_KEYS="<seconds>:<key>,..."`, `_NYXARA_FINISHER=<n>` | The kit's own: what she does written every 0.1 s; keys pressed in an unattended run; that finishing kill every time |

The sources name about ninety `CAUCASIAN_EAGLE_` variables in all; the rest belong to the road's test pilot and to the kit's own checks and are not listed here.

## 5.4 Files written at run time

| Path | Content | Written by |
|---|---|---|
| `%LOCALAPPDATA%\CaucasianEagle\PlayerPreferences.ini` | Player settings (since 0.5.6 `CameraLock` among them) | Engine |
| `%LOCALAPPDATA%\CaucasianEagle\StartTimes.MapA_EaglesAscent.txt`, `StartTimes.RoadToAmirani.txt` | 0.5.6: how long each step of the last start took, a line each, for the next start's loading bar (5.1b). Deleting one only makes the next bar go by the game's own table | Engine (`App::EndLoadingScreen`) |
| `%LOCALAPPDATA%\CaucasianEagle\DeveloperSettings.ini` | Developer-only settings | Engine |
| `%LOCALAPPDATA%\CaucasianEagle\CharacterSnapshot.txt`, `.lock` | Character progression save and its single-instance lock | Engine |
| `%LOCALAPPDATA%\CaucasianEagle\eagles-ascent.sav` | The Eagle's Ascent's save ([05-data.md](05-data.md), 8.4) | Game (`EaglesAscentGame::WriteSave`) |
| `%LOCALAPPDATA%\CaucasianEagle\journey.sav` | The road's save | Game (`Journey::Save`) |
| A test's evidence file, its pictures and its own save | Only in an unattended test: where `CAUCASIAN_EAGLE_MAP_LOG`, `CAUCASIAN_EAGLE_TOUR_SHOTS`, `CAUCASIAN_EAGLE_LOAD_LOG` and `CAUCASIAN_EAGLE_FRAME_TIMES` say | Game |

In play nothing is written into the install folder, so the game can be installed to a read-only location [inferred from the paths above; an installed copy has not been tested].
