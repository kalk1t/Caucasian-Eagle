# 4. Architecture

[← Index](TECHNICAL_DOCUMENTATION.md)

## 4.1 Two projects, one executable

```mermaid
flowchart LR
    subgraph game["Caucasian-Eagle repository"]
        main["main.cpp<br/>WinMain"]
        mod["EaglesAscentGame (the Eagle's Ascent)<br/>or Game (the road, --road)<br/>IDoorwaysGame"]
        kit["NyxaraKit<br/>combat, enemies, effects"]
        hud["NyxaraHud<br/>gameplay HUD"]
        const["GameConstants.h"]
    end
    subgraph engine["engine/ submodule (Doorways-D3D11)"]
        api["DoorwaysGame.h<br/>session options + callbacks"]
        app["DoorwaysApplication<br/>App"]
        sys["Renderer, WorldRenderer,<br/>Camera, Movement, Input,<br/>Combat, UI, Audio, Physics"]
    end
    main -->|RegisterDoorwaysGame| api
    main -->|RunDoorwaysApplication| app
    app -->|Configure / Prepare / Update / Draw / DrawHud| mod
    mod --> kit
    mod --> hud
    mod -->|sets options| api
    sys -->|reads options| api
    kit -->|drives| sys
```

- The game is **one executable**, `CaucasianEagle.exe`. It contains the game code and the whole engine, linked statically [confirmed: `game/CaucasianEagle.vcxproj` `ProjectReference` to `DoorwaysEngine.vcxproj`].
- Since 0.5 the executable holds **two games**, and one of them runs: `main.cpp` registers `EaglesAscentGame` (the Eagle's Ascent, `EaglesAscentGame.cpp`) unless the road of 0.4 is asked for, then `Game` (`CaucasianEagleGame.cpp`). The road is asked for by `--road` on the command line, `CAUCASIAN_EAGLE_ROAD=1`, or the road's test pilot (`CAUCASIAN_EAGLE_PILOT=1`); `--eagles-ascent` and `CAUCASIAN_EAGLE_ASCENT=1` still ask for the Ascent [confirmed: `main.cpp`, `EaglesAscentRequested` in `EaglesAscentGame.cpp`]. Both use the same `NyxaraKit`, `NyxaraHud`, `Journey` (the creatures), `Settings`, `StartScreen` and `Guide`.
- The engine owns the window, the frame loop, rendering, physics, input and audio; the menus are drawn by the game (4.2). The game is called at fixed points in that loop: the functions of `IDoorwaysGame` (ten at 0.5.5; an eleventh in 0.5.6, `DrawLoadingScreen`; [06-engine-interface.md](06-engine-interface.md), 9.2) [confirmed: `engine/src/DOORWAYS/DoorwaysGame.h`].
- The engine source never names the game. Everything the game needs is expressed as a generic option or callback in `DoorwaysGame.h` [confirmed at engine `a1a95e6`: no code in `engine/src`, `engine/Source`, `engine/Tools` names the game or Nyxara; four comments do (`DoorwaysPhysicsSystem.cpp`, `DoorwaysRuntimeScene.h`, `EnvironmentSettings.h`, `RendererTerrain.cpp`), where an option was made for this game].

## 4.2 Who owns what

| Concern | Owner | Notes |
|---|---|---|
| Window, device, swap chain, frame loop | Engine | `App` |
| Scene loading, collision, physics | Engine | Game only names the scene (`DoorwaysGameSession::SceneId`: `StartSceneId` on the road, `AscentSceneId` on the Ascent) |
| Player movement, jump, flight | Engine | Game adjusts it through session options (walk speed, boost, impulse, hold-facing) |
| Camera | Engine | Game supplies orbit-rig numbers |
| Player health, damage intake | Engine `CombatSystem` | Game deals damage to the player only through `CombatSystem::ApplyIncomingDamage` |
| Skeletal animation playback | Engine | Game selects clips through the clip override and travel override hooks |
| Hero character assets | Game | `game/assets/Compiled/Characters/Nyxara/MixamoV1` since 0.5 (`HeroBundle`; `EagleV1` in 0.1 to 0.3, `EagleV3` in 0.4) [confirmed: `GameConstants.h` at the tags] |
| Skills, combos, cooldowns, hit timing | Game | `NyxaraKit` |
| Enemies, bosses, chests, arenas, story cards, the ending, the journey save | Game | `Journey`; creatures live in the kit's enemy slots, they are not engine monsters. On the Ascent `Journey` gives only the creatures (its mountain part); the rest is `EaglesAscentGame`'s |
| Where the player may walk | Engine physics, with the game's scene collision (`SceneCollision`) | `Journey::Leash` adds the gates and the soft road edge |
| Visual effects | Game | Meshes built in code, textures from `Effects/Nyxara` |
| Gameplay HUD | Game | `NyxaraHud`; replaces the engine's text HUD during play |
| Menus, settings | Game (drawing and input), engine (applies and saves the values) | Start screen `StartScreen.cpp`, her menu `Journey::DrawPause`, settings window `Settings.cpp`; `DoorwaysGameSession::OwnStartScreen`, `OwnPauseMenu`, `OwnSettings` |
| Growth window (crystals, evolutions, training, potions) | Game | `Growth.h/.cpp`; replaces the engine inventory, whose key the game suppresses. The road's; on the Ascent her window is `AscentGrowth` (below) |

**On the Eagle's Ascent (0.5.5)** the split is the same; the game's side is larger [confirmed: `EaglesAscentGame.cpp` at `853d8a1`; the parts are described in [04-components.md](04-components.md), 7.7]:

| Concern | Owner | Notes |
|---|---|---|
| The mountain: scene, render mesh, collision | Engine loads and draws `MapA_EaglesAscent`; the Map Lab builds it | The game reads the map's own data beside it (`EaglesAscent`: `Maps/EaglesAscent.txt`, `.heights`, `.trees`, `.plants`) |
| Where she may walk | Engine physics on the map's collision; steep faces of it are walls (`SteepGroundBlocks`) | The game adds the map's rules after the engine's move: `EaglesAscent::PutHere` (rock, cave walls, trees' trunks), `KeepOutOfRock`, the towers' stairs (`TowerStairs`), and the safety nets of `EaglesAscent::Air` (the sea, inside the mountain, far from the way) |
| Flight | Engine free flight, set by session options (`FreeFlight...`) | The game: the take-off and her wings' seconds (`NyxaraKit`), her pose in the air (`NyxaraFlight.h`), her body against the map (`FlightBodyRadius`, `FlightBodyMiddle`) |
| Her horses | Game | `NyxaraHorse`, `NyxaraRide.h`: the game moves horse and rider along the map's `ring` records |
| Creatures and bosses | Game | `Journey`'s mountain part, placed by `Maps/EaglesAscent.creatures.txt`; woken and put to sleep by `EaglesAscentGame` |
| Her souls, her gears, her window (I) | Game | `AscentSouls` (those that stand about), `Wayside` (the jars), `NyxaraSouls` (how they look), `AscentGrowth` (gears and the window), `NyxaraLooks` (what she wears) |
| Townspeople | Game | `CityFolk` |
| Trees, ground plants, grass | Game | `AscentTrees`, `AscentGrass.h`: drawn by the game, not part of the engine's scene |
| The two maps | Game | `MountainView.h` (M, the mountain in 3D), `AscentMap` (Tab, the detailed map) |
| Saving and death | Game | `eagles-ascent.sav`, written only at an Eagle Nest (`SaveHere`); with `OwnDeath` the engine shows no panel and the game sets her back in her nest (`RollBack`) |
| The start, shown (0.5.6) | Engine: the window first seen at its settings' size with a loading screen in it, the start's steps timed, the window kept answering (`DoorwaysLoading.h`) | The game says it has one (`LoadingScreen`), names its own steps and draws it (`StartScreen::DrawLoading`); [02-startup-config.md](02-startup-config.md), 5.1b |
| The camera (0.5.6: free or locked) | Engine: the orbit camera, the mouse's and the right stick's look, the player's choice kept (`CameraLock`) | What locked means is the game's: `NyxaraKit::UpdateLock` turns her by the mouse's turn of the view (`LookTurnedYaw`) and keeps the view on her back; [04-components.md](04-components.md), 7.8 |
| Start screen, her menu, settings, guide | Game | `StartScreen.cpp`, `EaglesAscentGame::DrawMenu`, `Settings.cpp`, `Guide.cpp` |

## 4.3 Frame order

One frame of play, in order [confirmed: `engine/src/DOORWAYS/App.cpp`, `AppGame.cpp`]:

1. Engine reads input and updates UI.
2. `Game::ScaleFrameTime` returns the simulation step. The kit returns 6% of real time during hit-stop.
3. Engine applies respawn, then calls `Game::Update`. The kit reads keys, starts or cancels actions, fires hits, moves enemies and effects, and sets the animation clip override and session options (impulse, hold-facing, camera shake).
4. Engine moves the player (reading those options), samples animation, updates the camera.
5. Engine draws the world, then calls `Game::Draw` for the mountain, creatures, props and effects.
6. Engine draws the HUD: `Game::DrawHud` draws the game HUD and returns true, so the engine's text HUD is skipped.

This is the road's frame. The Ascent's has the same six steps; what its `Update` and `Draw` do, in order, is in [04-components.md](04-components.md), 7.7 ("A frame of the climb"). Two more calls belong to the frame: `DrawShadowCasters` (the game's own models into the shadow map; the Ascent's) and, before play, `DrawStartScreen` ([06-engine-interface.md](06-engine-interface.md), 9.2).

## 4.4 Runtime layout

The engine finds its content by walking up from the executable until a folder contains both `assets/shaders` and `assets/Compiled/Scenes` [confirmed: `engine/src/DOORWAYS/DoorwaysRuntimePathResolver.cpp`]. The game therefore runs from a self-contained **stage folder**:

```
build/stage/CaucasianEagle/
├── CaucasianEagle.exe
└── assets/
    ├── shaders/  ui/  textures/  models/   from engine/assets
    ├── Compiled/                     engine/assets/Compiled, then game/assets/Compiled on top
    └── Maps/  Trees/  sounds/  textures/  ui/   the rest of game/assets, on top
```

The package (zip and installer) has the same layout, but is assembled fresh from the two repositories and not copied from the stage, which keeps files of older builds ([09-build-package-release.md](09-build-package-release.md), 12.4).
