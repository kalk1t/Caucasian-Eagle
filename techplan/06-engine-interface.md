# 9. Engine interface

[← Index](TECHNICAL_DOCUMENTATION.md)

The whole contract between the game and the engine is one engine header, `engine/src/DOORWAYS/DoorwaysGame.h`, plus the entry point in `DoorwaysApplication.h`. The engine side is documented in the engine repository (`engine/techplan/06-game-interface.md`). This page records how Caucasian Eagle uses it.

## 9.1 Entry point

| Call | From | Purpose |
|---|---|---|
| `Doorways::RegisterDoorwaysGame(IDoorwaysGame*)` | `main.cpp` | Registers the game; calls `Configure` at once |
| `Doorways::RunDoorwaysApplication(HINSTANCE, PSTR)` | `main.cpp` | Runs the engine; returns the exit code |

## 9.2 Callbacks the game implements (`IDoorwaysGame`)

| Callback | Implemented in | Used |
|---|---|---|
| `Configure(DoorwaysGameSession&)` | `Game::Configure` | yes |
| `Prepare(DoorwaysGameHost&, std::string& error)` | `Game::Prepare` | yes |
| `AdjustEnvironment(EnvironmentSettings&)` | `Game::AdjustEnvironment` | yes (moonlight, haze; switches the engine sky off) |
| `ScaleFrameTime(float, bool)` | `Game::ScaleFrameTime` | yes (hit-stop) |
| `Update(DoorwaysGameHost&, float, float, bool)` | `Game::Update` | yes |
| `Draw(Renderer&, const WorldState&, const XMMATRIX&)` | `Game::Draw` | yes |
| `DrawHud(const DoorwaysHudRenderContext&, HudTextRenderer&)` | `Game::DrawHud` | yes |
| `DrawStartScreen(const DoorwaysHudRenderContext&, HudTextRenderer&, bool focused)` | `Game::DrawStartScreen`, `EaglesAscentGame::DrawStartScreen` | yes (the game's own start screen, `StartScreen::Draw`; 9.5a) |
| `DrawLoadingScreen(const DoorwaysHudRenderContext&, HudTextRenderer&, float progress, const std::string& step)` | `Game::DrawLoadingScreen`, `EaglesAscentGame::DrawLoadingScreen` | 0.5.6: yes (`StartScreen::DrawLoading`: the loading screen while the program starts; [02-startup-config.md](02-startup-config.md), 5.1b) |
| `DrawShadowCasters(Renderer&, const WorldState&, const XMMATRIX& lightViewProjection)` | `EaglesAscentGame::DrawShadowCasters` | on the Eagle's Ascent: its trees and its townspeople cast the sun's shadow. The road does not implement it |
| `SimulationStepsPerFrame()` | not implemented (the engine's default, 1) | no; the Map Lab uses it for its fast mode |

Since 0.5 the program holds two implementations and `main.cpp` registers one of them: `EaglesAscentGame` (the Eagle's Ascent, the default) or `Game` (the road, with `--road`). The table names `Game`'s functions; `EaglesAscentGame` implements the same ones, and `DrawShadowCasters` ([04-components.md](04-components.md), 7.7). The interface is read here at engine commit `a1a95e6`, the one 0.5.5 was built with; the rows marked 0.5.6 at the engine's commit of 2026-11-30 after it (9.5).

## 9.3 Session options the game sets (`DoorwaysGameSession`)

Where a row says `Prepare`, both games set it through `PrepareNyxaraControls` (`CaucasianEagleGame.cpp`) unless the row names one of them.

| Option | Value in Caucasian Eagle | Set in | Read by (engine) |
|---|---|---|---|
| `SceneId` | `"MapA_EaglesAscent"` (the Eagle's Ascent, `AscentSceneId`); `"RoadToAmirani"` (the road, `StartSceneId`) | `Configure` | Scene selection |
| `SceneCollision` | `true` | `Configure` | Gameplay settings: the scene's walkable meshes and blockers are used, and the player cannot step off the walkable ground |
| `WindowTitle` | `"Caucasian Eagle - The Eagle's Ascent"`; the road: `"Caucasian Eagle"` | `Configure` | Window creation and title updates |
| `UserDataFolder` | `"CaucasianEagle"` | `Configure` | Settings and save paths |
| `Active` | `true` once the kit initialises | `NyxaraKit::Initialize` | Gates every option below |
| `Unattended` | `true` only in the showcase, the road's test pilot and the Ascent's unattended tests (`CAUCASIAN_EAGLE_DEMO`) | `Prepare` | Input ownership without window focus |
| `ScriptedMove`, `ScriptedFast` | Showcase and test-pilot travel keys | `NyxaraKit::ReadKeys`, `Journey::UpdatePilot` | Input map |
| `SuppressedActions` | Fourteen: ResetPlayer (R), Interact (E), CycleDebugRenderMode (Q), ToggleDebugAnimationSampling (G), ToggleTextureFilter (F), ToggleImportedAnimatedDebugSampling (V), ToggleImportedSkinningSideBySideComparison (C), RuntimeSceneSummary (F8), BasicAttack (LMB), HeavyAttack (RMB), ToggleRuntimeObjectBounds (F1), ToggleImportedGpuSkinnedPreview (M), ToggleInventory (I), Dodge | `Prepare` | Input map: those engine actions never fire, so the game owns the keys |
| `SlowWalk`, `SlowWalkSpeed` | `true`, 1.38 m/s | `Prepare` | Movement |
| `FastMultiplier` | 2.2 (`WingBoostMultiplier`); the Ascent sets it each frame: 2.2 in flight, `FootRunSpeed / FootSpeed` on foot | `Prepare`; `EaglesAscentGame::Update` | Movement (Shift) |
| `FreeFlight`, `FreeFlightCeiling` | `true`; the road 45 m (`FlightCeiling`), the Ascent 0 (no ceiling) | `Prepare`; `EaglesAscentGame::Prepare` | Movement: the game's flight rules; hovers with no key; ends on the ground. The engine sets no time limit: her wings' seconds are the kit's (`NyxaraKit::SetFlightSeconds`) |
| `FreeFlightHoldSeconds`, `FreeFlightKeyClimb`, `FreeFlightKeepAloft` | 1e9, `true`, `true` | `Prepare` | The engine's own hold never takes her up (the kit's does: `FreeFlightTakeoff`); in flight Space climbs and X sinks; nothing but the game ends a flight |
| `FreeFlightTakeoffHeight`, `FreeFlightTakeoffSeconds`, `FreeFlightTakeoffSprung` | 6 m, 0.8 s, `true` | `Prepare` | The rise after a take-off: sprung (fastest off the ground, slowing evenly), and with Space still held she climbs on at once (2026-11-26; 3 s and even before) |
| `FreeFlightTakeoff` | set when Space has been held `FlightHoldSeconds` (1 s) on foot with wings to fly on | `NyxaraKit::Update` | Asks the engine to take off now (it was set on R by `Journey` until 2026-11-18) |
| `FreeFlightJumpHeight` | not set (0) | | The engine's jump in flight; unused: Space held climbs instead (`FreeFlightKeyClimb` is true, so X sinks too) |
| `FreeFlightLandSpeed`, `FreeFlightEnd` | The road: height / time left, `true` when the 3 s are up. The Ascent: `LandSpeed` (6 m/s) and `true` at once on R, from any height | `Journey::Update`; `EaglesAscentGame::Update` | The landing on R |
| `SupportY` | a building's top under her, or -1e9 | `Journey::Leash` | She stands on roofs (`Journey::TopAt`) |
| `FreeFlightSteer`, `FreeFlightLevelPitch`, `FreeFlightSteerGain` | `true`, `CameraPitch`, 1 | `Prepare` | Going forward, the camera's pitch above or below the level pitch climbs or dives |
| `FreeFlightCharge` | read | `Journey` (the test pilot's log) | The engine's own charge of Space held. With `FreeFlightHoldSeconds` 1e9 it never fills: the take-off's count is the kit's |
| `HoldFacing` | `true` during an action | `NyxaraKit::Update` | Movement: travel does not turn her |
| `ImpulseX`, `ImpulseZ` | Dash and dive velocity | `NyxaraKit::Update` | Movement: added before collision resolution |
| `OrbitCamera` and `Camera*` | Orbit rig, see [11-constants.md](11-constants.md) | `Prepare` | Camera |
| `CameraShake` | Decaying amplitude | `NyxaraKit::Update` | Camera |
| `CameraLookUpNear`, `CameraLookUpKeep`, `CameraLookUpClear`, `CameraLookUpSide` | 1.7 m, 0.2 rad, 0.35 m, 0.6 m (0.5.3) | `Prepare` | Camera: looking up, the orbit swings down behind the player and in toward them, over the right shoulder; 0 (`CameraLookUpNear`) keeps the old rig |
| `CameraPivotSmoothing` | 0.12 s (0.5.3) | `Prepare` | Camera: the pivot follows the player's height smoothly (stairs glide; four times as fast in the air; a jump over 3 m at once) |
| `CameraLiftUnder` | 3.5 m (0.5.3) | `Prepare` | Camera: when ground or a wall behind would bring the camera nearer than this, it rises over it on its orbit and looks down by as much (`Camera::ViewPitchOffset`) |
| `SteepGroundBlocks` | `true` on the Eagle's Ascent (0.5.3; `CAUCASIAN_EAGLE_STEEP_WALLS=0` off) | `EaglesAscentGame` | Movement: faces of walkable collision steeper than normal.y 0.5 are walls between step height and the top of her body (`ResolveDoorwaysRuntimeSceneSteepGround`; found at load by `PrepareDoorwaysRuntimeSceneSteepGround`); creatures' moves leave it off |
| `WalkOffLedges` | `true` on the Eagle's Ascent | `EaglesAscentGame::Prepare` | Movement: on foot a drop deeper than a walkable step, or onto no ground, is left: she goes over any edge |
| `FreeFlightSlowJumpSinks` | `true` | `Prepare` | In flight Jump held with MoveSlow (Ctrl + Space) sinks |
| `LongMovePiece` | 0.075 m on foot at a faster pace (`FootStep`), 0.15 m in her slide and Q's throw (`SlideStep`), 0.25 m on a horse going faster than 6 m/s, else 0 | `NyxaraKit::Update`, `NyxaraHorse.cpp` | Movement: a frame's move is made in pieces of this length, her height set on the ground each reaches |
| `FlightBodyRadius`, `FlightBodyMiddle` | 0.65 m, 1.05 m on the Eagle's Ascent (`CAUCASIAN_EAGLE_FLIGHT_BODY=0`: off) | `EaglesAscentGame::Prepare` | Movement in flight (2026-11-27): she is a ball of that radius round the point that high over her feet, and no face of the mesh collision, walkable or not, lets it in (`ResolveDoorwaysRuntimeSceneFlightBody`; found at load by `PrepareDoorwaysRuntimeSceneFlightSolid`) |
| `CameraStopsAtGround` | `true` on the Eagle's Ascent | `EaglesAscentGame::Configure` | Camera: it stays out of the rock and inside the caves (the owner, 2026-11-18) |
| `CameraPivotLagMost` | 1.0 m (`CAUCASIAN_EAGLE_PIVOT_LAG=0`: no limit) | `Prepare` | Camera: the smoothed pivot is never further from her height than this |
| `CameraSideOffset` | eased toward a tower's newel while she is in its shaft, else 0 | `EaglesAscentGame::TowerStairs` | Camera: metres the pivot stands to the camera's right of her |
| `OwnSpawn`, `SpawnPosition`, `SpawnYaw` | The road: the journey's start point. The Ascent: the nest she saved at (with no save, the shore) | `Prepare` | Where the player begins and wakes |
| `OwnDeath` | `true` | `Prepare` | The engine's "YOU DIED" panel never shows: the game lays her down and wakes her (the road at its last saved point; the Ascent at the saved nest, everything since undone) |
| `OwnPauseMenu`, `OwnSettings`, `OwnStartScreen` | `true` | `Prepare` | The game's own menu (Esc), settings window and start screen (9.5a) |
| `PointerWheel` | read | `EaglesAscentGame::ReadMouse` | The mouse wheel while the pointer is free (her window, the two maps) |
| `UnattendedFrameRateLimit` | `CAUCASIAN_EAGLE_FRAME_LIMIT` in a test (0: none; -1: the player's own) | `EaglesAscentGame::Configure` | An unattended run is held to so many frames a second |
| `LoadingScreen`, `LoadingSteps` | `true` (`CAUCASIAN_EAGLE_LOADING_SCREEN=0`: `false`); `StartScreen::LoadingSteps` | `Configure` (both games) | 0.5.6. The start: the window is first seen with the game's loading screen in it, at its settings' size and place; the steps' times for the bar at a computer's first start ([02-startup-config.md](02-startup-config.md), 5.1b) |
| `FirstStartWholeScreen` | `true` (the player's own settings folder; in a test's own folder only with `CAUCASIAN_EAGLE_FIRST_START=whole`) | `Configure` (both games) | 0.5.6. A new player's first start (no settings yet: `DoorwaysSettingsService::FreshPlayer`) is the whole screen (`Borderless`) from the window's first sight, and the settings file is made so ([02-startup-config.md](02-startup-config.md), 5.1b) |
| `LoadingCapture`, `FrameCapture` | a file's path, in a test | `StartScreen::DrawLoading`; the tests' pictures (`mHudShot`), `StartScreen::Draw` | 0.5.6. The loading screen, or the frame with the game's HUD and windows in it, as next drawn, written there as a `.bmp` (once: the engine empties the field) |
| `LookTurnedYaw` | read, and set to 0 once read | `NyxaraKit::UpdateLock` | 0.5.6. What the mouse and the right stick turned the view by in the frame (0 where the look is not read: a window open, the pointer shown): with the camera locked the kit turns her by it |
| `Settings.Active.Controls.CameraLock` | read; asked for through `Settings.Ask` | `NyxaraKit::CameraLockOn`; `Settings.cpp` | 0.5.6. The player's camera, free or locked, kept by the engine in `PlayerPreferences.ini`. The engine itself does nothing with it: what locked means is the kit's |
| `ScriptedAlongFacing`, `ScriptedSteer`, `ScriptedSlow`, `ScriptedJump`, `ScriptedDescend` | set by the Ascent's tests; `ScriptedJump` and `ScriptedDescend` by the road's test pilot too | `EaglesAscentGame`'s tests, `Journey::UpdatePilot` | Unattended only: travel that goes as a player's does, the game's own A / D, Ctrl, Space and X held |

## 9.4 Engine objects the game drives (`DoorwaysGameHost`)

| Object | What the game does with it |
|---|---|
| `host.World` (`WorldState`) | Reads the player and camera; writes the hero's visual offset and rotation; replaces the hero character asset; the journey moves the player back onto the road, to checkpoints, and (test pilot only) turns the camera |
| `host.WorldRender` (`WorldRenderer`) | Loads the hero's materials; shows and hides sword materials |
| `host.Render` (`Renderer`) | Creates effect meshes and textures; draws effects |
| `Material::Wind`, `Material::WindShape` (0.5.6) | `AscentTrees` sets the wind on its trees' bark and leaves; the instanced vertex shaders, lit and shadow (`Color.hlsl`, `ShadowDepth.hlsl`), move each point by `DoorwaysWind.hlsli` (the per-object constants' `gWind`, `gWindShape`); zero on every other material |
| `Player::DrawnOffset`, `Doorways::DoorwaysPlayerDrawnPosition(player)` (0.5.6) | Read only: where she is drawn this frame (the engine moves her in steps of 1/60 s and, after a frame's steps, publishes her place a step behind them, between them). The game draws there what is on her or comes from her: her body's matrices and feet, her swords, wings and lights, wakes and trails, the souls flying into her, the horse she rides (shifted by it), the trees made see-through between the camera and her; the tower stair's view goes round by it. Play reads `Position` |
| `Renderer::LoadUiTexture`, `Renderer::DrawUiSprite` | Load the HUD atlas and draw parts of it in `DrawHud` (used only by `GameUi.cpp`) |
| `host.Combat` (`CombatSystem`) | Checks that the player may act; applies enemy damage to the player (`ApplyIncomingDamage`); heals the player (`RestorePlayerHealth`, added in engine `aec7057`) |
| `host.StartGame()` | Starts play without the start screen in an unattended run: the road's showcase and test pilot, and every unattended test of the Ascent (`EaglesAscentGame::Prepare`) |

The game also includes engine headers directly (`WorldState.h`, `Renderer.h`, `WorldRenderer.h`, `CombatSystem.h`, `DoorwaysAssetPaths.h`, `DoorwaysRenderContexts.h`, `HudTextRenderer.h`, the asset loaders). These are not a stable interface: an engine update can break the game build. The plan to narrow this is D2 in [10-tech-debt-risks.md](10-tech-debt-risks.md).

## 9.5 Engine version in use

The submodule pointer is the single source of truth: `git submodule status` prints the engine commit. Each engine bump is its own commit in this repository and is noted in [`docs/changelog.md`](../docs/changelog.md). Version 0.5.5 was built with engine commit `a1a95e6` (the engine's branch `map-a-aaa`). The work of 0.5.6 (not released) needs the engine's commits of 2026-11-30 after it, which the changelog names: the loading screen (`DoorwaysLoading.h`, `LoadingScreen`, `LoadingSteps`, `DrawLoadingScreen`), `FrameCapture` and `LoadingCapture`, the `CameraLock` preference and `LookTurnedYaw` (`2165790`); a new player's first start the whole screen (`FirstStartWholeScreen`, `FreshPlayer`; `b0c5618`); the trees' wind (`Material::Wind`, `WindShape`, `assets/shaders/DoorwaysWind.hlsli`; `9c50fcc`, 2026-12-01); where she is drawn between the engine's steps (`Player::DrawnOffset`, `DoorwaysPlayerDrawnPosition`, `PlayerController::PublishDrawn`; the camera's follow there, the shake's phase by time; `095fbe6`, 2026-12-01).

## 9.5a Game controller

The start screen is the game's own: `DoorwaysGameSession::OwnStartScreen` with `IDoorwaysGame::DrawStartScreen` and `StartRequest` (engine `techplan/06-game-interface.md`). `MenuTitle`, `MenuSubtitle`, `MenuPlayLabel`, `MenuCredits`, `MenuHideLinks`, `MenuBackdrop` and `MenuPanelSide` are still set for the engine's menu, which shows only if `OwnStartScreen` is turned off. The engine's settings screens are used as they are. The engine's `ToggleInventory` action is suppressed; I opens the game's own window.
The settings window is the game's own too: `OwnSettings` with `GameSession().Settings` (`Active`, `Resolutions`, `BorderlessSize`, `DisplayRefreshRate`, `FramesOutrunDisplay`, `Confirming`, `SecondsRemaining`; `Ask`, `DisplayAnswer`). Also used: `Cursor` (the pointer file), `FreeCursor` (pointer free while her windows are open), `LookScale` (camera turning speed, `CameraLookScale`), `OwnSpawn` / `SpawnPosition` / `SpawnYaw` (she begins on the road). The most frames a second (0.5.5; the owner, 2026-11-26: "can we add settings where player choose between 30/60/120 and unlimited fps?") is the engine's `DoorwaysGraphicsPreferences::FrameRateLimit` (0: none), asked for like every other setting: `App::HoldFrameRate` waits out the rest of each frame's time. Above the screen's refresh rate, or with no limit, a frame does not wait for the screen even with vertical sync on (the owner, 2026-11-29: "when 120 or nonlimit fps is set that time its stack on 60 fps"); `DisplayRefreshRate` and `FramesOutrunDisplay` tell the window which holds, for the line it shows under the row. `tools/fps-test.ps1` measures it ([08-testing.md](08-testing.md), 11.1).

The engine reads XInput controllers (`DoorwaysGamepad.h`). A button is bound to a virtual key and then counts as that key. The game keeps the engine's defaults (left stick = movement keys, right stick = camera, A jump, X / Y mouse buttons, LT fast, left stick click slow, Start Escape) and binds its own keys in `PrepareNyxaraControls` (both games) with `BindDoorwaysGamepadButton`: RB `F`, RT `Q` (her soul), D-pad up `C`, LB `E`, D-pad right `M`, D-pad down `F1`, Back `I`, right stick click `Z`, B `X` (sinks in free flight; B was the engine's dodge, which the game suppresses). The Ascent's own keys G, H, Tab, Backspace and R have no button. The game reads its own keys with `IsDoorwaysKeyDown` (kit, journal, map) so they answer to both devices. `Ui::KeyLabel` shows the button name instead of the key name while `IsDoorwaysGamepadInUse()` is true. Hold-F9 restart reads the keyboard only.

## 9.5b Sound files

`Doorways::GameAudio()` (`DoorwaysGameAudio.h`) plays the game's WAV files: `Play(file, volume, pitch, channel)` for one-shots, `Loop(slot, file, volume, channel)` and `Say(slot, file, volume, channel)` for six slots that hold one file each, `Stop(slot)`, `Playing(slot)`. Paths are relative to the content root (`assets/sounds/...`). Only `Sound.cpp` calls it.

## 9.6 Rules

1. No file under `engine/` is modified from this repository.
2. A need the engine does not cover becomes a general option or callback in `DoorwaysGame.h`, made in the engine repository.
3. The engine must keep building and running without any game (its sandbox executable is the check).
4. Game names (Nyxara, Caucasian Eagle, Moonlit Sanctuary) do not appear in engine source.
