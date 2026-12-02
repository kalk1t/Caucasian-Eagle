#ifndef NOMINMAX
#define NOMINMAX   // std::min / std::max, not the Windows macros
#endif
#include "EaglesAscentGame.h"

#include "CaucasianEagleGame.h"
#include "CombatSystem.h"
#include "DoorwaysAssetPaths.h"
#include "DoorwaysApplication.h"
#include "DoorwaysGamepad.h"
#include "DoorwaysHudTextLayout.h"
#include "DoorwaysRenderContexts.h"
#include "DoorwaysRuntimePathResolver.h"
#include "DoorwaysRuntimeScene.h"
#include "DoorwaysSettingsPaths.h"
#include "DoorwaysWalkableSurfaceQuery.h"
#include "GameConstants.h"
#include "GameUi.h"
#include "NyxaraHud.h"
#include "NyxaraKit.h"
#include "NyxaraLooks.h"
#include "Settings.h"
#include "Sound.h"
#include "StartScreen.h"
#include "Renderer.h"
#include "WorldRenderer.h"
#include "WorldState.h"

#include <chrono>
#include <Windows.h>

#include <algorithm>
#include <cmath>
#include <limits>
#include <cwchar>
#include <cwctype>
#include <initializer_list>
#include <iomanip>
#include <sstream>
#include <string_view>
#include <unordered_set>
#include <utility>

// The Eagle's Ascent mode (EaglesAscentGame.h). Map A Gate 5, 2026-11-17.
namespace CaucasianEagle
{
    using namespace Doorways;
    using namespace DirectX;

    namespace
    {
        constexpr float LandSpeed = 6;   // m/s she sinks when R lands her: the mountain is 4 km high, so there is no "too high to land"
        std::wstring Words(std::string s) { std::replace(s.begin(), s.end(), '_', ' '); return {s.begin(), s.end()}; }
        std::string Env(const char* name)
        {
            char value[1024] = {};
            const DWORD size = GetEnvironmentVariableA(name, value, sizeof(value));
            return size > 0 && size < sizeof(value) ? std::string(value) : std::string();
        }
        // How near her a soul standing about is hers, or a potion left on the ground (0.5.6: GameConstants.h, SoulTakeReach):
        // across the ground from her feet, and how far under and over her feet it may hang (a soul hangs 1.15 m over its
        // own ground, which on a stair or a slope is not hers: a metre lower or half a metre higher than she stands is
        // still near her; a floor over her head is not). On foot; in flight (her wings out, her legs trailing); on her
        // horse (its body under her, she high on it: her feet are its). 'tall': her height by her form, 1 as she set out.
        struct TakeReach { float Across, Below, Above; };
        TakeReach ReachOf(bool riding, bool flying, float tall)
        {
            if (riding) return {SoulTakeReachRiding, 1.f, 3.9f};
            if (flying) return {SoulTakeReach, 1.5f, 2.f * tall + .5f};
            return {SoulTakeReach, 1.f, 2.1f * tall + .5f};
        }
        // The load's log (CAUCASIAN_EAGLE_LOAD_LOG=<file>; tools/load-test.ps1): the seconds since the program began, and
        // what was done then (what Prepare loads, the start screen, Play, the climb's first frames)
        void LoadMark(const std::string& what)
        {
            static const std::string file = Env("CAUCASIAN_EAGLE_LOAD_LOG");
            if (file.empty()) return;
            FILETIME made{}, gone{}, kernel{}, user{}, now{};
            if (!GetProcessTimes(GetCurrentProcess(), &made, &gone, &kernel, &user)) return;
            GetSystemTimePreciseAsFileTime(&now);
            const auto ticks = [](const FILETIME& f) { return (static_cast<unsigned long long>(f.dwHighDateTime) << 32) | f.dwLowDateTime; };
            const double seconds = static_cast<double>(ticks(now) - ticks(made)) * 1e-7;
            std::ofstream(file, std::ios::app) << std::fixed << std::setprecision(3) << seconds << '\t' << what << '\n';
        }
        // The frame-rate test's record (CAUCASIAN_EAGLE_FRAME_TIMES=<file>; tools/fps-test.ps1, 2026-11-29): the clock at
        // each frame of the load test's climb, kept in memory (a file written at each frame would slow the frames it
        // measures), and as the test quits each frame's time, in milliseconds, written there one to a line
        void FrameTimes(bool write)
        {
            static const std::string file = Env("CAUCASIAN_EAGLE_FRAME_TIMES");
            static std::vector<long long> at;
            if (file.empty()) return;
            if (!write)
            {
                if (at.empty()) at.reserve(1 << 18);
                LARGE_INTEGER now{}; QueryPerformanceCounter(&now); at.push_back(now.QuadPart);
                return;
            }
            LARGE_INTEGER ticks{}; QueryPerformanceFrequency(&ticks);
            std::ofstream out(file);
            out << std::fixed << std::setprecision(4);
            for (size_t i = 1; i < at.size(); ++i)
                out << static_cast<double>(at[i] - at[i - 1]) * 1000.0 / static_cast<double>((std::max)(ticks.QuadPart, 1LL)) << '\n';
        }
    }

    bool EaglesAscentRequested()
    {   // 0.5: the Ascent unless the road is asked for (GameConstants.h: RoadSwitch)
        if (Env(AscentEnvironmentVariable) == "1") return true;
        if (Env(AscentEnvironmentVariable) == "0" || Env(RoadEnvironmentVariable) == "1" || Env(PilotEnvironmentVariable) == "1") return false;
        std::wstring line = GetCommandLineW();
        std::transform(line.begin(), line.end(), line.begin(), [](wchar_t c) { return static_cast<wchar_t>(std::towlower(c)); });
        if (line.find(AscentSwitch) != std::wstring::npos) return true;
        return line.find(RoadSwitch) == std::wstring::npos;
    }

    void EaglesAscentGame::Configure(DoorwaysGameSession& session)
    {
        session.SceneId = AscentSceneId;
        session.SceneCollision = true;   // the mountain's paths, stairs and terraces are the ground
        session.CameraStopsAtGround = true;   // the camera stays out of the rock and inside the caves (owner 2026-11-18)
        session.WindowTitle = std::wstring(GameTitle) + L" - The Eagle's Ascent";
        session.UserDataFolder = UserDataFolder;   // the same settings as the road; its own save beside the road's (AscentSaveFileName)
        // (a test's own folder under %LOCALAPPDATA%, so that the settings it changes and the save it writes are not the
        // player's: CAUCASIAN_EAGLE_USER_FOLDER=<name>; and an unattended run held to so many frames a second, which it
        // is not otherwise: CAUCASIAN_EAGLE_FRAME_LIMIT=<n>, -1 for the limit in the settings)
        if (const std::string folder = Env("CAUCASIAN_EAGLE_USER_FOLDER"); !folder.empty()) session.UserDataFolder = std::wstring(folder.begin(), folder.end());
        session.UnattendedFrameRateLimit = std::atoi(Env("CAUCASIAN_EAGLE_FRAME_LIMIT").c_str());
        // The loading screen from the program's start (0.5.6, the owner: "i want the loading screen and loading bar when
        // .exe file is starting"): StartScreen::DrawLoading, with the start screen's own words (SetPlay, here now and no
        // longer in Prepare). CAUCASIAN_EAGLE_LOADING_SCREEN=0: the start as it was until 0.5.5, a test's baseline. The
        // load's log, if kept, gets the start's steps as they begin, the engine's with them.
        session.LoadingScreen = Env("CAUCASIAN_EAGLE_LOADING_SCREEN") != "0";
        // A new player's first start fills the screen (0.5.6, the owner: "Whole screen"); not in a test's own settings folder
        // (its window stays 1280 x 720) unless asked: CAUCASIAN_EAGLE_FIRST_START=whole (tools/load-test.ps1 -FirstStart)
        session.FirstStartWholeScreen = Env("CAUCASIAN_EAGLE_USER_FOLDER").empty() || Env("CAUCASIAN_EAGLE_FIRST_START") == "whole";
        session.LoadingSteps = StartScreen::LoadingSteps(true);
        StartScreen::SetPlay(L"The Eagle's Ascent", L"Climb the Eagle's Ascent", L"from the sea to Amiran's court");
        if (!Env("CAUCASIAN_EAGLE_LOAD_LOG").empty()) LoadingState().Log = [](const std::string& what) { LoadMark(what); };
    }

    bool EaglesAscentGame::Prepare(DoorwaysGameHost& host, std::string& error)
    {
        LoadMark("prepare begins (the engine and the map's scene are loaded)");
        BeginLoadingStep("ascent: map");   // (the start's steps, for its loading bar: DoorwaysLoading.h; StartScreen's LoadingLine has their words)
        if (!mMap.Load(ResolveDoorwaysRuntimePath(AscentDataFile), error)) { error = "The Eagle's Ascent: " + error; return false; }
        LoadMark("prepare: the map's data");
        // its Eagle Nests, bosses and creatures (before its models: the nests are models too)
        if (const auto placing = ResolveDoorwaysRuntimePath(AscentCreaturesFile); std::filesystem::exists(placing) && !mMap.LoadCreatures(placing, error))
        {
            error = "The Eagle's Ascent: " + error;
            return false;
        }
        BeginLoadingStep("ascent: nyxara");
        if (!GetNyxaraKit().LoadBody(host.Render, host.WorldRender, host.World, GetDoorwaysAssetPathRegistry().CompiledRoot / HeroBundle, error))
        {
            error = "Nyxara: " + error;
            return false;
        }
        {   // her looks, the three examples her gears are of (NyxaraLooks: her bundle's Looks.txt); a bundle without them:
            // her gears make her as strong, and she looks as she set out
            std::string looks;
            if (!NyxaraLooks::Load(GetDoorwaysAssetPathRegistry().CompiledRoot / HeroBundle, looks))
                OutputDebugStringA(("[EAGLES ASCENT] Nyxara's looks: " + looks + "\n").c_str());
            mLooksOn = NyxaraLooks::Count() >= 3;
        }
        PrepareNyxaraControls(host);   // the road's controls, camera and controller buttons
        LoadMark("prepare: her body and her looks");
        auto& session = GameSession();
        session.FreeFlightCeiling = 0;                         // no ceiling: the mountain is 4 km high
        session.FastMultiplier = FootRunSpeed / FootSpeed;     // she starts on foot
        host.World.MainPlayer.MoveSpeed = FootSpeed;
        host.World.MainPlayer.JumpSpeed = EaglesAscent::JumpSpeed;
        session.WalkOffLedges = true;                          // she can go over any edge (and jump from its brink)
        // Rock faces, banks and cave walls stop her: the walkable collision's faces too steep to stand on are walls in the
        // engine (2026-11-23; she slides along them, and down a slope too steep to stand on). A test can turn them off
        // (CAUCASIAN_EAGLE_STEEP_WALLS=0), or the game's own rules at rock (CAUCASIAN_EAGLE_ROCK_RULES=0).
        session.SteepGroundBlocks = Env("CAUCASIAN_EAGLE_STEEP_WALLS") != "0";
        // Her body in flight is kept out of every face of the map's collision (2026-11-27: GameConstants' FlightBodyRadius;
        // CAUCASIAN_EAGLE_FLIGHT_BODY=0, a test's baseline, turns it off).
        session.FlightBodyRadius = Env("CAUCASIAN_EAGLE_FLIGHT_BODY") != "0" ? FlightBodyRadius : 0.f;
        session.FlightBodyMiddle = FlightBodyMiddle;
        mMap.RockRules = Env("CAUCASIAN_EAGLE_ROCK_RULES") != "0";
        mMap.LongSteps = Env("CAUCASIAN_EAGLE_LONG_STEPS") != "0";   // (a test's baseline: EaglesAscent::LongSteps)
        mMap.SoulPuts = Env("CAUCASIAN_EAGLE_SOUL_PUT") != "0";     // (a test's baseline: EaglesAscent::SoulPuts)
        GetNyxaraKit().SetRealJump(EaglesAscent::JumpSpeed);   // Space on foot is a real jump here
        auto& camera = host.World.MainCamera;
        camera.FarZ = EaglesAscent::FarPlane; camera.NearZ = .25f;   // the summit must be in view from the shore
        BeginLoadingStep("ascent: kit");
        if (!Ui::LoadArt(host.Render, error)) return false;
        {   // the detailed map (M); without its picture M shows the mountain in 3D, as before
            std::string why;
            if (!mChart.Load(host.Render, why)) OutputDebugStringA(("[EAGLES ASCENT] " + why + "\n").c_str());
        }
        if (!GetNyxaraKit().Initialize(host.Render, host.WorldRender, host.World, error)) { error = "Nyxara combat kit: " + error; return false; }
        LoadMark("prepare: the pictures, the detailed map, her kit");
        BeginLoadingStep("ascent: models");
        if (!mMap.LoadModels(host.Render, error)) { error = "The Eagle's Ascent: " + error; return false; }
        LoadMark("prepare: the map's models");
        BeginLoadingStep("ascent: jars");
        if (!mWayside.Load(host.Render, error)) { error = "The Eagle's Ascent's clay jars: " + error; return false; }
        // her souls (0.5.5, NyxaraSouls): the owner's third of each element, SKY SERPENT, CINDER SWARM and MOON WISP
        if (!mSoulsFx.Load(host.Render, error)) { error = "The Eagle's Ascent's souls: " + error; return false; }
        for (int e = 0; e < Doorways::NyxaraSouls::Elements; ++e) mSoulsFx.Choose(e, SoulDesign);
        BeginLoadingStep("ascent: grass");
        if (!mGrass.Initialize(host.Render, mMap, ResolveDoorwaysRuntimePath(AscentDataFile), error)) { error = "The Eagle's Ascent: " + error; return false; }
        BeginLoadingStep("ascent: trees");
        if (!mTrees.Initialize(host.Render, ResolveDoorwaysRuntimePath(AscentDataFile), error)) { error = "The Eagle's Ascent: " + error; return false; }
        LoadMark("prepare: the jars, the grass, the trees");
        BeginLoadingStep("ascent: folk");
        if (Env("CAUCASIAN_EAGLE_FOLK") != "0")
        {   // the cliff cities' townspeople (2026-11-28, CityFolk): placed once the map's scene is there; none made, none
            std::string why;
            mFolk.Load(host.Render, why);
            mFolkOn = mFolk.Loaded();
            if (!why.empty()) OutputDebugStringA(("[EAGLES ASCENT] townspeople: " + why + "\n").c_str());
            LoadMark("prepare: the townspeople");
        }
        mMap.HealOnVisit = false;   // (0.5: nothing heals her but potions)
        GetNyxaraKit().SetOnFoot(true);
        // her blows break the clay jars beside the road (Wayside)
        GetNyxaraKit().SetBlowListener([this](const XMFLOAT3& from, float yaw, float reach, float arc)
        {
            if (mWaysideOn && mWayside.Laid()) Collect(mWayside.Strike(from, yaw, reach, arc, MaxPotions - mGrowth.Potions));
        });
        // her three horses (2026-11-27, the owner: "take 3 horses ... so each horse only walk one round path"): the Caucasian
        // horse on the first ring, the fire horse on the second, the frost horse on the third, each kept at a stable at
        // each of its ring's ends (the map's "stable" records); G takes one there and leaves it at either; its hooves break
        // the clay jars it runs through. Ridden as the Character Lab's first way, REINS (the owner's choice). A ring
        // without both its stables has no horse. CAUCASIAN_EAGLE_HORSES=0: none (a test's baseline).
        BeginLoadingStep("ascent: horses");
        if (!mMap.RingStables.empty() && Env("CAUCASIAN_EAGLE_HORSES") != "0")
        {
            unsigned kinds = 0;
            const EaglesAscent::RingStable* ends[RingHorseCount][2] = {};
            for (const auto& s : mMap.RingStables)
                if (s.Ring >= 0 && s.Ring < RingHorseCount && s.End >= 0 && s.End < 2 && s.Ring < static_cast<int>(mMap.Rings().size())) ends[s.Ring][s.End] = &s;
            for (int r = 0; r < RingHorseCount; ++r) if (ends[r][0] && ends[r][1]) kinds |= 1u << RingHorse[r];
            std::string why;
            if (kinds != 0 && GetNyxaraKit().LoadHorses(host.Render, why, kinds))
            {
                GetNyxaraKit().SetRideWay(0);
                for (int r = 0; r < RingHorseCount; ++r)
                    if (ends[r][0] && ends[r][1])
                    {
                        std::vector<XMFLOAT2> gaps;   // (its leaps are aimed over them)
                        for (const auto& g : mMap.RingGaps) if (g.Ring == r) gaps.push_back({g.Along, g.Width});
                        GetNyxaraKit().SetHorseRing(RingHorse[r], mMap.Rings()[static_cast<size_t>(r)], ends[r][0]->Wait, ends[r][0]->Heading, ends[r][1]->Wait,
                                                    ends[r][1]->Heading, gaps);
                    }
                GetNyxaraKit().SetHorseTrample([this](const XMFLOAT3& at, float yaw, float reach)
                {
                    if (!mWaysideOn || !mWayside.Laid()) return;
                    const auto gain = mWayside.Strike(at, yaw, reach, 359.f, MaxPotions - mGrowth.Potions);
                    if (mRideTest) { mRideJars += gain.Jars; mRideRingJars += gain.Jars; }
                    Collect(gain);
                });
            }
            else if (kinds != 0) OutputDebugStringA(("[EAGLES ASCENT] her horses: " + why + "\n").c_str());
            LoadMark("prepare: her horses");
        }
        // her feet on the stair treads as drawn (she walks the ramp under them); this game lives as long as the program
        GetNyxaraKit().SetFootGround([this](float x, float z, float nearY) { return mMap.TreadTop(x, z, nearY); });
        GetNyxaraKit().SetStairTread([this](float x, float z, float top, float& cx, float& cz, float& ax, float& az) { return mMap.TreadCenter(x, z, top, cx, cz, ax, az); });

        // its Eagle Nests, bosses and creatures (EaglesAscent::LoadCreatures), and her save; the map's own tests (the
        // smoke test, the whole climb) run without the creatures
        mSmoke = Env(DemoEnvironmentVariable) == "1";   // the unattended test of the mode
        mClimb = Env(DemoEnvironmentVariable) == "2";   // the whole climb, unattended
        mTour = Env(DemoEnvironmentVariable) == "3";    // the creatures' tour, unattended (Tour)
        mTourFinish = mTour && Env("CAUCASIAN_EAGLE_TOUR_FINISH") == "1";   // (and her finishing kill of each creature)
        mWays = Env(DemoEnvironmentVariable) == "4";    // the jars' test, unattended (Ways)
        mNature = Env(DemoEnvironmentVariable) == "5";  // the grass and the trees, unattended (Nature)
        mGround = Env(DemoEnvironmentVariable) == "6";  // the ground probe, unattended (GroundProbe)
        mShowTest = Env(DemoEnvironmentVariable) == "9";
        mMapTest = Env(DemoEnvironmentVariable) == "10";     // the detailed map by the pointer, unattended (MapTest)      // her window showing her, turned round, unattended (ShowTest)
        mPointerTest = Env(DemoEnvironmentVariable) == "7";   // her window and her menu by the pointer, unattended (PointerTest)
        mLedger = Env(DemoEnvironmentVariable) == "8";        // the souls and the jars counted, unattended (Ledger)
        mGather = Env(DemoEnvironmentVariable) == "11";      // her souls: laid, touched, out of a jar, a gear by them (GatherTest)
        mBossFilm = Env(DemoEnvironmentVariable) == "12";    // a boss filmed as it fights her (BossFilm)
        mCameraTest = Env(DemoEnvironmentVariable) == "13";  // the camera's pitch swept along the way (CameraTest)
        mSideWalk = Env(DemoEnvironmentVariable) == "14";    // she runs off the way to both sides along it (SideWalk)
        mSoulTest = Env(DemoEnvironmentVariable) == "15";    // her soul (Q) at places along the way (SoulTest)
        mRideTest = Env(DemoEnvironmentVariable) == "16";    // her horses on their rings (RideTest)
        if (mRideTest) mRideShots = Env("CAUCASIAN_EAGLE_RIDE_SHOTS");   // (ride-test.ps1 -Shots: where its runner puts its pictures)
        mFolkTest = Env(DemoEnvironmentVariable) == "17";    // the cliff cities' townspeople (FolkTest)
        mTowerTest = Env(DemoEnvironmentVariable) == "18";   // the towers' stairs, each climbed to its top (TowerTest)
        mLockTest = Env(DemoEnvironmentVariable) == "19";    // the camera free and locked (LockTest)
        mPathTest = Env(DemoEnvironmentVariable) == "20";    // the walk paths between the rings, each walked up and down (PathTest)
        mRadarTest = Env(DemoEnvironmentVariable) == "21";   // the radar and her pin (RadarTest)
        // a test's radar whatever the settings say (CAUCASIAN_EAGLE_RADAR: 0 it turns with the view, 1 the north up, 2 none)
        if (const std::string radar = Env("CAUCASIAN_EAGLE_RADAR"); !radar.empty()) mRadarForced = std::clamp(std::atoi(radar.c_str()), 0, 2);
        if (mLockTest) GetNyxaraKit().SetAutoKeys(&mLockKeys);   // (her click)
        // a test's camera whatever the settings say (CAUCASIAN_EAGLE_CAMERA_LOCK: 1 locked, 0 free), so that any test
        // played as a player can be run with her camera locked
        if (const std::string lock = Env("CAUCASIAN_EAGLE_CAMERA_LOCK"); !lock.empty()) GetNyxaraKit().SetCameraLock(lock == "1" ? 1 : 0);
        mLoadTest = Env("CAUCASIAN_EAGLE_LOAD_TEST") == "1"; // (the load's log: Play pressed by itself, and out: tools/load-test.ps1)
        if (mLoadTest) GameSession().Unattended = true;     // (its window is not in front: the climb runs all the same)
        if (!Env(DemoEnvironmentVariable).empty()) mSlowMs = std::clamp(std::atoi(Env("CAUCASIAN_EAGLE_SLOW_MS").c_str()), 0, 200);   // (a test's slow frames)
        mTrees.SeeThroughOff = Env("CAUCASIAN_EAGLE_CAMERA_OLD") == "1";   // (tests: the trees as they were before 2026-11-22)
        mLog = Env(AscentLogEnvironmentVariable);
        mTrace = !mLog.empty();
        if (mLog.empty()) mLog = ResolveDoorwaysRuntimePath("eagles-ascent-evidence.tsv").string();
        LoadSave();
        if (mTour)
        {   // the tour begins a new climb, its save beside its evidence (never a player's)
            mSavedNest = 0; mSavedBeaten.clear(); mSavedGrowth = {}; mSavedJars.clear(); mSavedLeft.clear(); mSavedSouls.clear();
            if (!mSaveTest) { mSavePath = std::filesystem::path(mLog).parent_path() / "tour.sav"; mSaveTest = true; }
            std::error_code ignored; std::filesystem::remove(mSavePath, ignored);
            mTourShots = Env("CAUCASIAN_EAGLE_TOUR_SHOTS");
        }
        if (mWays)
        {   // (its own save beside its evidence)
            mSavedNest = 0; mSavedBeaten.clear(); mSavedGrowth = {}; mSavedJars.clear(); mSavedLeft.clear(); mSavedSouls.clear();
            if (!mSaveTest) { mSavePath = std::filesystem::path(mLog).parent_path() / "ways.sav"; mSaveTest = true; }
            std::error_code ignored; std::filesystem::remove(mSavePath, ignored);
            mTourShots = Env("CAUCASIAN_EAGLE_TOUR_SHOTS");
            mWaysDash = Env("CAUCASIAN_EAGLE_WAYS_DASH") == "1";
            GetNyxaraKit().SetAutoKeys(&mWaysKeys);
        }
        if (mBossFilm)
        {   // (a new climb, its save beside its evidence: never a player's)
            mSavedNest = 0; mSavedBeaten.clear(); mSavedGrowth = {}; mSavedJars.clear(); mSavedLeft.clear(); mSavedSouls.clear();
            if (!mSaveTest) { mSavePath = std::filesystem::path(mLog).parent_path() / "boss.sav"; mSaveTest = true; }
            std::error_code ignored; std::filesystem::remove(mSavePath, ignored);
            mBossId = Env("CAUCASIAN_EAGLE_BOSS"); if (mBossId.empty()) mBossId = "boss-eagle";
            if (const std::string t = Env("CAUCASIAN_EAGLE_BOSS_SECONDS"); !t.empty()) mBossFor = static_cast<float>(std::atof(t.c_str()));
            if (const std::string t = Env("CAUCASIAN_EAGLE_BOSS_EVERY"); !t.empty()) mBossEvery = std::max(.05f, static_cast<float>(std::atof(t.c_str())));
            mBossFight = Env("CAUCASIAN_EAGLE_BOSS_FIGHT") == "1";
            mBossWalk = Env("CAUCASIAN_EAGLE_BOSS_FIGHT") == "2";
            const std::string keys = Env("CAUCASIAN_EAGLE_BOSS_KEYS");   // (her keys by the film's clock: "4:F,6.5:L")
            for (size_t from = 0; from < keys.size();)
            {
                const size_t to = (std::min)(keys.find(',', from), keys.size()), colon = keys.find(':', from);
                if (colon != std::string::npos && colon + 1 < to) mBossTaps.push_back({static_cast<float>(std::atof(keys.substr(from, colon - from).c_str())), keys[colon + 1]});
                from = to + 1;
            }
            GetNyxaraKit().SetAutoKeys(&mBossKeys);
        }
        if (mCameraTest)
        {   // (a new climb, its save beside its evidence; no creatures to come at her)
            mSavedNest = 0; mSavedBeaten.clear(); mSavedGrowth = {}; mSavedJars.clear(); mSavedLeft.clear(); mSavedSouls.clear();
            if (!mSaveTest) { mSavePath = std::filesystem::path(mLog).parent_path() / "camera.sav"; mSaveTest = true; }
            std::error_code ignored; std::filesystem::remove(mSavePath, ignored);
            if (const std::string t = Env("CAUCASIAN_EAGLE_CAMERA_EVERY"); !t.empty()) mCamEvery = std::max(20.f, static_cast<float>(std::atof(t.c_str())));
            {   // "a:b,c:d"
                std::istringstream list(Env("CAUCASIAN_EAGLE_CAMERA_WALK")); std::string part;
                while (std::getline(list, part, ','))
                    if (const auto colon = part.find(':'); colon != std::string::npos)
                        mCamWalks.push_back({static_cast<float>(std::atof(part.substr(0, colon).c_str())), static_cast<float>(std::atof(part.substr(colon + 1).c_str()))});
            }
            mTourShots = Env("CAUCASIAN_EAGLE_TOUR_SHOTS");
        }
        if (mSideWalk)
        {   // (a new climb, its save beside its evidence; no creatures to come at her)
            mSavedNest = 0; mSavedBeaten.clear(); mSavedGrowth = {}; mSavedJars.clear(); mSavedLeft.clear(); mSavedSouls.clear();
            if (!mSaveTest) { mSavePath = std::filesystem::path(mLog).parent_path() / "side.sav"; mSaveTest = true; }
            std::error_code ignored; std::filesystem::remove(mSavePath, ignored);
            if (const std::string t = Env("CAUCASIAN_EAGLE_SIDE_EVERY"); !t.empty()) mSideEvery = std::max(4.f, static_cast<float>(std::atof(t.c_str())));
            if (const std::string t = Env("CAUCASIAN_EAGLE_SIDE_FROM"); !t.empty()) mSideFrom = static_cast<float>(std::atof(t.c_str()));
            if (const std::string t = Env("CAUCASIAN_EAGLE_SIDE_TO"); !t.empty()) mSideTo = static_cast<float>(std::atof(t.c_str()));
            mSideFilm = Env("CAUCASIAN_EAGLE_SIDE_FILM") == "1";
            mSideTrace = mSideFilm || Env("CAUCASIAN_EAGLE_SIDE_TRACE") == "1";
            mSideAhead = Env("CAUCASIAN_EAGLE_SIDE_AHEAD") == "1";
            mSideJog = Env("CAUCASIAN_EAGLE_SIDE_JOG") == "1";
            if (const std::string t = Env("CAUCASIAN_EAGLE_SIDE_FILM_EVERY"); !t.empty()) mSideShotEvery = std::clamp(static_cast<float>(std::atof(t.c_str())), .02f, 5.f);
            mSideDash = Env("CAUCASIAN_EAGLE_SIDE_DASH") == "1";
            if (mSideDash) GetNyxaraKit().SetAutoKeys(&mSideKeys);
            mTourShots = Env("CAUCASIAN_EAGLE_TOUR_SHOTS");
        }
        if (mSoulTest)
        {   // (a new climb, its save beside its evidence; no creatures to come at her; Q pressed by the test)
            mSavedNest = 0; mSavedBeaten.clear(); mSavedGrowth = {}; mSavedJars.clear(); mSavedLeft.clear(); mSavedSouls.clear();
            if (!mSaveTest) { mSavePath = std::filesystem::path(mLog).parent_path() / "soul.sav"; mSaveTest = true; }
            std::error_code ignored; std::filesystem::remove(mSavePath, ignored);
            if (const std::string t = Env("CAUCASIAN_EAGLE_SOUL_EVERY"); !t.empty()) mSoulEvery = std::max(20.f, static_cast<float>(std::atof(t.c_str())));
            if (const std::string t = Env("CAUCASIAN_EAGLE_SOUL_FROM"); !t.empty()) mSoulFrom = static_cast<float>(std::atof(t.c_str()));
            GetNyxaraKit().SetAutoKeys(&mSoulKeys);
            mTourShots = Env("CAUCASIAN_EAGLE_TOUR_SHOTS");
        }
        if (mPointerTest || mLedger || mGather)
        {   // a new climb, its save beside its evidence (never a player's)
            mSavedNest = 0; mSavedBeaten.clear(); mSavedGrowth = {}; mSavedJars.clear(); mSavedLeft.clear(); mSavedSouls.clear();
            if (!mSaveTest) { mSavePath = std::filesystem::path(mLog).parent_path() / (mLedger ? "ledger.sav" : mGather ? "gather.sav" : "pointer.sav"); mSaveTest = true; }
            std::error_code ignored; std::filesystem::remove(mSavePath, ignored);
            if (mGather) GetNyxaraKit().SetAutoKeys(&mGatherKeys);   // (her cuts at a jar)
        }
        if (const std::string gear = Env("CAUCASIAN_EAGLE_GEAR"); !gear.empty()) mSavedGrowth.Gear = std::atoi(gear.c_str());   // (a test's gear)
        mGrowth = mSavedGrowth; AscentGrowth::Clamp(mGrowth); mFormShown = AscentGrowth::Form(mGrowth);
        mWaysideOn = !mSmoke && !mClimb && !mTour;   // (the map's and the creatures' tests: no jars)
        mSoulsOn = mWaysideOn;                       // (nor souls standing about)
        mCreaturesOn = !mMap.Placements.empty() && Env(AscentCreaturesEnvironmentVariable) != "0" && !mSmoke && !mClimb && !mPointerTest && !mGather && !mCameraTest && !mSideWalk && !mSoulTest && !mRideTest && !mFolkTest && !mTowerTest && !mLockTest && !mPathTest && !mRadarTest;   // (the souls' test: none to come at her while it puts her about)
        if (mCreaturesOn)
        {
            BeginLoadingStep("ascent: creatures");
            if (!mCreatures.InitializeMountain(host.Render, error)) { error = "The Eagle's Ascent's creatures: " + error; return false; }
            LoadMark("prepare: the creatures");
            mCreatures.SetMountainTracing(mTrace);
            StartCreatures();
            // the Eagle at Amiran's court is the last boss now: his statue there is not drawn (beaten, he is not there either)
            for (const auto& p : mMap.Placements)
                if (p.Boss && !p.Kinds.empty() && p.Kinds[0] == "eagle")
                {
                    mMap.HideModels("Landmarks/AmiraniMountain/Eagle", p.P, 30.f, true);
                    // the court he fights over (Journey::UpdateEagle): before Amirani, 14 m round, and not through him
                    XMFLOAT3 amirani{}; float tall = 0;
                    if (mMap.FindModel("Landmarks/AmiraniMountain/Amirani", p.P, 40.f, amirani, tall))
                    {
                        XMFLOAT3 out{p.P.x - amirani.x, 0, p.P.z - amirani.z};
                        const float outward = std::max(.1f, std::hypot(out.x, out.z));
                        const XMFLOAT3 middle{p.P.x + out.x / outward * 4.f, p.P.y, p.P.z + out.z / outward * 4.f};
                        mCreatures.SetEagleCourt(middle, 14.f, amirani, 7.f);
                    }
                    else mCreatures.SetEagleCourt(p.P, 14.f, p.P, 0.f);
                }
        }

        // she begins at the last Eagle Nest she rested at, or on the shore (testing: CAUCASIAN_EAGLE_START=<station>)
        const std::string first = Env(StartEnvironmentVariable);
        const int station = first.empty() ? mSavedNest : std::clamp(std::atoi(first.c_str()), 0, static_cast<int>(mMap.Stations.size()) - 1);
        const auto& start = mMap.Stations[static_cast<size_t>(station)];
        const XMFLOAT3& rest = mMap.Rest(station);   // (a nest's station: in its nest)
        session.OwnSpawn = true; session.SpawnPosition = {rest.x, rest.y + .05f, rest.z}; session.SpawnYaw = start.Yaw;
        host.World.MainPlayerSpawn.Position = session.SpawnPosition; host.World.MainPlayerSpawn.Yaw = start.Yaw;
        camera.Yaw = start.Yaw; mMap.Checkpoint = station; mReached = station;
        session.OwnDeath = true;       // she wakes at the last checkpoint
        session.OwnPauseMenu = true;   // Esc: the Ascent's own pause (resume, last checkpoint, main menu, leave)

        session.MenuTitle = L"CAUCASIAN EAGLE";
        session.MenuSubtitle = L"The Eagle's Ascent";
        session.MenuPlayLabel = L"Climb the Eagle's Ascent";
        session.MenuCredits = {L"Caucasian Eagle", L"A game by Giorgi Samkharadze", L"Built in Doorways, a custom engine",
                               L"founded by Giorgi Samkharadze", L"in February 2026"};
        session.MenuHideLinks = true;
        session.MenuGuideLabel = L"Guide";
        session.OwnSettings = true;
        session.OwnStartScreen = true;
        session.MenuBackdrop = StartScreenPicture;
        session.MenuPanelSide = -1;
        Sound::Initialize();
        Sound::StartMusic("music/menu");

        // her combo, as in the Character Lab (owner, 2026-11-20: "update EaglesAscent's game with newest nyxara"); the
        // unattended tests keep her own cuts, as they were measured with
        if (!mSmoke && !mClimb && !mTour && !mWays && !mNature)
        {   // her combo, and her attacks as her gears have them (0.5.3: the Character Lab's light, at half speed)
            GetNyxaraKit().SetAttackCombo(0);
            GetNyxaraKit().SetHiggsfieldTrial(true, GearAttackPace);
            // and her gear's flair, with its own combo and pace, as her gear is put on (Update; owner, 2026-11-25: "i like
            // 3'd most - so add those to current nyxara's ingame version"; before her first gear plain, no light:
            // 2026-11-26, "normal nyxara should not have effects"; since 2026-11-27 her three in one, the Character Lab's 7th:
            // GearFlairStyle). CAUCASIAN_EAGLE_NYXARA_FLAIR=0: her light and her combo as they were before it, to compare;
            // =third each gear's third, flowing, as from 2026-11-25.
            mFlairOn = Env("CAUCASIAN_EAGLE_NYXARA_FLAIR") != "0";
            mFlairBlue = Env("CAUCASIAN_EAGLE_NYXARA_FLAIR") == "blue";   // (to compare: before her first gear SKY WHEEL in her own blue, as it was for a day)
            mFlairThird = Env("CAUCASIAN_EAGLE_NYXARA_FLAIR") == "third";
        }
        if (mNature || mShowTest || mBossFilm || mFolkTest || mTowerTest || mLockTest || mPathTest || mRadarTest) mTourShots = Env("CAUCASIAN_EAGLE_TOUR_SHOTS");
        if (mRideTest || mLockTest || mPathTest || mRadarTest)
        {   // (a new climb, its save beside its evidence)
            mSavedNest = 0; mSavedBeaten.clear(); mSavedGrowth = {}; mSavedJars.clear(); mSavedLeft.clear(); mSavedSouls.clear();
            if (!mSaveTest) { mSavePath = std::filesystem::path(mLog).parent_path() / (mLockTest ? "lock.sav" : mPathTest ? "path.sav" : mRadarTest ? "radar.sav" : "ride.sav"); mSaveTest = true; }
            std::error_code ignored; std::filesystem::remove(mSavePath, ignored);
            mGrowth = mSavedGrowth;
        }
        if (mSmoke || mClimb || mTour || mWays || mNature || mGround || mPointerTest || mLedger || mShowTest || mMapTest || mGather || mBossFilm || mCameraTest || mSideWalk || mSoulTest || mRideTest || mFolkTest || mTowerTest || mLockTest || mPathTest || mRadarTest)
        {
            session.Unattended = true;
            std::ofstream(mLog) << "seconds\tevent\tstation\tx\ty\tz\tgrounded\tmissing_ground\tflight\n";
            host.StartGame();
        }
        // what waited for the climb's first frame, done now (ReadyAtStart; CAUCASIAN_EAGLE_LOAD_AT_PLAY=1: as before)
        if (Env("CAUCASIAN_EAGLE_LOAD_AT_PLAY") != "1") ReadyAtStart(host);
        LoadMark("prepare: done");
        OutputDebugStringA("[PASS] Caucasian Eagle: the Eagle's Ascent is prepared.\n");
        return true;
    }

    bool EaglesAscentGame::Press(int key, bool allowed)
    {
        const bool down = allowed && !GameSession().Unattended && IsDoorwaysKeyDown(key);
        const bool pressed = down && !mKeys[static_cast<size_t>(key)];
        mKeys[static_cast<size_t>(key)] = down;
        return pressed;
    }

    void EaglesAscentGame::Notify(const std::wstring& title, const std::wstring& line, float seconds)
    {
        mNoticeTitle = title; mNoticeLine = line; mNotice = seconds;
    }

    void EaglesAscentGame::Evidence(const WorldState& world, const char* event)
    {
        std::ofstream log(mLog, std::ios::app); if (!log) return;
        const auto& p = world.MainPlayer;
        log << std::fixed << std::setprecision(2) << mClock << '\t' << event << '\t' << (mSmokeStation >= 0 ? mSmokeStation : mMap.Checkpoint) << '\t'
            << p.Position.x << '\t' << p.Position.y << '\t' << p.Position.z << '\t' << p.IsGrounded << '\t' << p.MissingAuthoritativeGround << '\t'
            << (p.TraversalMode == DoorwaysPlayerTraversalMode::Flight) << '\n';
    }

    float EaglesAscentGame::ScaleFrameTime(float realDeltaTime, bool inputAllowed)
    {
        return mPaused || mView.Open || mChart.Open || mGrowthOpen ? 0 : GetNyxaraKit().ScaleFrameTime(realDeltaTime, inputAllowed);
    }

    // Unattended (CAUCASIAN_EAGLE_DEMO=1): she is put on every station and must stand on its ground at its height; at
    // the last one she takes off and must rise. The evidence file ends with ASCENT_PASS or ASCENT_FAIL.
    void EaglesAscentGame::Smoke(DoorwaysGameHost& host, float realDt)
    {
        auto& p = host.World.MainPlayer; auto& session = GameSession();
        mSmokeClock += realDt;
        if (mClock < 3) return;
        const int stations = static_cast<int>(mMap.Stations.size());
        if (mSmokeStation < 0 || (mSmokeStation < stations && mSmokeClock > 1.5f))
        {
            if (mSmokeStation >= 0)
            {
                const auto& s = mMap.Stations[static_cast<size_t>(mSmokeStation)];
                const bool ok = p.IsGrounded && !p.MissingAuthoritativeGround && std::abs(p.Position.y - s.P.y) < 3;
                if (!ok) ++mSmokeBad;
                Evidence(host.World, ok ? "stood" : "stood_FAIL");
            }
            if (++mSmokeStation < stations) { mMap.Visit(host, mSmokeStation); Evidence(host.World, "station"); }
            else { session.FreeFlightTakeoff = true; mSmokeY = p.Position.y; Evidence(host.World, "takeoff"); }
            mSmokeClock = 0;
        }
        else if (mSmokeStation >= stations && mSmokeClock > 4)
        {
            const bool flew = p.TraversalMode == DoorwaysPlayerTraversalMode::Flight && p.Position.y - mSmokeY > 3;
            if (!flew) ++mSmokeBad;
            Evidence(host.World, flew ? "flew" : "flew_FAIL");
            Evidence(host.World, mSmokeBad == 0 ? "ASCENT_PASS" : "ASCENT_FAIL");
            mSmoke = false; PostQuitMessage(mSmokeBad == 0 ? 0 : 2);
        }
    }

    // Unattended (CAUCASIAN_EAGLE_DEMO=2, 2026-11-18): the whole climb from the shore, as a player would make it. On foot she
    // runs up the trail (W, Shift; the camera turned to the trail 8 m ahead). At each stretch only wings cross she takes
    // off at its launch mark (R), turns to its LAND mark, climbs over what is ahead (Space), flies (W), sinks to it (X),
    // lets W go over the mark and lands (R); then runs on. Nothing moves her but her keys. Fails if she makes no way for
    // 25 s, if a safety net takes her, or a crossing takes over 90 s. Ends CLIMB_PASS at the summit's station.
    void EaglesAscentGame::Climb(DoorwaysGameHost& host, float dt)
    {
        auto& session = GameSession(); auto& p = host.World.MainPlayer; auto& camera = host.World.MainCamera;
        session.ScriptedMove = 0; session.ScriptedFast = false; session.ScriptedJump = session.ScriptedDescend = false;
        if (mClock < 3 || mMap.Trail.size() < 4) return;
        const bool flying = p.TraversalMode == DoorwaysPlayerTraversalMode::Flight;
        const auto finish = [&](bool ok)
        {   // (and how often the rules held her on the way: at a face as drawn, from walking into the mountain; 2026-11-22)
            Evidence(host.World, ("climb_holds_wall_" + std::to_string(mMap.WallHolds) + "_into_" + std::to_string(mMap.IntoHolds) +
                                  "_steep_" + std::to_string(GetDoorwaysRuntimeSteepGroundStats().HeldMoves) +
                                  "_of_faces_" + std::to_string(GetDoorwaysRuntimeSteepGroundStats().Faces)).c_str());
            Evidence(host.World, ok ? "CLIMB_PASS" : "CLIMB_FAIL"); mClimb = false; PostQuitMessage(ok ? 0 : 2);
        };
        std::vector<const EaglesAscent::Flight*> flies;   // the stretches only wings cross, in order (flight lines FLYnn)
        for (const auto& f : mMap.Flights) if (f.Id.rfind("FLY", 0) == 0) flies.push_back(&f);
        const int stations = static_cast<int>(mMap.Stations.size());
        if (mClimbNext < stations)
        {
            const auto& s = mMap.Stations[static_cast<size_t>(mClimbNext)];
            if (!flying && std::hypot(p.Position.x - s.P.x, p.Position.z - s.P.z) < 12 && std::abs(p.Position.y - s.P.y) < 3)
            {
                mSmokeStation = mClimbNext; Evidence(host.World, "climb_station"); mSmokeStation = -1;
                if (++mClimbNext >= stations) { finish(true); return; }
            }
        }
        mClimbPhaseClock += dt;
        static float sampleAt = 0; if (mClock - sampleAt >= 1) { sampleAt = mClock; Evidence(host.World, ("climb_sample_" + std::to_string(static_cast<int>(mMap.Along)) + "_" + std::to_string(mClimbPhase)).c_str()); }
        if (mClimbPhase == 0)
        {   // on foot
            // the trail 8 m ahead, running, bends too (a careless runner: she cuts every corner; the parapets over a lower
            // leg must hold her). CAUCASIAN_EAGLE_CLIMB_CAREFUL=1: in a sharp bend 4 m ahead, at a jog.
            static const bool careful = Env("CAUCASIAN_EAGLE_CLIMB_CAREFUL") == "1";
            const size_t at = std::min(static_cast<size_t>(mMap.Along / EaglesAscent::TrailStep), mMap.Trail.size() - 4);
            const auto& t0 = mMap.Trail[at]; const auto& t1 = mMap.Trail[at + 1]; const auto& t3 = mMap.Trail[at + 3];
            const float h0 = std::atan2(t1.x - t0.x, t1.z - t0.z), h3 = std::atan2(t3.x - mMap.Trail[at + 2].x, t3.z - mMap.Trail[at + 2].z);
            const bool bend = careful && std::abs(std::remainder(h3 - h0, 6.2831853f)) > .87f;
            XMFLOAT3 aim = mMap.Trail[at + (bend ? 1 : 2)];
            if (!mClimbFell && mClimbLastY - p.Position.y > 2.5f && p.IsGrounded) { mClimbFell = true; Evidence(host.World, ("climb_fell_off_at_" + std::to_string(static_cast<int>(mMap.Along))).c_str()); }
            if (p.IsGrounded) { mClimbLastY = p.Position.y; mClimbFell = false; }
            if (mClimbFly < flies.size())
            {
                const auto& f = *flies[mClimbFly];
                const float d = std::hypot(p.Position.x - f.From.x, p.Position.z - f.From.z);
                if (d < 2.5f && std::abs(p.Position.y - f.From.y) < 3)
                { mClimbPhase = 1; mClimbPhaseClock = 0; Evidence(host.World, ("climb_launch_" + f.Id).c_str()); return; }
                if (d < 14) aim = f.From;                 // the launch mark when it is near: the trail goes no further
            }
            const float to = std::hypot(aim.x - p.Position.x, aim.z - p.Position.z);
            camera.Yaw = std::atan2(aim.x - p.Position.x, aim.z - p.Position.z);
            session.ScriptedMove = 'W'; session.ScriptedFast = to > 6 && !bend;
            if (mMap.Along > mClimbBest + 1) { mClimbBest = mMap.Along; mClimbStuck = 0; } else mClimbStuck += dt;
            if (mClimbStuck > 25) { Evidence(host.World, "climb_stuck"); finish(false); }
            return;
        }
        const auto& f = *flies[mClimbFly];
        const float dx = f.To.x - p.Position.x, dz = f.To.z - p.Position.z, flat = std::hypot(dx, dz);
        switch (mClimbPhase)
        {
        case 1:                                           // R
            session.FreeFlightEnd = false; session.FreeFlightTakeoff = true; session.FreeFlightLandSpeed = 0; mClimbPhase = 2; mClimbPhaseClock = 0; break;
        case 2:
            if (flying) mClimbPhase = 3;
            else if (mClimbPhaseClock > 6) { Evidence(host.World, "climb_no_takeoff"); finish(false); }
            break;
        case 3:
        {
            camera.Yaw = std::atan2(dx, dz);
            float need = f.To.y + 3, ahead = -1e9f;
            for (int i = 0; i <= 32; ++i)
            {
                const float t = static_cast<float>(i) / 32, h = mMap.FlightLand(p.Position.x + dx * t, p.Position.z + dz * t);
                if (flat * t > 3) need = std::max(need, h + 3);
                if (flat * t < 8) ahead = std::max(ahead, h);
            }
            if (p.Position.y < need - .3f) session.ScriptedJump = true;
            else if (flat < 30 && p.Position.y > f.To.y + 6) session.ScriptedDescend = true;
            if ((p.Position.y >= need - 1 || p.Position.y > ahead + 1.5f) && flat > .8f) session.ScriptedMove = 'W';
            else if (flat <= .8f && std::abs(p.Position.y - (f.To.y + 3)) < 3)
            { session.FreeFlightEnd = true; session.FreeFlightLandSpeed = LandSpeed; mClimbPhase = 4; mClimbPhaseClock = 0; }
            if (mClimbPhaseClock > 90) { Evidence(host.World, ("climb_never_crossed_" + f.Id).c_str()); finish(false); }
            break;
        }
        default:                                          // down onto the far side, then on foot again
            if (!flying && p.IsGrounded)
            {
                const bool ok = flat < 6 && std::abs(p.Position.y - f.To.y) < 3;
                Evidence(host.World, ((ok ? "climb_crossed_" : "climb_landed_off_") + f.Id).c_str());
                if (!ok) { finish(false); return; }
                ++mClimbFly; mClimbPhase = 0; mClimbBest = mMap.Along; mClimbStuck = 0;
            }
            else if (mClimbPhaseClock > 15) { Evidence(host.World, ("climb_no_landing_" + f.Id).c_str()); finish(false); }
        }
    }

    bool EaglesAscentGame::Standable(const DoorwaysRuntimeScene& scene, const XMFLOAT3& p, float& groundY)
    {
        const auto hit = QueryDoorwaysRuntimeSceneWalkableGroundInHeightRange(scene, p.x, p.z, p.y - 1.5f, p.y + 1.5f);
        if (!hit.Hit) return false;
        for (int k = 0; k < 6; ++k)
        {   // ground all round her too (not the lip of a drop)
            const float a = 6.2831853f * static_cast<float>(k) / 6;
            if (!QueryDoorwaysRuntimeSceneWalkableGroundInHeightRange(scene, p.x + 1.2f * std::cos(a), p.z + 1.2f * std::sin(a), hit.GroundY - 1.6f, hit.GroundY + 1.6f).Hit) return false;   // (stairs of 45 degrees)
        }
        groundY = hit.GroundY;
        return true;
    }

    float EaglesAscentGame::NestFooting(const DoorwaysRuntimeScene& scene, float x, float z, float nearY, float& groundY)
    {
        const auto ground = [&](float px, float pz, float lo, float hi, float& y)
        {
            const auto hit = QueryDoorwaysRuntimeSceneWalkableGroundInHeightRange(scene, px, pz, lo, hi);
            y = hit.GroundY;
            return hit.Hit;
        };
        float middle = 0, y = 0, worst = 0;
        if (!ground(x, z, nearY - .8f, nearY + .8f, middle)) return -1;
        for (int k = 0; k < 12; ++k)
        {
            const float a = 6.2831853f * static_cast<float>(k) / 12;
            for (const float r : {1.1f, 2.0f})
            {   // level under it
                if (!ground(x + r * std::cos(a), z + r * std::sin(a), middle - .6f, middle + .6f, y)) return -1;
                worst = std::max(worst, std::abs(y - middle));
            }
            if (!ground(x + 2.9f * std::cos(a), z + 2.9f * std::sin(a), middle - 1.5f, middle + .8f, y)) return -1;   // no drop beside it
        }
        if (worst > .3f) return -1;
        if (IsDoorwaysRuntimeSceneBlockedForPlayer(scene, {x, middle + .25f, z}, 1.95f, 1.4f)) return -1;   // nothing standing in it
        groundY = middle;
        return worst;
    }

    void EaglesAscentGame::Put(DoorwaysGameHost& host, const XMFLOAT3& at, float yaw)
    {
        auto& p = host.World.MainPlayer; auto& session = GameSession();
        p.Position = {at.x, at.y + .05f, at.z}; p.Yaw = yaw; p.VerticalVelocity = 0;
        p.TraversalMode = DoorwaysPlayerTraversalMode::Ground;
        session.FreeFlightEnd = true; session.ImpulseX = session.ImpulseZ = 0;
        host.World.MainCamera.Yaw = yaw; host.World.MainCamera.Pitch = -.12f;
        mSoulsFromSet = false;   // (she was put there: the souls on the line from where she was are not touched)
    }

    namespace
    {
        float WallMs()   // milliseconds since the last call: a frame's real length in an unattended run
        {
            static auto last = std::chrono::steady_clock::now();
            const auto now = std::chrono::steady_clock::now();
            const float ms = std::chrono::duration<float, std::milli>(now - last).count(); last = now; return ms;
        }
    }

    void EaglesAscentGame::Nature(DoorwaysGameHost& host, float dt)
    {
        auto& world = host.World; auto& session = GameSession(); auto& p = world.MainPlayer;
        session.ScriptedMove = 0; session.ScriptedFast = false;
        if (mClock < 3) return;
        mNatClock += dt;
        host.Combat.RestorePlayerHealth(world, 10000);
        const auto table = std::filesystem::path(mLog).parent_path() / "nature.tsv";
        const auto row = [&](const std::string& line) { std::ofstream(table, std::ios::app) << line << '\n'; };
        if (mNatPhase == 0)
        {   // eight spots up the way where grass grows beside it; trunks within 25 m of the way, one every 250 m or so
            std::ofstream(table, std::ios::trunc) << "what\tvalues\n";
            row("map\ttrees=" + std::to_string(mMap.TreeCount()) + "\tgrass=" + (mGrass.On() ? "on" : "off") + "\tmodels=" + (mTrees.On() ? "on" : "off"));
            const auto& T = mMap.Trail;
            std::vector<XMFLOAT3> green;
            for (size_t i = 0; i < T.size(); i += 12)
            {
                float y = 0; int n = 0;
                for (const float side : {-6.f, 6.f})
                {
                    const XMFLOAT3& a = T[i]; const XMFLOAT3& b = T[std::min(i + 1, T.size() - 1)];
                    const float ax = b.x - a.x, az = b.z - a.z, l = std::max(.01f, std::hypot(ax, az));
                    n += mGrass.Grows(a.x - az / l * side, a.z + ax / l * side, y) > .3f ? 1 : 0;
                }
                if (n >= 1) green.push_back(T[i]);
            }
            for (int k = 0; k < 8 && !green.empty(); ++k) mNatSpots.push_back(green[(green.size() - 1) * static_cast<size_t>(k) / 7]);
            float lastAt = -1e9f;
            for (size_t i = 0; i < T.size() && mNatTrunks.size() < 24; i += 4)
            {
                const float at = static_cast<float>(i) * EaglesAscent::TrailStep;
                if (at - lastAt < 250) continue;
                EaglesAscent::Trunk t;
                if (!mMap.NearestTrunk(T[i].x, T[i].y, T[i].z, 25.f, t) || t.R < .15f) continue;
                if (std::abs(mMap.Land(t.X, t.Z) - t.Y) > 1.2f) continue;          // (on the land, not a rock face)
                float dx = T[i].x - t.X, dz = T[i].z - t.Z; const float l = std::max(.01f, std::hypot(dx, dz)); dx /= l; dz /= l;
                const float sx = t.X + dx * (t.R + 3.5f), sz = t.Z + dz * (t.R + 3.5f), sy = mMap.Land(sx, sz);
                const float slope = std::abs(sy - t.Y) / (t.R + 3.5f);
                if (slope > .45f) continue;
                EaglesAscent::Trunk other;   // (no second trunk on the way in)
                if (mMap.NearestTrunk(t.X + dx * (t.R + 1.8f), sy, t.Z + dz * (t.R + 1.8f), .9f, other) && (other.X != t.X || other.Z != t.Z)) continue;
                mNatTrunks.push_back(t); lastAt = at;
            }
            row("picked\tspots=" + std::to_string(mNatSpots.size()) + "\ttrunks=" + std::to_string(mNatTrunks.size()));
            if (mNatSpots.empty()) { ++mNatBad; row("NO_GREEN_SPOT"); }
            mNatPhase = 1; mNatPick = 0; mNatClock = 0; mNatMs = 0; mNatFrames = 0;
            return;
        }
        if (mNatPhase == 1)
        {   // grass: stood on the way, looking along it; then to the side
            if (mNatPick >= static_cast<int>(mNatSpots.size())) { mNatPhase = 4; mNatPick = 0; mNatClock = 0; mNatFilm = -1; return; }
            const auto& T = mMap.Trail;
            const XMFLOAT3 at = mNatSpots[static_cast<size_t>(mNatPick)];
            size_t i = 0; float best = 1e30f;
            for (size_t k = 0; k < T.size(); ++k) { const float d = (T[k].x - at.x) * (T[k].x - at.x) + (T[k].z - at.z) * (T[k].z - at.z); if (d < best) { best = d; i = k; } }
            const XMFLOAT3& b = T[std::min(i + 2, T.size() - 1)];
            const float yaw = std::atan2(b.x - at.x, b.z - at.z);
            if (mNatClock < dt * 1.5f) Put(host, at, yaw);
            world.MainCamera.Yaw = mNatClock < 4.5f ? yaw : yaw + 1.3f; world.MainCamera.Pitch = -.18f;
            if (mNatClock > 2.5f && mNatClock < 4.f) { mNatMs += WallMs(); ++mNatFrames; } else WallMs();   // (wall-clock: unattended runs step a fixed dt)
            if (mNatClock > 4.f && mNatClock - dt <= 4.f)
            {
                mTourShot = L"grass_" + std::to_wstring(mNatPick) + L"_along";
                std::ostringstream line; line << std::fixed << std::setprecision(1) << "grass\t" << mNatPick << "\ty=" << at.y << "\ttufts=" << mGrass.TuftsDrawn
                                              << "\tsquares=" << mGrass.CellsDrawn << "\tframe_ms=" << (mNatFrames ? mNatMs / static_cast<float>(mNatFrames) : 0.f);
                line << "\t" << mTrees.Report();
                if (mGrass.TuftsDrawn < 2000) { ++mNatBad; line << "\tTHIN"; }
                row(line.str());
            }
            if (mNatClock > 6.f && mNatClock - dt <= 6.f) mTourShot = L"grass_" + std::to_wstring(mNatPick) + L"_side";
            if (mNatClock > 6.3f) { ++mNatPick; mNatClock = 0; mNatMs = 0; mNatFrames = 0; }
            return;
        }
        if (mNatPhase == 3) { NatureMenu(host); return; }
        if (mNatPhase == 4)
        {   // the wind (2026-12-01): the tallest tree of the trunks picked, 1.2 times its height off toward the way, the view
            // tilted up into its crown; 40 frames 0.1 s apart (wind_00 .. wind_39: a film of its sway;
            // CAUCASIAN_EAGLE_TREE_WIND=0, the same still)
            constexpr int Frames = 40; constexpr float Every = .1f, Settle = 1.5f;
            if (mNatTrunks.empty()) { mNatPhase = 2; mNatPick = 0; mNatClock = 0; return; }
            size_t tall = 0;
            for (size_t i = 1; i < mNatTrunks.size(); ++i) if (mNatTrunks[i].H > mNatTrunks[tall].H) tall = i;
            const auto& t = mNatTrunks[tall];
            const float off = std::clamp(t.H * 1.2f, 16.f, 50.f);
            if (mNatClock < dt * 1.5f)
            {
                float best = 1e30f; XMFLOAT3 near2{};
                for (const auto& q : mMap.Trail) { const float d = (q.x - t.X) * (q.x - t.X) + (q.z - t.Z) * (q.z - t.Z); if (d < best) { best = d; near2 = q; } }
                float dx = near2.x - t.X, dz = near2.z - t.Z; const float l = std::max(.01f, std::hypot(dx, dz)); dx /= l; dz /= l;
                mNatFrom = {t.X + dx * off, 0, t.Z + dz * off}; mNatFrom.y = mMap.Land(mNatFrom.x, mNatFrom.z);
                Put(host, mNatFrom, std::atan2(-dx, -dz));
            }
            world.MainCamera.Yaw = std::atan2(t.X - mNatFrom.x, t.Z - mNatFrom.z); world.MainCamera.Pitch = .40f;
            const int k = mNatClock > Settle ? static_cast<int>((mNatClock - Settle) / Every) : -1;
            if (k > mNatFilm && k < Frames)
            {
                if (k == 0)
                {
                    std::ostringstream line; line << std::fixed << std::setprecision(1) << "wind\ttree_h=" << t.H << "\tfrom=" << off
                                                  << "\tat=" << t.X << "," << t.Y << "," << t.Z << "\t" << mTrees.Report();
                    row(line.str());
                }
                mNatFilm = k; mTourShot = (k < 10 ? L"wind_0" : L"wind_") + std::to_wstring(k);
            }
            if (mNatClock > Settle + Frames * Every + .3f) { mNatPhase = 2; mNatPick = 0; mNatClock = 0; }
            return;
        }
        if (mNatPhase == 2)
        {   // trees: 3.5 m from a trunk's bark, running at it for 2.4 s
            if (mNatPick >= static_cast<int>(mNatTrunks.size()))
            {
                row("trees\ttries=" + std::to_string(mNatTrunks.size()) + "\treached=" + std::to_string(mNatReached) + "\tthrough=" + std::to_string(mNatThrough));
                if (mNatTrunks.empty()) { ++mNatBad; row("NO_TRUNKS"); }
                if (mMap.TreesHold && mNatThrough > 0) ++mNatBad;
                row(std::string("trees_hold\t") + (mMap.TreesHold ? "yes" : "no (CAUCASIAN_EAGLE_TREES=0: the baseline)"));
                mNatPhase = 3; mNatClock = 0;   // then her menu (Esc) and its settings window, pictured
                return;
            }
            const auto& t = mNatTrunks[static_cast<size_t>(mNatPick)];
            if (mNatClock < dt * 1.5f)
            {
                const XMFLOAT3 trail = mMap.Trail[0];
                (void)trail;
                float best = 1e30f; XMFLOAT3 near2{};
                for (const auto& q : mMap.Trail) { const float d = (q.x - t.X) * (q.x - t.X) + (q.z - t.Z) * (q.z - t.Z); if (d < best) { best = d; near2 = q; } }
                float dx = near2.x - t.X, dz = near2.z - t.Z; const float l = std::max(.01f, std::hypot(dx, dz)); dx /= l; dz /= l;
                mNatFrom = {t.X + dx * (t.R + 3.5f), 0, t.Z + dz * (t.R + 3.5f)}; mNatFrom.y = mMap.Land(mNatFrom.x, mNatFrom.z);
                Put(host, mNatFrom, std::atan2(-dx, -dz));
                mNatClosest = 1e30f;
            }
            const float yaw = std::atan2(t.X - mNatFrom.x, t.Z - mNatFrom.z);
            world.MainCamera.Yaw = yaw; p.Yaw = yaw;
            if (mNatClock > .3f) { session.ScriptedMove = 'W'; session.ScriptedFast = true; }
            mNatClosest = std::min(mNatClosest, std::hypot(p.Position.x - t.X, p.Position.z - t.Z));
            if (mNatClock > 1.2f && mNatClock - dt <= 1.2f && mNatPick < 3) mTourShot = L"trunk_" + std::to_wstring(mNatPick);
            if (mNatClock > 2.7f)
            {
                const float fx = t.X - mNatFrom.x, fz = t.Z - mNatFrom.z, fl = std::max(.01f, std::hypot(fx, fz));
                const float past = ((p.Position.x - t.X) * fx + (p.Position.z - t.Z) * fz) / fl;   // > 0: beyond the trunk's middle
                // into the bark (her middle nearer the trunk's than its radius and a little of her own width): she went in or
                // through. Held at the bark and then slid round it is what a body against a round trunk does.
                const bool through = mNatClosest < t.R + .15f;
                const bool reached = mNatClosest < t.R + 1.0f;
                mNatThrough += through ? 1 : 0; mNatReached += reached ? 1 : 0;
                std::ostringstream line; line << std::fixed << std::setprecision(2) << "trunk\t" << mNatPick << "\tr=" << t.R << "\th=" << t.H << "\tclosest=" << mNatClosest
                                              << "\tpast=" << past << "\t" << (through ? "THROUGH" : reached ? (past > t.R ? "held_slid_round" : "held") : "not_reached") << "\tat=" << t.X << "," << t.Y << "," << t.Z;
                row(line.str());
                ++mNatPick; mNatClock = 0;
            }
        }
    }

    // (the nature test's last phase: her menu and its settings window open; tools\release\Save-GameWindow.ps1 pictures them)
    void EaglesAscentGame::NatureMenu(DoorwaysGameHost& host)
    {
        auto& world = host.World;
        const auto table = std::filesystem::path(mLog).parent_path() / "nature.tsv";
        const auto row = [&](const std::string& line) { std::ofstream(table, std::ios::app) << line << '\n'; };
        if (mNatClock < .1f) { mPaused = true; mMenuRow = 3; }                      // Esc: her menu, Settings chosen
        if (mNatClock > 1.f && mNatPick != 100 && mNatPick < 101) { mNatPick = 100; row(std::string("menu\topen=") + (mPaused ? "yes" : "no") + "\trows=" + std::to_string(MenuRows)); if (!mPaused) ++mNatBad; }
        if (mNatClock > 4.f && mNatPick == 100) { mNatPick = 101; Settings::Open(); }   // Settings taken
        if (mNatClock > 5.f && mNatPick == 101) { mNatPick = 102; row(std::string("settings\topen=") + (Settings::IsOpen() ? "yes" : "no")); if (!Settings::IsOpen()) ++mNatBad; }
        if (mNatClock > 8.f && mNatPick == 102)
        {
            mNatPick = 103; Settings::Close(); mPaused = false;
            row(mNatBad == 0 ? "NATURE_PASS" : "NATURE_FAIL\tbad=" + std::to_string(mNatBad));
            Evidence(world, mNatBad == 0 ? "NATURE_PASS" : "NATURE_FAIL");
            mNature = false; PostQuitMessage(mNatBad == 0 ? 0 : 2);
        }
    }

    // The pointer in the game's window, for her menu and her window (I): client pixels, -1 where there is none (the
    // window not in front, an unattended run); the pointer test's own pointer in its place.
    EaglesAscentGame::Mouse EaglesAscentGame::ReadMouse(bool inputAllowed) const
    {
        Mouse m;
        if (mPointerTest || mMapTest || mRadarTest) { m.X = mPtX; m.Y = mPtY; m.Down = mPtDown; m.Right = mPtRight; m.Wheel = mPtWheel; }
        else if (inputAllowed && !GameSession().Unattended)
        {
            POINT point{};
            if (GetCursorPos(&point) && ScreenToClient(GetForegroundWindow(), &point)) { m.X = static_cast<float>(point.x); m.Y = static_cast<float>(point.y); }
            m.Down = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
            m.Right = (GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0;
            m.Wheel = static_cast<float>(GameSession().PointerWheel) / 120.f;
        }
        m.Click = m.Down && !mMouse.Down;
        m.Moved = std::abs(m.X - mMouse.X) + std::abs(m.Y - mMouse.Y) > .5f;
        return m;
    }

    // A double click: the pointer's button pressed twice within the desktop's double-click time, the pointer nearly
    // where it was (GameConstants.h). Read once a frame (Update), whatever is open, so that a press from before a map
    // was opened is not half of one.
    bool EaglesAscentGame::DoubleClicked(float realDt)
    {
        mSinceClick += realDt;
        if (!mMouse.Click || mMouse.X < 0) return false;
        // (an unattended run has no desktop to ask: half a second)
        const float within = GameSession().Unattended ? .5f : std::clamp(static_cast<float>(GetDoubleClickTime()) / 1000.f, DoubleClickLeast, DoubleClickMost);
        const bool twice = mSinceClick <= within && std::hypot(mMouse.X - mClickX, mMouse.Y - mClickY) <= DoubleClickPixels * (std::max)(mHudS, 1.f);
        mSinceClick = twice ? 1e9f : 0.f; mClickX = mMouse.X; mClickY = mMouse.Y;   // (a third press soon after is not another double click)
        return twice;
    }

    // Her pin put on the land at (x, z), or taken off ('onPin': it was double-clicked itself). Not put beyond the
    // land's own reach (the sea round the mountain is within it).
    void EaglesAscentGame::PutPin(float x, float z, bool onPin)
    {
        if (onPin) { mPinned = false; mPinReached = 0; Sound::PlayUi("ui/close", .55f); return; }
        const XMFLOAT4 reach = mMap.Reach();
        if (reach.z > reach.x && reach.w > reach.y && (x < reach.x || x > reach.z || z < reach.y || z > reach.w)) { Sound::PlayUi("ui/deny", .5f); return; }
        const float land = mMap.Land(x, z);
        mPin = {x, land > -1e8f ? (std::max)(0.f, land) : 0.f, z}; mPinned = true; mPinReached = 0;
        Sound::PlayUi("ui/buy", .55f);
    }

    // The map's lines and signs, for the detailed map (M, then Tab) and for the radar: the way, the rings, the footpaths
    // between them, the caves, the Eagle Nests, the summit and the shore, the cities, the stables, the bosses and the
    // groups not yet beaten. 'words': what the pointer over a sign shows, the land's height and the zones' names (the
    // detailed map's; the radar reads none of them). Her, the view and her pin are the caller's to set.
    void EaglesAscentGame::MapData(AscentMap::Data& d, bool words) const
    {
        d.Trail = &mMap.Trail; d.Rings = &mMap.Rings(); d.Caves = &mCaveLines; d.Summit = mMap.Summit;
        d.Paths.clear(); d.Marks.clear();
        for (const auto& walk : mMap.RingPaths()) d.Paths.push_back(&walk.P);   // (the walk paths between the rings)
        const std::wstring none;
        const auto height = [](float y) { return std::to_wstring(static_cast<int>(std::lround((std::max)(0.f, y)))) + L" m high"; };
        for (size_t i = 0; i < mMap.Nests.size(); ++i)
        {
            const auto& n = mMap.Nests[i];
            const bool saved = n.Station == mSavedNest;
            d.Marks.push_back({n.P, saved ? AscentMap::NestSaved : AscentMap::Nest, words ? L"Eagle Nest " + std::to_wstring(i + 1) : none,
                               words ? height(n.P.y) + (saved ? L"  -  her save is here" : L"  -  H saves") : none, 0});
        }
        if (!mMap.Stations.empty())
        {
            const auto top = std::max_element(mMap.Stations.begin(), mMap.Stations.end(), [](const auto& a, const auto& b) { return a.P.y < b.P.y; });
            d.Marks.push_back({top->P, AscentMap::Summit, words ? std::wstring(L"Amiran's summit") : none, words ? height(top->P.y) + L"  -  the end of the way" : none, 0});
            d.Marks.push_back({mMap.Stations.front().P, AscentMap::Start, words ? std::wstring(L"The shore") : none, words ? std::wstring(L"Where the climb begins") : none, 0});
        }
        for (const auto& c : mMap.CliffCities)     // (2026-11-28, the owner: "i cant see it on map M or M+tab")
            d.Marks.push_back({c.Middle, AscentMap::City, words ? std::wstring(c.Name()) : none,
                               words ? height(c.Middle.y) + L"  -  " + std::to_wstring(c.Buildings) + L" buildings on " + std::to_wstring(c.Levels) + L" terraces" : none, c.Tint()});
        for (const auto& st : mMap.RingStables)
            d.Marks.push_back({st.P, AscentMap::Stable,
                               words ? std::wstring(st.Ring == 1 ? L"The fire horse's stable" : st.Ring == 2 ? L"The frost horse's stable" : L"The Caucasian horse's stable") : none,
                               words ? height(st.P.y) + L"  -  where its horse is kept" : none, std::clamp(st.Ring, 0, 2)});
        if (mCreaturesOn)
        {
            const auto& beaten = mCreatures.MountainBeaten();
            const std::unordered_set<std::string_view> gone(beaten.begin(), beaten.end());   // (the radar asks four times a second: each asked once)
            std::vector<int> left(mMap.Placements.size(), 0);
            std::vector<std::vector<std::pair<int, int>>> kinds(words ? mMap.Placements.size() : 0);   // (kind, how many) left in each group
            for (const auto& c : mCreatureList)
            {
                if (c.Group < 0 || c.Group >= static_cast<int>(left.size()) || gone.count(c.Id) != 0) continue;
                ++left[static_cast<size_t>(c.Group)];
                if (!words) continue;
                auto& k = kinds[static_cast<size_t>(c.Group)];
                auto found = std::find_if(k.begin(), k.end(), [&](const auto& e) { return e.first == c.Kind; });
                if (found == k.end()) k.push_back({c.Kind, 1}); else ++found->second;
            }
            for (size_t i = 0; i < mMap.Placements.size(); ++i)
            {
                const auto& pl = mMap.Placements[i];
                std::wstring who;
                if (words)
                    for (const auto& [kind, count] : kinds[i]) who += (who.empty() ? L"" : L", ") + (count > 1 ? std::to_wstring(count) + L" " : L"") + Journey::KindTitle(kind);
                if (pl.Boss)
                    d.Marks.push_back({pl.P, left[i] ? AscentMap::Boss : AscentMap::BossBeaten, words ? std::wstring(Journey::KindTitle(Journey::KindByName(pl.Kinds[0]))) : none,
                                       words ? (left[i] ? height(pl.P.y) + L"  -  a boss" : std::wstring(L"Beaten")) : none, left[i], static_cast<int>(i)});
                else if (left[i])
                    d.Marks.push_back({pl.P, pl.Cave >= 0 ? AscentMap::CaveGroup : AscentMap::Group, who, words ? height(pl.P.y) + (pl.Cave >= 0 ? L"  -  in a cave" : L"") : none,
                                       left[i], static_cast<int>(i)});
            }
        }
        if (!words) return;
        d.Land = [this](float x, float z) { return mMap.Land(x, z); };
        d.ZoneAt = [this](float y)
        {
            const auto* zone = mMap.ZoneAt(y);
            std::wstring place = zone ? Words(zone->Name) : L"";
            if (const size_t cut = place.find(L' '); cut != std::wstring::npos && place.size() > 5 && place[0] == L'M' && place[1] == L'A') place = place.substr(cut + 1);
            if (const size_t cut = place.find(L' '); cut != std::wstring::npos && place.size() > 1 && std::iswupper(place[0]) && std::iswupper(place[1])) place = place.substr(cut + 1);
            return place;
        };
    }

    // The radar's and her pin's test (EaglesAscentGame.h). Played as a player plays it: the pointer by the test's own
    // (ReadMouse), its button pressed twice for a double click.
    void EaglesAscentGame::RadarTest(DoorwaysGameHost& host, float realDt)
    {
        auto& world = host.World; auto& session = GameSession(); auto& p = world.MainPlayer; auto& cam = world.MainCamera;
        if (mClock < 3 || !world.RuntimeScene || !world.RuntimeScene->Loaded || mMap.Trail.empty() || mHudW <= 0) return;
        host.Combat.RestorePlayerHealth(world, 10000);   // (she is kept whole)
        const auto table = std::filesystem::path(mLog).parent_path() / "radar.tsv";
        const auto fault = [&](const char* why) { ++mRadarBad; std::ofstream(table, std::ios::app) << "fault\t" << why << '\n'; };
        const auto check = [&](bool ok, const char* why) { if (!ok) fault(why); };
        const auto row = [&](const char* name, std::initializer_list<std::pair<const char*, float>> values)
        {
            std::ofstream out(table, std::ios::app);
            out << name << std::fixed << std::setprecision(3);
            for (const auto& value : values) out << '\t' << value.first << '=' << value.second;
            out << '\n';
        };
        const auto picture = [&](const wchar_t* name) { if (!mTourShots.empty()) mHudShot = name; };
        const auto trailAt = [&](float along) { return mMap.Trail[static_cast<size_t>(std::clamp(along / EaglesAscent::TrailStep, 0.f, static_cast<float>(mMap.Trail.size() - 1)))]; };
        const auto finish = [&]
        {
            mRadarForced = -1; mPtDown = false;
            const char* verdict = mRadarBad == 0 ? "RADAR_PASS" : "RADAR_FAIL";
            std::ofstream(table, std::ios::app) << verdict << "\tbad=" << mRadarBad << '\n';
            Evidence(world, verdict); mRadarTest = false; PostQuitMessage(mRadarBad == 0 ? 0 : 2);
        };
        enum : int { AtPlace, AtView, AtMap, AtAhead, AtAside, AtNorth, AtFar, AtFly, AtLanded, AtReached, AtNest };
        const auto go = [&](int next) { mRadarStep = next; mRadarClock = 0; mRadarOnce = 0; };
        constexpr float Along = 60.f;   // m up the way: where she stands
        if (mRadarStep < 0)
        {   // on the way near its start, facing up it; the camera free; the radar turning with the view
            std::ofstream(table, std::ios::trunc) << "step\twhat\n";
            const XMFLOAT3 before = trailAt(Along - 4.f), after = trailAt(Along + 4.f);
            mRadarHome = trailAt(Along);
            if (float ground = mRadarHome.y; Standable(*world.RuntimeScene, mRadarHome, ground)) mRadarHome.y = ground;
            mRadarYaw = std::atan2(after.x - before.x, after.z - before.z);
            Put(host, mRadarHome, mRadarYaw);
            GetNyxaraKit().SetCameraLock(0);
            mRadarForced = 0; mPtX = mHudW * .5f; mPtY = mHudH * .5f; mPtDown = false;
            go(AtPlace);
            return;
        }
        mRadarClock += realDt;
        const float t = mRadarClock;
        const bool once = mRadarOnce == 0;
        const AscentMap::RadarDrawn drawn = mChart.LastRadar();   // (as the last frame's HUD drew it)
        const float rim = RadarRadius * std::clamp(mHudS, .8f, 1.5f);
        const auto about = [](float value, float want, float by) { return std::abs(value - want) <= by; };
        const auto yes = [](bool value) { return value ? 1.f : 0.f; };
        // the pointer's button pressed twice: down for .1 s from 'from' at (x0, y0), and again 'gap' s later at (x1, y1)
        mPtDown = false;
        const auto twoPresses = [&](float from, float gap, float x0, float y0, float x1, float y1)
        {
            if (t < from || t >= from + gap + .35f) return;
            if (t < from + gap - .05f) { mPtX = x0; mPtY = y0; } else { mPtX = x1; mPtY = y1; }
            mPtDown = (t >= from && t < from + .1f) || (t >= from + gap && t < from + gap + .1f);
        };
        switch (mRadarStep)
        {
        case AtPlace:   // on her feet, the view up the way: the radar as she plays
            cam.Yaw = mRadarYaw;
            if (t >= 1.2f && once && p.IsGrounded)
            {
                mRadarOnce = 1; mRadarScale = drawn.Scale;
                row("play", {{"rows", static_cast<float>(drawn.Rows)}, {"lines", static_cast<float>(drawn.Lines)}, {"signs", static_cast<float>(drawn.Signs)},
                             {"px_a_metre", drawn.Scale}, {"up", drawn.Up}, {"view_yaw", cam.Yaw}, {"reach", mRadarReach}, {"rim_px", rim}});
                check(drawn.Rows >= 40, "no_picture_in_the_radar");
                check(drawn.Lines >= 4, "the_way_not_in_the_radar");                       // (she stands on it)
                check(about(std::remainder(drawn.Up - cam.Yaw, XM_2PI), 0, .02f), "the_radar_not_turned_with_the_view");
                check(about(mRadarReach, RadarReachOnFoot, 1.f), "reach_on_foot");
                check(about(drawn.Scale, rim * AscentMap::RadarSeen / RadarReachOnFoot, .02f), "radar_scale");
                check(!drawn.Pin && !mPinned, "a_pin_before_any");
                picture(L"radar_1_play");
            }
            if (once && t >= 8.f) { fault("not_on_her_feet"); finish(); return; }
            if (mRadarOnce == 1 && t >= 1.8f) { mView.Toggle(session, cam, mMap.Trail, mMap.Summit, mMap.Reach()); mView.Explored = true; go(AtView); }   // (as M does)
            break;
        case AtView:    // M, the mountain in 3D; Space, to her; a double click on the land: her pin under the pointer
        {
            const float x = mHudW * .56f, y = mHudH * .62f;
            if (t >= .3f && once) { mViewHome = true; mRadarOnce = 1; }
            twoPresses(1.4f, .25f, x, y, x, y);
            if (mRadarOnce == 1 && (mPinned || t >= 2.1f))
            {   // (the frame after it was put: where that view's own camera had it then, mRadarPinX and Y)
                mRadarOnce = 2;
                const float land = mMap.Land(mPin.x, mPin.z);
                row("pin_3d", {{"pinned", yes(mPinned)}, {"x", mPin.x}, {"y", mPin.y}, {"z", mPin.z}, {"land", land}, {"on_screen", yes(mRadarPinOn)},
                               {"screen_x", mRadarPinX}, {"screen_y", mRadarPinY}, {"pointer_x", x}, {"pointer_y", y},
                               {"from_her", std::hypot(mPin.x - p.Position.x, mPin.z - p.Position.z)}, {"at_s", t}});
                check(mView.Open && session.FreeCursor, "the_mountain_not_open");
                check(mPinned, "double_click_3d_no_pin");
                check(mRadarPinOn && std::hypot(mRadarPinX - x, mRadarPinY - y) <= 2.f, "pin_3d_not_under_the_pointer");
                check(about(mPin.y, (std::max)(0.f, land), .05f), "pin_3d_not_on_the_land");
                picture(L"radar_2_pin_3d");
            }
            // her pin double-clicked (where it is on the screen now): taken off
            if (mRadarPinOn) twoPresses(2.6f, .25f, mRadarPinX, mRadarPinY, mRadarPinX, mRadarPinY); else twoPresses(2.6f, .25f, x, y, x, y);
            if (t >= 3.3f && mRadarOnce == 2) { mRadarOnce = 3; row("pin_3d_off", {{"pinned", yes(mPinned)}}); check(!mPinned, "double_click_on_her_pin_3d_kept_it"); }
            twoPresses(3.6f, .25f, mHudW * .5f, 6.f, mHudW * .5f, 6.f);   // the top of the screen (the sky, or far land): told, not judged
            if (t >= 4.3f && mRadarOnce == 3) { mRadarOnce = 4; row("pin_3d_top", {{"pinned", yes(mPinned)}, {"x", mPin.x}, {"z", mPin.z}}); }
            if (t >= 4.5f)
            {   // Tab: the detailed map
                if (!mChart.Loaded()) { fault("no_detailed_map"); finish(); return; }
                mPinned = false; mView.Hide(session, cam); mChart.Show(p.Position); go(AtMap);
            }
            break;
        }
        case AtMap:     // Tab, the detailed map at her: a double click 120 m east and 80 m north of her
        {
            const XMFLOAT2 at = mChart.ScreenOf(p.Position.x + 120.f, p.Position.z + 80.f);
            twoPresses(.8f, .25f, at.x, at.y, at.x, at.y);
            if (t >= 1.5f && once)
            {
                mRadarOnce = 1;
                row("pin_map", {{"pinned", yes(mPinned)}, {"east_of_her", mPin.x - p.Position.x}, {"north_of_her", mPin.z - p.Position.z}, {"y", mPin.y},
                                {"land", mMap.Land(mPin.x, mPin.z)}, {"px_a_metre", mChart.Scale()}});
                check(mChart.Open && session.FreeCursor, "the_map_not_open");
                check(mPinned, "double_click_map_no_pin");
                check(about(mPin.x, p.Position.x + 120.f, .2f) && about(mPin.z, p.Position.z + 80.f, .2f), "pin_map_not_under_the_pointer");
                check(about(mPin.y, (std::max)(0.f, mMap.Land(mPin.x, mPin.z)), .05f), "pin_map_not_on_the_land");
                picture(L"radar_3_pin_map");
            }
            const XMFLOAT2 on = mChart.ScreenOf(mPin.x, mPin.z);
            twoPresses(1.9f, .25f, on.x, on.y, on.x, on.y);                // her pin double-clicked: taken off
            if (t >= 2.6f && mRadarOnce == 1) { mRadarOnce = 2; row("pin_map_off", {{"pinned", yes(mPinned)}}); check(!mPinned, "double_click_on_her_pin_map_kept_it"); }
            twoPresses(2.9f, .9f, at.x, at.y, at.x, at.y);                 // two presses .9 s apart: not a double click
            if (t >= 4.2f && mRadarOnce == 2) { mRadarOnce = 3; row("slow", {{"pinned", yes(mPinned)}}); check(!mPinned, "two_slow_presses_made_a_pin"); }
            twoPresses(4.8f, .25f, at.x, at.y, at.x + 60.f, at.y + 30.f);  // two presses 67 px apart: not one
            if (t >= 5.5f && mRadarOnce == 3) { mRadarOnce = 4; row("apart", {{"pinned", yes(mPinned)}}); check(!mPinned, "two_presses_apart_made_a_pin"); mChart.ShowAt(0, 0, 0); }
            twoPresses(6.3f, .25f, 12.f, mHudH * .5f, 12.f, mHudH * .5f);   // the whole map: off the picture's side: no pin
            if (t >= 7.f && mRadarOnce == 4) { mRadarOnce = 5; row("off_the_picture", {{"pinned", yes(mPinned)}, {"px_a_metre", mChart.Scale()}}); check(!mPinned, "a_pin_off_the_picture"); mChart.Show(p.Position); }
            const XMFLOAT3 ahead = trailAt(Along + 80.f);                   // her pin 80 m up the way
            const XMFLOAT2 up = mChart.ScreenOf(ahead.x, ahead.z);
            if (mRadarOnce == 5) twoPresses(7.6f, .25f, up.x, up.y, up.x, up.y);
            if (t >= 8.3f && mRadarOnce == 5)
            {
                mRadarOnce = 6;
                row("pin_up_the_way", {{"pinned", yes(mPinned)}, {"off_m", std::hypot(mPin.x - ahead.x, mPin.z - ahead.z)}, {"from_her", std::hypot(mPin.x - p.Position.x, mPin.z - p.Position.z)}});
                check(mPinned && about(mPin.x, ahead.x, .2f) && about(mPin.z, ahead.z, .2f), "pin_up_the_way");
            }
            if (t >= 8.5f) { session.EscapePressed = true; go(AtAhead); }
            break;
        }
        case AtAhead:   // she plays; the view toward her pin: it is straight up the glass, as far as it is
        case AtAside:   // the view a quarter turn to the right of it: it is at the left of the glass
        case AtNorth:   // the north up: it is where the east and the north put it, whatever the view
        {
            const float dx = mPin.x - p.Position.x, dz = mPin.z - p.Position.z, flat = std::hypot(dx, dz);
            cam.Yaw = std::atan2(dx, dz) + (mRadarStep == AtAhead ? 0.f : XM_PIDIV2);
            mRadarForced = mRadarStep == AtNorth ? 1 : 0;
            if (t >= 1.2f && once)
            {
                mRadarOnce = 1;
                row(mRadarStep == AtAhead ? "ahead" : mRadarStep == AtAside ? "aside" : "north_up",
                    {{"pin", yes(drawn.Pin)}, {"in_glass", yes(drawn.PinInGlass)}, {"x", drawn.PinX}, {"y", drawn.PinY}, {"metres", flat}, {"px_a_metre", drawn.Scale},
                     {"up", drawn.Up}, {"view_yaw", cam.Yaw}, {"east", dx}, {"north", dz}});
                check(!mChart.Open && !mView.Open && !session.FreeCursor, "esc_did_not_close_the_map");
                check(mPinned && drawn.Pin && drawn.PinInGlass, "pin_not_in_the_glass");
                if (mRadarStep == AtAhead) check(std::abs(drawn.PinX) <= 1.5f && about(drawn.PinY, -flat * drawn.Scale, 1.5f), "pin_ahead_not_at_the_top");
                else if (mRadarStep == AtAside) check(std::abs(drawn.PinY) <= 1.5f && about(drawn.PinX, -flat * drawn.Scale, 1.5f), "pin_not_at_the_left");
                else check(drawn.Up == 0 && about(drawn.PinX, dx * drawn.Scale, 1.5f) && about(drawn.PinY, -dz * drawn.Scale, 1.5f), "north_up_pin_misplaced");
                picture(mRadarStep == AtAhead ? L"radar_4_pin_ahead" : mRadarStep == AtAside ? L"radar_5_pin_at_the_left" : L"radar_6_north_up");
            }
            if (t >= 1.7f) { const int next = mRadarStep + 1; if (next == AtFar) mRadarForced = 0; go(next); }
            break;
        }
        case AtFar:     // her pin 600 m up the way: an arrowhead on the rim toward it
        {
            if (once) { const XMFLOAT3 far600 = trailAt(Along + 600.f); PutPin(far600.x, far600.z, false); mRadarOnce = 1; break; }
            const float dx = mPin.x - p.Position.x, dz = mPin.z - p.Position.z;
            cam.Yaw = std::atan2(dx, dz);
            if (t >= 1.2f && mRadarOnce == 1)
            {
                mRadarOnce = 2;
                row("far", {{"pin", yes(drawn.Pin)}, {"in_glass", yes(drawn.PinInGlass)}, {"x", drawn.PinX}, {"y", drawn.PinY}, {"metres", std::hypot(dx, dz)}, {"rim_px", rim}});
                check(mPinned && drawn.Pin && !drawn.PinInGlass, "far_pin_not_on_the_rim");
                check(std::abs(drawn.PinX) <= 1.5f && about(drawn.PinY, -rim * AscentMap::RadarOnRim, 1.5f), "far_pin_not_at_the_rims_top");
                picture(L"radar_7_pin_far");
            }
            if (t >= 1.7f) go(AtFly);
            break;
        }
        case AtFly:     // on her wings the radar shows twice as far
            if (once) { session.FreeFlightEnd = false; session.FreeFlightLandSpeed = 0; session.FreeFlightTakeoff = true; mRadarOnce = 1; break; }
            if (mRadarOnce == 1 && p.TraversalMode == DoorwaysPlayerTraversalMode::Flight && !p.IsGrounded) { mRadarOnce = 2; mRadarClock = 0; break; }
            if (mRadarOnce == 1 && t >= 6.f) { fault("did_not_take_off"); go(AtLanded); break; }
            if (mRadarOnce == 2 && t >= 3.f)
            {
                row("flying", {{"reach", mRadarReach}, {"px_a_metre", drawn.Scale}, {"on_foot_px_a_metre", mRadarScale}, {"y", p.Position.y}});
                check(about(mRadarReach, RadarReachFast, 3.f), "reach_on_her_wings");
                check(about(drawn.Scale, mRadarScale * RadarReachOnFoot / RadarReachFast, .02f), "radar_scale_on_her_wings");
                picture(L"radar_8_on_her_wings");
                mRadarOnce = 3;
            }
            if (mRadarOnce == 3 && t >= 3.4f) { Put(host, mRadarHome, mRadarYaw); go(AtLanded); }   // (Put ends her flight)
            break;
        case AtLanded:  // on her feet again: 100 m; her pin 40 m up the way, still hers at 40 m
            if (once) { const XMFLOAT3 near40 = trailAt(Along + 40.f); PutPin(near40.x, near40.z, false); mRadarOnce = 1; break; }
            cam.Yaw = mRadarYaw;
            if (t >= 3.f && mRadarOnce == 1)
            {
                mRadarOnce = 2;
                row("landed", {{"reach", mRadarReach}, {"pinned", yes(mPinned)}, {"from_her", std::hypot(mPin.x - p.Position.x, mPin.z - p.Position.z)}});
                check(about(mRadarReach, RadarReachOnFoot, 3.f), "reach_back_on_her_feet");
                check(mPinned, "pin_lost_40_m_from_her");
                XMFLOAT3 there = mPin;
                if (float ground = there.y; Standable(*world.RuntimeScene, there, ground)) there.y = ground;
                Put(host, there, mRadarYaw);   // (she comes to it)
                go(AtReached);
            }
            break;
        case AtReached: // at her pin: it is taken off, and the HUD says so
            if (t >= .6f && once)
            {
                mRadarOnce = 1;
                row("reached", {{"pinned", yes(mPinned)}, {"said_for", mPinReached}, {"from_it", std::hypot(mPin.x - p.Position.x, mPin.z - p.Position.z)}, {"under_it", mPin.y - p.Position.y}});
                check(!mPinned && mPinReached > 0, "her_pin_not_taken_off_at_it");
                picture(L"radar_9_at_her_pin");
            }
            if (t >= 1.f)
            {
                if (mMap.Nests.empty()) { finish(); return; }
                mMap.Visit(host, mMap.Nests.front().Station);
                go(AtNest);
            }
            break;
        case AtNest:    // in the first Eagle Nest: its sign in the glass; the next one's on the rim
            if (t >= 1.5f && once)
            {
                mRadarOnce = 1;
                row("nest", {{"signs", static_cast<float>(drawn.Signs)}, {"lines", static_cast<float>(drawn.Lines)}, {"next_nest", yes(drawn.Nest)}, {"next_in_glass", yes(drawn.NestInGlass)}});
                check(drawn.Signs >= 1, "no_sign_in_the_radar_at_a_nest");
                picture(L"radar_10_in_a_nest");
            }
            if (t >= 2.f) { finish(); return; }
            break;
        default: finish(); return;
        }
    }

    void EaglesAscentGame::MapTest(DoorwaysGameHost& host, float realDt)
    {
        auto& world = host.World; auto& session = GameSession(); const auto& p = world.MainPlayer;
        const auto table = std::filesystem::path(mLog.empty() ? std::string("map-evidence.tsv") : mLog).parent_path() / "maptest.tsv";
        const auto row = [&](const std::string& line) { std::ofstream(table, std::ios::app) << line << '\n'; };
        const auto check = [&](bool ok, const std::string& what)
        {
            std::ostringstream l; l << std::fixed << std::setprecision(2) << mMapClock << '\t' << what << '\t' << mChart.CentreX() << '\t' << mChart.CentreZ() << '\t'
                                    << mChart.Scale() << '\t' << (ok ? "ok" : "FAIL");
            row(l.str()); if (!ok) ++mMapBad;
        };
        mPtWheel = 0;
        if (mMapStep < 0)
        {
            if (mClock < 6 || !world.RuntimeScene || !world.RuntimeScene->Loaded || mHudW <= 0)
            {   // (what it waits for, every 5 s: in waiting.tsv beside its table)
                if (std::fmod(mClock, 5.f) < realDt)
                    std::ofstream(table.parent_path() / "waiting.tsv", std::ios::app) << mClock << "\tscene " << (world.RuntimeScene ? 1 : 0) << "\tloaded "
                        << (world.RuntimeScene && world.RuntimeScene->Loaded ? 1 : 0) << "\thud_w " << mHudW << "\tpaused " << mPaused << '\n';
                return;
            }
            std::ofstream(table) << "seconds\tstep\tcentre_x\tcentre_z\tpx_a_metre\tresult\n";
            if (!mMap.Nests.empty()) mMap.Visit(host, mMap.Nests[std::min<size_t>(1, mMap.Nests.size() - 1)].Station);   // (her, a little up the way)
            mMapStep = 0; mMapClock = 0; mPtX = mHudW * .4f; mPtY = mHudH * .5f; mPtDown = false;
            return;
        }
        mMapClock += realDt;
        constexpr float Each = 2.5f;
        const int at = static_cast<int>(mMapClock / Each);
        const float in = std::fmod(mMapClock, Each);
        const bool first = at != mMapStep;
        mMapStep = at;
        const float cx = mHudW * .4f, cy = mHudH * .5f;
        const auto when = [&](float s) { return in > s && in - realDt <= s; };
        const auto flat = [&](const DirectX::XMFLOAT3& q) { return std::hypot(mView.Focus.x - q.x, mView.Focus.z - q.z); };
        // M: the mountain in 3D, gone over with the pointer (MountainView::Explore); then Tab: the detailed map
        switch (at)
        {
        case 0:
            if (first) { mPtX = cx; mPtY = cy; mPtDown = mPtRight = false; }
            if (when(.3f)) { mView.Toggle(session, world.MainCamera, mMap.Trail, mMap.Summit, mMap.Reach()); mView.Explored = true; }   // (as M does)
            if (when(2.f))
            {
                check(mView.Open && !mChart.Open, "m_opens_the_mountain_in_3d");
                check(session.FreeCursor, "pointer_free");
                check(mView.Eye.y > mMap.Summit * .5f, "camera_high_over_it_y_" + std::to_string(static_cast<int>(mView.Eye.y)));
            }
            break;
        case 1:
            if (first) { mMapWas[0] = mView.Focus.x; mMapWas[1] = mView.Focus.z; mMapWas[2] = mView.Dist; }
            if (in < .2f) mPtDown = true;
            else if (in < .9f) { mPtDown = true; mPtX = cx - 400.f * (in - .2f) / .7f; mPtY = cy + 150.f * (in - .2f) / .7f; }
            else mPtDown = false;
            if (when(2.f)) check(std::hypot(mView.Focus.x - mMapWas[0], mView.Focus.z - mMapWas[1]) > mMapWas[2] * .2f, "drag_goes_over_the_mountain");
            break;
        case 2:
            if (first) { mPtX = cx; mPtY = cy; mMapWas[0] = mView.Yaw; mMapWas[1] = mView.Pitch; }
            if (in < .2f) mPtRight = true;
            else if (in < .9f) { mPtRight = true; mPtX = cx + 300.f * (in - .2f) / .7f; mPtY = cy - 120.f * (in - .2f) / .7f; }
            else mPtRight = false;
            if (when(2.f)) check(std::abs(mView.Yaw - mMapWas[0]) > .3f && mView.Pitch != mMapWas[1], "right_drag_turns_and_tilts");
            break;
        case 3:
            if (first) { mPtX = cx; mPtY = cy; mMapWas[2] = mView.Dist; }
            if (in < .6f) mPtWheel = 1;
            if (when(2.f)) check(mView.Dist < mMapWas[2] * .25f && mView.Eye.y > mMap.Land(mView.Eye.x, mView.Eye.z) + 3, "wheel_in_close_never_in_the_rock");
            break;
        case 4:
            if (when(.2f)) mViewHome = true;   // (Space)
            if (when(2.f)) check(flat(p.Position) < 5 && mView.Dist <= 260.f, "space_to_her");
            break;
        case 5:
            if (when(.2f)) { mView.Hide(session, world.MainCamera); mChart.Show(p.Position); }   // (Tab)
            if (when(2.f)) check(mChart.Open && !mView.Open && session.FreeCursor && std::hypot(mChart.CentreX() - p.Position.x, mChart.CentreZ() - p.Position.z) < 5, "tab_the_detailed_map_at_her");
            break;
        case 6:
            if (first) { mPtX = cx; mPtY = cy; mPtDown = false; mMapWas[0] = mChart.CentreX(); mMapWas[1] = mChart.CentreZ(); mMapWas[2] = mChart.Scale(); }
            else if (in < .2f) mPtDown = true;
            else if (in < .9f) { mPtDown = true; mPtX = cx - 400.f * (in - .2f) / .7f; mPtY = cy + 150.f * (in - .2f) / .7f; }
            else mPtDown = false;
            if (when(2.f)) check(mChart.CentreX() > mMapWas[0] + 250.f / mMapWas[2] && mChart.CentreZ() > mMapWas[1] + 80.f / mMapWas[2], "map_drag_moves_it");
            break;
        case 7:
            if (first) mMapWas[2] = mChart.Scale();
            if (in < .6f) mPtWheel = -2;
            if (when(2.f)) check(mChart.Scale() < mMapWas[2] * .5f, "map_wheel_out_to_the_whole");
            break;
        case 8:
            if (when(.2f)) { mChart.Hide(); mView.Toggle(session, world.MainCamera, mMap.Trail, mMap.Summit, mMap.Reach()); mView.Explored = true; }   // (Tab again)
            if (when(1.5f)) check(mView.Open && !mChart.Open && session.FreeCursor, "tab_back_to_3d");
            break;
        case 9:
            if (when(.2f)) session.EscapePressed = true;
            if (when(1.f)) check(!mView.Open && !mChart.Open && !session.FreeCursor, "esc_closes_pointer_caught");
            break;
        default:
            row(mMapBad == 0 ? "MAP_PASS" : "MAP_FAIL");
            mMapTest = false; PostQuitMessage(mMapBad == 0 ? 0 : 2);
            break;
        }
    }

    void EaglesAscentGame::ShowTest(DoorwaysGameHost& host, float realDt)
    {
        auto& world = host.World; auto& camera = world.MainCamera; const auto& p = world.MainPlayer;
        const auto table = std::filesystem::path(mLog.empty() ? std::string("showcase-evidence.tsv") : mLog).parent_path() / "showcase.tsv";
        const auto row = [&](const std::string& line) { std::ofstream(table, std::ios::app) << line << '\n'; };
        mShowClock += realDt;
        if (mShowStep < 0)
        {   // the map's ground up, then into the first nest, her window opened
            if (mClock < 6 || mMap.Nests.empty() || !world.RuntimeScene || !world.RuntimeScene->Loaded) return;
            std::ofstream(table) << "seconds\tview\tturn\ttilt\tdist\tcam_x\tcam_y\tcam_z\ther_x\ther_y\ther_z\tresult\n";
            mMap.Visit(host, mMap.Nests[0].Station);
            mGrowth.Gear = 0; mFormShown = 0;   // (no burst of her becoming: it would hang in the still air of the window)
            mShowStep = 0; mShowClock = 0;
            return;
        }
        struct View { const char* Name; float Turn, Tilt, Dist; int Gear; };
        static const View views[] = {
            {"front", 0.f, -.08f, 3.9f, 0}, {"front_highlands", 0.f, -.08f, 3.9f, 1}, {"left", 1.57f, -.08f, 3.9f, 1},
            {"back", 3.14f, -.08f, 3.9f, 1}, {"right", 4.71f, -.08f, 3.9f, 1}, {"moonlit_close", .2f, -.05f, 1.7f, 3},
            {"fire_far", .6f, -.45f, 6.f, 2}, {"from_below", .35f, .25f, 2.6f, 3}};
        constexpr float Each = 3.f;
        const int at = static_cast<int>(mShowClock / Each);
        if (at == 0 && !mGrowthOpen && mShowClock > .5f) mGrowthOpen = true;
        if (at >= static_cast<int>(std::size(views)))
        {   // closed: she is back where she stood, in the nest, on the ground
            if (!mShowClosed) { mShowWas = mStudioFrom.Position; mShowClosed = true; mGrowthOpen = false; return; }
            if (mStudio) return;   // (put back as the window closes, after this)
            const bool back = !mStudio && std::hypot(p.Position.x - mShowWas.x, p.Position.y - mShowWas.y, p.Position.z - mShowWas.z) < .01f && NestAt(p.Position) > 0 && p.Position.y < StudioHeight - 100;
            if (!back) ++mShowBad;
            std::ostringstream line; line << std::fixed << std::setprecision(2) << mShowClock << "	closed_back_where_she_stood							" << p.Position.x << '	' << p.Position.y << '	' << p.Position.z << '	' << (back ? "ok" : "FAIL");
            row(line.str());
            row(mShowBad == 0 ? "SHOWCASE_PASS" : "SHOWCASE_FAIL");
            mShowTest = false; PostQuitMessage(mShowBad == 0 ? 0 : 2);
            return;
        }
        const View& v = views[at];
        if (at != mShowStep || mShowClock < .6f)
        {
            mShow.Turn = v.Turn; mShow.Tilt = v.Tilt; mShow.Dist = v.Dist;
            mGrowth.Gear = v.Gear; mFormShown = v.Gear;
        }
        if (at != mShowStep) { mShowStep = at; }
        if (std::fmod(mShowClock, Each) > 2.2f && std::fmod(mShowClock - realDt, Each) <= 2.2f)
        {   // the view settled: the camera before her at its distance, over the ground, looking at her
            const float dx = camera.Position.x - p.Position.x, dz = camera.Position.z - p.Position.z, dist = std::hypot(dx, camera.Position.y - p.Position.y - 1.2f, dz);
            const float facing = std::atan2(camera.Position.x - p.Position.x, camera.Position.z - p.Position.z);   // where the camera stands from her
            const float off = std::remainder(facing - p.Yaw - v.Turn, XM_2PI);
            const bool ok = mGrowthOpen && mShow.On && GameSession().FreeCursor && dist > .35f && dist < v.Dist * 1.5f && std::abs(off) < .25f &&
                            camera.Position.y > mMap.Land(camera.Position.x, camera.Position.z);
            if (!ok) ++mShowBad;
            if (!mTourShots.empty()) { std::string n = v.Name; mTourShot = std::wstring(n.begin(), n.end()); }   // (its picture)
            std::ostringstream line; line << std::fixed << std::setprecision(2) << mShowClock << '\t' << v.Name << '\t' << v.Turn << '\t' << v.Tilt << '\t' << v.Dist << '\t'
                << camera.Position.x << '\t' << camera.Position.y << '\t' << camera.Position.z << '\t' << p.Position.x << '\t' << p.Position.y << '\t' << p.Position.z << '\t' << (ok ? "ok" : "FAIL");
            row(line.str());
        }
    }

    // The pointer test (CAUCASIAN_EAGLE_DEMO=7, 2026-11-21; 0.5.3: her window shows her gear, nothing in it to buy): her
    // window (I) and her menu (Esc) worked by a pointer this test moves and presses in the desktop's place (ReadMouse).
    // Each step waits a few frames, so that the windows are drawn and their keys and rows are where the pointer looks.
    void EaglesAscentGame::PointerTest(DoorwaysGameHost& host, float dt)
    {
        auto& session = GameSession(); auto& world = host.World;
        if (mClock < 4 || !world.RuntimeScene || !world.RuntimeScene->Loaded || mHudW <= 0) return;
        if (mPtHold > 0) { mPtHold -= dt; return; }
        if (mPtWait > 0) { --mPtWait; return; }
        const auto table = std::filesystem::path(mLog).parent_path() / "pointer.tsv";
        const auto row = [&](const std::string& line) { std::ofstream(table, std::ios::app) << line << '\n'; };
        const auto check = [&](bool ok, const std::string& what) { row(what + (ok ? "\tok" : "\tFAIL")); if (!ok) ++mPtBad; };
        const auto point = [&](int group, int index, const std::string& what) { check(Pointer::Centre(group, index, mPtX, mPtY), what + "_found"); };
        constexpr int Frames = 4;
        const int step = mPtStep++;
        mPtWait = Frames;
        switch (step)
        {
        case 0:   // her window, open on the shore
            std::ofstream(table) << "step\tresult\n";
            mGrowthOpen = true; Sound::PlayUi("ui/open", .6f);
            mPtWait = 30;
            break;
        case 1:   // where there is nothing of the window's (over her, between the panels): a click turns her, nothing more
            check(session.FreeCursor, "pointer_free_while_open");
            mPtX = mHudW * .5f; mPtY = mHudH * .5f; mPtDown = false; mPtSouls = mGrowth.Souls * 100 + mGrowth.Gear * 10 + mGrowth.Potions; break;
        case 2: mPtDown = true; break;
        case 3: check(mGrowthOpen && mGrowth.Souls * 100 + mGrowth.Gear * 10 + mGrowth.Potions == mPtSouls, "click_on_nothing_does_nothing"); mPtDown = false; break;
        case 4: row("picture"); mPtHold = 3; break;
        case 5: point(Pointer::CloseKey, 0, "close_key"); break;
        case 6: mPtDown = true; break;   // CLOSE clicked, the button held
        case 7: check(!mGrowthOpen && !session.FreeCursor && mHoldBlade, "close_clicked_window_closed_pointer_caught_swords_wait"); break;
        case 8: mPtDown = false; break;
        case 9: check(!mHoldBlade, "swords_free_once_let_go"); session.EscapePressed = true; break;   // her menu
        case 10: check(mPaused && session.FreeCursor, "menu_open_pointer_free"); point(Pointer::PauseRow, 3, "menu_row_3"); break;
        case 11: check(mMenuRow == 3, "menu_row_3_chosen"); point(Pointer::PauseRow, 0, "menu_row_0"); break;
        case 12: check(mMenuRow == 0, "menu_row_0_chosen"); mPtDown = true; break;   // Continue the climb, clicked
        case 13: check(!mPaused && !session.FreeCursor && mHoldBlade, "continue_clicked_menu_closed_swords_wait"); mPtDown = false; break;
        case 14: check(!mHoldBlade, "swords_free_once_let_go_2"); session.EscapePressed = true; break;
        case 15: point(Pointer::PauseRow, 1, "menu_row_1"); break;
        case 16: check(mMenuRow == 1, "menu_row_1_chosen"); mPtSouls = mGrowth.Souls * 100 + mGrowth.Gear * 10 + mGrowth.Potions; mPtDown = true; break;   // Nyxara, clicked
        case 17: check(mGrowthOpen && !mPaused && session.FreeCursor && mGrowth.Souls * 100 + mGrowth.Gear * 10 + mGrowth.Potions == mPtSouls, "nyxara_taken_window_open_pointer_free"); mPtDown = false; break;
        case 18: session.EscapePressed = true; break;   // Esc closes it
        case 19:
            check(!mGrowthOpen && !session.FreeCursor, "esc_closed_window_pointer_caught");
            row(mPtBad == 0 ? "POINTER_PASS" : "POINTER_FAIL\tbad=" + std::to_string(mPtBad));
            Evidence(world, mPtBad == 0 ? "POINTER_PASS" : "POINTER_FAIL");
            mPointerTest = false; PostQuitMessage(mPtBad == 0 ? 0 : 2);
            break;
        default: break;
        }
    }

    // The souls' test (CAUCASIAN_EAGLE_DEMO=11, 2026-11-29): see EaglesAscentGame.h.
    void EaglesAscentGame::GatherTest(DoorwaysGameHost& host, float dt)
    {
        auto& world = host.World; auto& session = GameSession(); auto& p = world.MainPlayer;
        session.ScriptedMove = 0; session.ScriptedFast = false; session.ScriptedAlongFacing = true; session.ScriptedSteer = 0;
        mGatherKeys = {};
        if (mClock < 3 || !mStanding.Laid() || !mWayside.Laid() || !world.RuntimeScene || !world.RuntimeScene->Loaded) return;
        host.Combat.RestorePlayerHealth(world, 10000);
        mGatherClock += dt;
        const auto table = std::filesystem::path(mLog).parent_path() / "gather.tsv";
        const auto row = [&](const std::string& line) { std::ofstream(table, std::ios::app) << line << '\n'; };
        const auto fail = [&](const std::string& why) { row("FAIL\t" + why); ++mGatherBad; };
        const auto num = [](float v) { char b[32]; std::snprintf(b, sizeof b, "%.2f", v); return std::string(b); };
        const auto& places = mStanding.Places();
        const auto& jars = mWayside.Jars();
        const auto takenCount = [&]() { return static_cast<int>(places.size()) - mStanding.Left(); };
        const auto gathered = [&]() { return mGrowth.Souls + SoulsPerElement * mGrowth.Gear; };   // (all she has gathered: her bar's and her gears')
        const auto wholeSouls = [&]() { int n = 0; for (const auto& j : jars) if (!j.Broken) n += j.Souls; return n; };
        const auto next = [&](int step) { mGatherStep = step; mGatherPick = 0; mGatherClock = 0; mGatherAt = -1; };
        const auto first = [&](int where, int of)
        {   // the first soul of that tower, ring or city not taken (of < 0: of any)
            for (size_t i = 0; i < places.size(); ++i)
                if (places[i].Where == where && (of < 0 || places[i].Of == of) && !places[i].Taken) return static_cast<int>(i);
            return -1;
        };
        // she is put 3.5 m from a soul (or nearer, where the ground is small: still out of her reach of it, SoulTakeReach;
        // on a tower's top too small for that, a fire tower's, under 3 m across, as far from it as its floor lets her: then
        // within its reach, and it must be hers at once, without a step: within_its_reach)
        // where she can walk to it: ground all the way, no step up or down of more than .25 m, nothing she would walk into
        // (over her last step's ground and a step); facing it; a picture of it standing before her, with the HUD; she
        // walks toward it: taken as she comes near (how near is written: taken_from_m), it reaches her, her bar fills by
        // it. If it is not taken in 4 s, from the next such place (up to four). True once done with it, well or not.
        const auto walkInto = [&](int index, const std::string& what) -> bool
        {
            const auto& pl = places[static_cast<size_t>(index)];
            if (mGatherAt < 0)
            {
                if (mGatherTry == 0)
                {
                    mGatherStarts.clear();
                    const float footY = pl.P.y - AscentSouls::Hover;
                    mGatherWithin = false;
                    for (const float away : {SoulTakeReach + 1.5f, SoulTakeReach + 1.f, SoulTakeReach + .5f, SoulTakeReach - .1f, SoulTakeReach - .5f, 1.f})
                    {
                        if (away < SoulTakeReach && pl.Where != 0) break;   // (within its reach only on a tower's top)
                        const int steps = static_cast<int>(away / .25f + .5f);
                        for (int k = 0; k < 16 && mGatherStarts.size() < 4; ++k)
                        {
                            const float a = XM_2PI * static_cast<float>(k) / 16.f, ax = std::sin(a), az = std::cos(a);
                            float lastY = footY; bool ok = true; XMFLOAT3 start{};
                            for (int step = 1; step <= steps && ok; ++step)
                            {
                                const float d = .25f * static_cast<float>(step), x = pl.P.x + ax * d, z = pl.P.z + az * d;
                                const auto hit = QueryDoorwaysRuntimeSceneWalkableGroundInHeightRange(*world.RuntimeScene, x, z, lastY - .25f, lastY + .25f);
                                if (!hit.Hit || IsDoorwaysRuntimeSceneBlockedForPlayer(*world.RuntimeScene, {x, (std::max)(hit.GroundY, lastY) + .3f, z}, .3f, 1.3f)) ok = false;
                                else { lastY = hit.GroundY; start = {x, hit.GroundY, z}; }
                            }
                            if (ok) mGatherStarts.push_back(start);
                        }
                        if (!mGatherStarts.empty()) { mGatherWithin = away < SoulTakeReach; break; }
                    }
                    if (mGatherStarts.empty()) { fail(what + "_nowhere_to_walk_to_it_from\t" + pl.Id); return true; }
                    mGatherHad = gathered(); mGatherTaken = takenCount();
                }
                const XMFLOAT3 start = mGatherStarts[static_cast<size_t>(mGatherTry)];
                Put(host, start, std::atan2(pl.P.x - start.x, pl.P.z - start.z));
                mGatherAt = 0; mGatherFrom = 0; mGatherNear = std::hypot(pl.P.x - start.x, pl.P.z - start.z);
                mGatherWhat = what + "\t" + pl.Id + "\tfrom_" + num(mGatherNear) + "m" + (mGatherWithin ? "_within_its_reach_its_top_too_small" : "") +
                              (mGatherTry > 0 ? "_try_" + std::to_string(mGatherTry + 1) : "");
                return false;
            }
            mGatherAt += dt;
            if (mGatherTry == 0 && mGatherAt > .9f && mGatherAt - dt <= .9f) row("picture\tgather_" + what + "_" + pl.Id);   // (it stands before her)
            if (!pl.Taken)
            {
                if (mGatherWithin && mGatherAt > .5f)
                {   // (put within its reach: it should have been hers at once)
                    fail(what + "_within_its_reach_not_taken\t" + pl.Id + "\t" + num(std::hypot(pl.P.x - p.Position.x, pl.P.z - p.Position.z)) + " m from it");
                    mGatherTry = 0;
                    return true;
                }
                if (mGatherAt < 3.f) return false;
                if (mGatherAt > 7.f)
                {
                    if (mGatherTry + 1 < static_cast<int>(mGatherStarts.size())) { ++mGatherTry; mGatherAt = -1; return false; }   // (from another side)
                    fail(what + "_not_touched\t" + pl.Id + "\t" + num(std::hypot(pl.P.x - p.Position.x, pl.P.z - p.Position.z)) + " m from it\tits_foot_over_hers_m\t" + num(pl.P.y - AscentSouls::Hover - p.Position.y));
                    mGatherTry = 0;
                    return true;
                }
                p.Yaw = std::atan2(pl.P.x - p.Position.x, pl.P.z - p.Position.z); world.MainCamera.Yaw = p.Yaw;
                session.ScriptedMove = 'W';
                mGatherFrom = mGatherAt;
                mGatherNear = std::hypot(pl.P.x - p.Position.x, pl.P.z - p.Position.z);   // (how near she was the frame before it was hers)
                return false;
            }
            if (mSoulsOnWay > 0 && mGatherAt < mGatherFrom + 5.f) return false;   // (on its way into her)
            const int got = gathered() - mGatherHad, took = takenCount() - mGatherTaken;
            row("touch\t" + mGatherWhat + (mGatherWithin ? std::string("\ttaken_at_once") : "\ttaken_walking_s=" + num(mGatherFrom - 3.f)) + "\ttaken_from_m=" + num(mGatherNear) + "\treached_her_s=" + num(mGatherAt - mGatherFrom) + "\tsouls=" +
                std::to_string(mGatherHad) + "->" + std::to_string(gathered()) + "\ttaken_here=" + std::to_string(took) + "\tfill=" + num(NyxaraHud().SoulFill));
            if (mSoulsOnWay > 0) fail(what + "_never_reached_her\t" + pl.Id);
            if (took < 1 || got != took) fail(what + "_counted_" + std::to_string(got) + "_of_" + std::to_string(took) + "\t" + pl.Id);
            mGatherTry = 0;
            return true;
        };
        switch (mGatherStep)
        {
        case 0:
        {   // what is laid: the souls standing about, where; those in the jars; the jars' groups and their potions
            std::ofstream(table, std::ios::trunc) << "what\tvalues\n";
            int where[3] = {}, inJars = 0, potions = 0, groups = 0;
            for (const auto& pl : places) ++where[std::clamp(pl.Where, 0, 2)];
            for (size_t i = 0; i < jars.size(); ++i)
            {
                inJars += jars[i].Souls; potions += jars[i].Potion ? 1 : 0;
                if (i == 0 || jars[i].Id.substr(0, jars[i].Id.rfind('.')) != jars[i - 1].Id.substr(0, jars[i - 1].Id.rfind('.'))) ++groups;
            }
            row("laid\ttowers=" + std::to_string(where[0]) + "\trings=" + std::to_string(where[1]) + "\tcities=" + std::to_string(where[2]) + "\tasked=" +
                std::to_string(mStanding.Asked) + "\tin_jars=" + std::to_string(inJars) + "\tjar_groups=" + std::to_string(groups) + "\tpotions=" + std::to_string(potions));
            if (static_cast<int>(places.size()) != mStanding.Asked) fail("souls_standing_" + std::to_string(places.size()) + "_of_" + std::to_string(mStanding.Asked));
            if (static_cast<int>(places.size()) + inJars != SoulsInAll) fail("souls_in_all_" + std::to_string(static_cast<int>(places.size()) + inJars));
            if (groups != JarGroups || inJars != JarSouls || potions != JarPotions) fail("jars_not_as_asked");
            if (gathered() != 0) fail("not_a_new_climb");
            // three towers' (the first, one halfway, the last), each ring's and each city's
            mGatherPicks.clear();
            const int towers = static_cast<int>(mMap.TowerStairs.size());
            for (const int t : {0, towers / 2, towers - 1}) mGatherPicks.push_back(first(AscentSouls::Tower, t));
            for (int r = 0; r < 3; ++r) mGatherPicks.push_back(first(AscentSouls::Ring, r));
            for (int c = 0; c < static_cast<int>(mMap.CliffCities.size()); ++c) mGatherPicks.push_back(first(AscentSouls::City, c));
            if (std::count(mGatherPicks.begin(), mGatherPicks.end(), -1) > 0) fail("a_soul_to_walk_into_missing");
            mGatherPicks.erase(std::remove(mGatherPicks.begin(), mGatherPicks.end(), -1), mGatherPicks.end());
            next(1);
            return;
        }
        case 1:
        {   // she walks into each
            if (mGatherPick >= static_cast<int>(mGatherPicks.size())) { next(2); return; }
            static const char* const kinds[3] = {"tower", "ring", "city"};
            const int index = mGatherPicks[static_cast<size_t>(mGatherPick)];
            if (walkInto(index, kinds[std::clamp(places[static_cast<size_t>(index)].Where, 0, 2)])) { ++mGatherPick; mGatherAt = -1; }
            return;
        }
        case 2:
        {   // a jar with souls beside the way: she stands 1.5 m from it on the way's side, facing it, and cuts three times;
            // its souls fly into her
            if (mGatherAt < 0)
            {
                mGatherJar = -1;
                for (size_t i = 0; i < jars.size() && mGatherJar < 0; ++i)
                    if (!jars[i].Broken && jars[i].Souls > 0 && jars[i].Id[0] == 't') mGatherJar = static_cast<int>(i);
                if (mGatherJar < 0) { fail("no_jar_with_souls_beside_the_way"); next(3); return; }
                const auto& jar = jars[static_cast<size_t>(mGatherJar)];
                XMFLOAT3 road = jar.P; float best = 1e30f;
                for (const auto& q : mMap.Trail)
                {
                    const float d = (q.x - jar.P.x) * (q.x - jar.P.x) + (q.z - jar.P.z) * (q.z - jar.P.z);
                    if (d < best && std::abs(q.y - jar.P.y) < 4) { best = d; road = q; }
                }
                float ax = road.x - jar.P.x, az = road.z - jar.P.z; const float l = (std::max)(.01f, std::sqrt(ax * ax + az * az)); ax /= l; az /= l;
                Put(host, {jar.P.x + ax * 1.5f, jar.P.y, jar.P.z + az * 1.5f}, std::atan2(-ax, -az));
                mGatherAt = 0; mGatherHad = gathered(); mGatherWhole = wholeSouls(); mGatherTaken = takenCount();
                mGatherWhat = "jar\t" + jar.Id + "\tsouls_in_it=" + std::to_string(jar.Souls);
                return;
            }
            mGatherAt += dt;
            for (const float at : {1.6f, 2.3f, 3.0f}) if (mGatherAt > at && mGatherAt < at + .1f) mGatherKeys.Lmb = true;
            if (mGatherAt > 2.f && mGatherAt - dt <= 2.f) row("picture\tgather_jar_souls");   // (its souls on their way into her)
            if (mGatherAt < 4.4f || (mSoulsOnWay > 0 && mGatherAt < 9.f)) return;
            const auto& jar = jars[static_cast<size_t>(mGatherJar)];
            const int out = mGatherWhole - wholeSouls(), got = gathered() - mGatherHad, touched = takenCount() - mGatherTaken;
            row(mGatherWhat + "\tbroken=" + std::to_string(jar.Broken ? 1 : 0) + "\tsouls_out_of_jars=" + std::to_string(out) + "\tsouls=" + std::to_string(mGatherHad) +
                "->" + std::to_string(gathered()) + "\ttouched_meanwhile=" + std::to_string(touched) + "\tfill=" + num(NyxaraHud().SoulFill));
            if (!jar.Broken) fail("jar_not_broken");
            if (out < jar.Souls || got != out + touched) fail("jar_souls_counted_" + std::to_string(got) + "_of_" + std::to_string(out + touched));
            if (mSoulsOnWay > 0) fail("jar_souls_never_reached_her");
            next(3);
            return;
        }
        case 3:
        {   // one soul short of her bar full: the next she touches fills it; a moment full, she becomes THE HIGHLANDS, saved
            if (mGatherPick == 0)
            {
                mGrowth.Souls = SoulsPerElement - 1 + mSoulsOnWay;
                mGatherPicks.assign(1, first(AscentSouls::Tower, 1));
                if (mGatherPicks[0] < 0) { fail("no_soul_to_fill_her_bar"); next(4); return; }
                mGatherPick = 1; mGatherAt = -1;
                return;
            }
            if (mGatherPick == 1) { if (walkInto(mGatherPicks[0], "fills_her_bar")) { mGatherPick = 2; mGatherClock = 0; } return; }
            if (mGatherPick == 2)
            {
                if (mGrowth.Gear == 0 && mGatherClock < 3.f) return;   // (full a moment: SoulsBecomeAfter)
                row("picture\tgather_she_becomes");   // (the HUD: SHE BECOMES THE HIGHLANDS)
                mGatherPick = 3; mGatherClock = 0;
                return;
            }
            if (mGatherClock < 2.5f) return;
            const int gear = mGrowth.Gear, souls = mGrowth.Souls, shown = mSoulsShown;
            const size_t taken = mStanding.TakenIds().size();
            LoadSave();   // (what it wrote, read back)
            const bool saved = mSavedGrowth.Gear == 1 && mSavedGrowth.Souls == souls && mSavedSouls.size() == taken;
            row("becomes\tgear=" + std::to_string(gear) + "\tsouls=" + std::to_string(souls) + "\tsouls_standing_shown_as=" + std::to_string(shown) + "\tsaved_gear=" +
                std::to_string(mSavedGrowth.Gear) + "\tsaved_souls=" + std::to_string(mSavedGrowth.Souls) + "\tsaved_taken=" + std::to_string(mSavedSouls.size()) + "_of_" +
                std::to_string(taken));
            if (gear != 1 || souls != 0) fail("not_the_highlands");
            if (shown != 1) fail("souls_standing_not_of_fire");
            if (!saved) fail("not_saved_as_she_became");
            mGatherSaved = static_cast<int>(taken);
            next(4);
            return;
        }
        case 4:
        {   // a soul taken after her save is given back when she falls (RollBack): it waits where it was, her bar as saved
            if (mGatherPick == 0)
            {
                mGatherPicks.assign(1, first(AscentSouls::City, -1));
                if (mGatherPicks[0] < 0) { fail("no_soul_for_her_fall"); next(5); return; }
                mGatherPick = 1; mGatherAt = -1;
                return;
            }
            if (mGatherPick == 1) { if (walkInto(mGatherPicks[0], "after_her_save")) mGatherPick = 2; return; }
            const auto& pl = places[static_cast<size_t>(mGatherPicks[0])];
            const int before = mGrowth.Souls;
            RollBack();
            row("fall\t" + pl.Id + "\tsouls=" + std::to_string(before) + "->" + std::to_string(mGrowth.Souls) + "\tgear=" + std::to_string(mGrowth.Gear) + "\tit_waits_again=" +
                std::to_string(pl.Taken ? 0 : 1) + "\ttaken=" + std::to_string(mStanding.TakenIds().size()) + "_saved_" + std::to_string(mGatherSaved));
            if (pl.Taken || mGrowth.Souls != mSavedGrowth.Souls || mGrowth.Gear != 1 || static_cast<int>(mStanding.TakenIds().size()) != mGatherSaved)
                fail("her_fall_not_as_saved");
            next(5);
            return;
        }
        case 5:
        {   // her window (I): her gears by her souls, and her souls' bars
            if (mGatherClock < dt * 1.5f) { mGrowthOpen = true; Sound::PlayUi("ui/open", .6f); }
            if (mGatherClock > 1.2f && mGatherClock - dt <= 1.2f) row("picture\tgather_her_window");
            if (mGatherClock < 3.5f) return;
            mGrowthOpen = false; session.FreeCursor = false;
            next(6);
            return;
        }
        default:
            row(mGatherBad == 0 ? "GATHER_PASS" : "GATHER_FAIL\tbad=" + std::to_string(mGatherBad));
            Evidence(world, mGatherBad == 0 ? "GATHER_PASS" : "GATHER_FAIL");
            session.ScriptedAlongFacing = false;
            mGather = false; PostQuitMessage(mGatherBad == 0 ? 0 : 2);
            return;
        }
    }

    // The souls' ledger (CAUCASIAN_EAGLE_DEMO=8): see EaglesAscentGame.h.
    void EaglesAscentGame::Ledger(DoorwaysGameHost& host)
    {
        auto& world = host.World;
        if (!mWayside.Laid() || !mStanding.Laid() || (mCreaturesOn && !mAroundPlaced) || !world.RuntimeScene) return;
        const auto table = std::filesystem::path(mLog).parent_path() / "ledger.tsv";
        std::ofstream out(table, std::ios::trunc);
        int bad = 0;
        const auto fail = [&](const std::string& why) { out << "FAIL\t" << why << '\n'; ++bad; };
        const int nests = static_cast<int>(mMap.Nests.size());
        if (nests < AscentNests) fail("nests_" + std::to_string(nests));
        if (mMap.Rings().size() < 3) fail("rings_" + std::to_string(mMap.Rings().size()));
        // the souls standing about: so many on every tower, ring and city, each where she can stand under it, a tower's on
        // its top; none nearer another than the towers' least
        const auto& places = mStanding.Places();
        std::vector<int> towers(mMap.TowerStairs.size(), 0), cities(mMap.CliffCities.size(), 0);
        int rings[3] = {}, floating = 0, cramped = 0, offTop = 0;
        float closest = 1e9f; std::string closestId;
        for (size_t i = 0; i < places.size(); ++i)
        {
            const auto& pl = places[i];
            const float foot = pl.P.y - AscentSouls::Hover;
            if (pl.Where == AscentSouls::Tower && pl.Of >= 0 && pl.Of < static_cast<int>(towers.size()))
            {
                ++towers[static_cast<size_t>(pl.Of)];
                if (std::abs(foot - mMap.TowerStairs[static_cast<size_t>(pl.Of)].TopAt.y) > .7f) { ++offTop; fail("off_its_towers_top_" + pl.Id); }
            }
            else if (pl.Where == AscentSouls::Ring && pl.Of >= 0 && pl.Of < 3) ++rings[pl.Of];
            else if (pl.Where == AscentSouls::City && pl.Of >= 0 && pl.Of < static_cast<int>(cities.size())) ++cities[static_cast<size_t>(pl.Of)];
            const auto hit = QueryDoorwaysRuntimeSceneWalkableGroundInHeightRange(*world.RuntimeScene, pl.P.x, pl.P.z, foot - .3f, foot + .3f);
            if (!hit.Hit || std::abs(hit.GroundY - foot) > .05f) { ++floating; fail("no_ground_under_" + pl.Id); }
            else if (IsDoorwaysRuntimeSceneBlockedForPlayer(*world.RuntimeScene, {pl.P.x, foot + .05f, pl.P.z}, .35f, 1.6f)) { ++cramped; fail("no_room_for_her_at_" + pl.Id); }
            for (size_t k = i + 1; k < places.size(); ++k)
            {
                const auto& q = places[k];
                const float d = std::sqrt((q.P.x - pl.P.x) * (q.P.x - pl.P.x) + (q.P.y - pl.P.y) * (q.P.y - pl.P.y) + (q.P.z - pl.P.z) * (q.P.z - pl.P.z));
                if (d < closest) { closest = d; closestId = pl.Id + "_" + q.Id; }
            }
        }
        out << "where\tof\tsouls\twanted\n";
        for (size_t k = 0; k < towers.size(); ++k)
        {
            out << "tower\t" << k << '\t' << towers[k] << '\t' << TowerSouls << '\n';
            if (towers[k] != TowerSouls) fail("tower_" + std::to_string(k) + "_has_" + std::to_string(towers[k]));
        }
        for (int r = 0; r < 3; ++r)
        {
            out << "ring\t" << r << '\t' << rings[r] << '\t' << RingSouls[r] << '\n';
            if (rings[r] != RingSouls[r]) fail("ring_" + std::to_string(r) + "_has_" + std::to_string(rings[r]));
        }
        for (size_t c = 0; c < cities.size(); ++c)
        {
            out << "city\t" << c << '\t' << cities[c] << '\t' << CitySouls << '\n';
            if (cities[c] != CitySouls) fail("city_" + std::to_string(c) + "_has_" + std::to_string(cities[c]));
        }
        for (const auto& line : mStanding.Report) out << "laid\t" << line << '\n';
        {
            char line[256];
            std::snprintf(line, sizeof line, "standing\tclosest_two_m\t%.2f\t%s\tno_ground\t%d\tno_room\t%d\toff_a_top\t%d", closest, closestId.c_str(), floating, cramped, offTop);
            out << line << '\n';
        }
        if (closest < .44f) fail("two_souls_" + std::to_string(closest) + "m_apart_" + closestId);   // (.9 m where a top is big enough; on the fire towers' small tops down to .45)
        // the jars: their groups, the souls in them (one jar of a group in every 5 to 7 groups, 1 to 3 in it), their potions
        int jarSouls = 0, potions = 0, groups = 0, soulGroups = 0, firstGroup = -1, lastGroup = -1, apartLeast = 1 << 20, apartMost = 0, most = 0, inGroup = 0;
        int byCount[4] = {};
        std::string group;
        const auto closeGroup = [&]()
        {
            if (inGroup <= 0) return;
            if (inGroup > 1) fail("souls_in_two_jars_of_group_" + group);
            const int g = groups - 1;
            if (firstGroup < 0) firstGroup = g;
            else { apartLeast = (std::min)(apartLeast, g - lastGroup); apartMost = (std::max)(apartMost, g - lastGroup); }
            lastGroup = g; ++soulGroups;
        };
        for (const auto& j : mWayside.Jars())
        {
            const std::string g = j.Id.substr(0, j.Id.rfind('.'));
            if (g != group) { closeGroup(); group = g; ++groups; inGroup = 0; }
            jarSouls += j.Souls; potions += j.Potion ? 1 : 0; most = (std::max)(most, j.Souls);
            if (j.Souls > 0) { ++inGroup; ++byCount[std::clamp(j.Souls, 0, 3)]; }
            if (j.Souls > 0 && j.Potion) fail("souls_and_a_potion_in_" + j.Id);
        }
        closeGroup();
        out << "jars\t" << mWayside.Jars().size() << "\tgroups\t" << groups << "\tof_laid\t" << mWayside.GroupsLaid << "\tgroups_with_souls\t" << soulGroups << "\tfirst\t"
            << firstGroup << "\tapart\t" << apartLeast << "-" << apartMost << "\tsouls\t" << jarSouls << "\tjars_of_1_2_3\t" << byCount[1] << "/" << byCount[2] << "/"
            << byCount[3] << "\tpotions\t" << potions << '\n';
        if (groups != JarGroups) fail("jar_groups_" + std::to_string(groups));
        if (jarSouls != JarSouls || mWayside.SoulsUnplaced != 0) fail("jar_souls_" + std::to_string(jarSouls));
        if (potions != JarPotions || mWayside.PotionsUnplaced != 0) fail("potions_" + std::to_string(potions));
        if (soulGroups == 0 || firstGroup > 5 || apartLeast < 5 || apartMost > 7) fail("groups_with_souls_not_every_5_to_7");
        if (most > 3) fail("a_jar_with_" + std::to_string(most) + "_souls");
        const int standing = static_cast<int>(places.size());
        out << "souls\tstanding\t" << standing << "\tasked\t" << mStanding.Asked << "\tin_jars\t" << jarSouls << "\tall\t" << standing + jarSouls << "\twanted\t" << SoulsInAll
            << "\tfor_her_three\t" << 3 * SoulsPerElement << '\n';
        if (standing != mStanding.Asked) fail("souls_not_placed_" + std::to_string(mStanding.Asked - standing));
        if (standing + jarSouls != SoulsInAll) fail("souls_in_all_" + std::to_string(standing + jarSouls));
        // the groups around the way (0.5.2): every one placed
        int placed = 0, aroundGroups = 0;
        for (const auto& pl : mMap.Placements)
            if (!pl.Boss && pl.Cave < 0 && pl.Around) { ++aroundGroups; if (!pl.Spur.empty()) ++placed; }
        out << "around_groups\t" << aroundGroups << "\tplaced\t" << placed << '\n';
        if (placed != aroundGroups) fail("around_not_placed_" + std::to_string(aroundGroups - placed));
        // and every group around the way: where it stands, how far off the way, how high over it; the gaps between them
        // (the owner: "every 150-400 meter"; never under 140 m, over 400 m only where there is no ground for one)
        for (const auto& line : mAroundReport) out << line << '\n';
        float last = -1; int longer = 0;
        for (const auto& pl : mMap.Placements)
        {
            if (!pl.Around || pl.Spur.empty()) continue;
            if (last >= 0)
            {
                const float gap = pl.At - last;
                if (gap < 140 - .5f) fail("around_gap_" + std::to_string(static_cast<int>(gap)) + "_before_" + pl.Id);
                if (gap > 400 + .5f) ++longer;
            }
            last = pl.At;
        }
        out << "around_gaps_over_400\t" << longer << '\n';
        // and each a fight of its own (EaglesAscent::PlaceAround; the creatures' tour of 2026-11-21 found two groups 14 m
        // apart one fight): no other group's place, nor the mouth of a cave with creatures in it, within 26 m of its place
        // across the ground, and from where its line leaves the way (Spur[0]) it the nearest group by 8 m and no group
        // further up the way, or in a cave, within 26 m across the ground
        const auto apart = [](const XMFLOAT3& u, const XMFLOAT3& v) { return std::sqrt((u.x - v.x) * (u.x - v.x) + (u.y - v.y) * (u.y - v.y) + (u.z - v.z) * (u.z - v.z)); };
        const auto flat = [](const XMFLOAT3& u, const XMFLOAT3& v) { return std::hypot(u.x - v.x, u.z - v.z); };
        float least = 1e9f, margin = 1e9f, start = 1e9f, room = 1e9f; std::string leastId, marginId, startId, roomId;
        for (const auto& pl : mMap.Placements)
        {
            if (!pl.Around || pl.Spur.empty()) continue;
            const float fromWay = apart(pl.Spur[0], pl.P);
            for (const auto& q : mMap.Placements)
            {
                if (q.Around) continue;
                if (const float d = flat(q.P, pl.P); d < least) { least = d; leastId = pl.Id; }
                if (const float m = apart(q.P, pl.Spur[0]) - fromWay; m < margin) { margin = m; marginId = pl.Id; }
                if (q.Cave >= 0 || q.At > pl.At)
                    if (const float s = flat(q.P, pl.Spur[0]); s < start) { start = s; startId = pl.Id; }
                // (and 100 m from a cave's group when the two are more than the three alive at once: else the one holds
                // the three places while she fights the other, and that one never wakes)
                if (q.Cave >= 0 && pl.Kinds.size() + q.Kinds.size() > 3)
                    if (const float r = apart(q.P, pl.P); r < room) { room = r; roomId = pl.Id + "_" + q.Id; }
                if (q.Cave < 0 || q.Cave >= static_cast<int>(mMap.Caves().size())) continue;
                const auto& cave = mMap.Caves()[static_cast<size_t>(q.Cave)];
                if (cave.Line.empty()) continue;
                for (int end = 0; end < 2; ++end)
                {
                    if (!cave.Open[end]) continue;
                    const auto& c = end == 0 ? cave.Line.front() : cave.Line.back();
                    if (const float d = flat({c.X, c.Y, c.Z}, pl.P); d < least) { least = d; leastId = pl.Id; }
                }
            }
        }
        out << "around_nearest_other_group\t" << static_cast<int>(least) << "\t" << leastId << '\n';
        out << "around_nearest_from_the_way_by\t" << static_cast<int>(margin) << "\t" << marginId << '\n';
        out << "around_group_further_up_from_its_line_start\t" << static_cast<int>(start) << "\t" << startId << '\n';
        out << "around_from_a_cave_group_too_many_with_it\t" << (room > 1e8f ? -1 : static_cast<int>(room)) << "\t" << roomId << '\n';
        if (room < 100.f - .5f) fail("around_" + roomId + "_" + std::to_string(static_cast<int>(room)) + "m_apart_more_than_three");
        if (least < 26.f - .5f) fail("around_" + leastId + "_" + std::to_string(static_cast<int>(least)) + "m_from_another_group");
        if (start < 26.f - .5f) fail("around_" + startId + "_" + std::to_string(static_cast<int>(start)) + "m_from_a_group_further_up_where_its_line_leaves_the_way");
        if (margin < 8.f - .5f) fail("around_" + marginId + "_not_the_nearest_from_the_way");
        // each cave's group in its own cave: the creatures file numbers the caves as the map's cave records come, and
        // 0.5.4's map had them in another order without the file written again (art/map/ascent_creatures.py): every
        // cave's group had another cave's line, and none woke as she came (the creatures' tour, 2026-11-29). Its place is
        // a point of its cave's line as written; tools/map-to-game.ps1 writes the file anew with each map since.
        int caveGroups = 0, offCaves = 0; float worstOff = 0; std::string worstId;
        for (const auto& pl : mMap.Placements)
        {
            if (pl.Cave < 0) continue;
            ++caveGroups;
            float fromLine = 1e30f;
            if (pl.Cave < static_cast<int>(mMap.Caves().size()))
                for (const auto& c : mMap.Caves()[static_cast<size_t>(pl.Cave)].Line) fromLine = (std::min)(fromLine, apart({c.X, c.Y, c.Z}, pl.P));
            if (fromLine > 3.f) { ++offCaves; fail("cave_group_" + pl.Id + "_" + std::to_string(static_cast<int>((std::min)(fromLine, 1e6f))) + "m_off_its_cave"); }
            if (fromLine > worstOff) { worstOff = fromLine; worstId = pl.Id; }
        }
        out << "cave_groups\t" << caveGroups << "\toff_their_caves\t" << offCaves << "\tfarthest_m\t" << static_cast<int>((std::min)(worstOff, 1e6f)) << '\t' << worstId << '\n';
        out << (bad == 0 ? "LEDGER_PASS" : "LEDGER_FAIL\tbad=" + std::to_string(bad)) << '\n';
        out.close();
        Evidence(world, bad == 0 ? "LEDGER_PASS" : "LEDGER_FAIL");
        mLedger = false; PostQuitMessage(bad == 0 ? 0 : 2);
    }

    void EaglesAscentGame::Ways(DoorwaysGameHost& host, float dt)
    {
        auto& world = host.World;
        mWaysKeys = {};
        if (mClock < 3 || !mWayside.Laid()) return;
        mWaysClock += dt;
        host.Combat.RestorePlayerHealth(world, 10000);
        const auto table = std::filesystem::path(mLog).parent_path() / "ways.tsv";
        const auto row = [&](const std::string& line) { std::ofstream(table, std::ios::app) << line << '\n'; };
        const auto& jars = mWayside.Jars();
        const auto group = [&](size_t j) { const std::string& id = jars[j].Id; return id.substr(0, id.rfind('.')); };
        const auto brokenIn = [&](size_t j)
        {
            int n = 0; const std::string g = group(j);
            for (size_t i = j; i < jars.size() && group(i) == g; ++i) n += jars[i].Broken ? 1 : 0;
            return n;
        };
        const auto whole = [&](bool souls) { int n = 0; for (const auto& jar : jars) if (!jar.Broken) n += souls ? jar.Souls : jar.Potion ? 1 : 0; return n; };
        if (mWaysPhase == 0)
        {
            int roads[3] = {}, potions = 0, souls = 0, groups = 0;
            for (size_t i = 0; i < jars.size(); ++i)
            {
                roads[jars[i].Id[0] == 't' ? 0 : jars[i].Id[0] == 'c' ? 1 : 2]++;
                potions += jars[i].Potion ? 1 : 0; souls += jars[i].Souls;
                if (i == 0 || group(i) != group(i - 1)) ++groups;
            }
            std::ofstream(table, std::ios::trunc) << "what\tvalues\n";
            row("laid\tjars=" + std::to_string(jars.size()) + "\tgroups=" + std::to_string(groups) + "\tof_laid=" + std::to_string(mWayside.GroupsLaid) + "\tway=" +
                std::to_string(roads[0]) + "\tcaves=" + std::to_string(roads[1]) + "\trings=" + std::to_string(roads[2]) + "\tsouls_in_them=" + std::to_string(souls) +
                "\tpotions_in_them=" + std::to_string(potions));
            if (jars.size() < 100) { ++mWaysBad; row("FEW_JARS"); }
            if (groups != JarGroups || souls != JarSouls || potions != JarPotions) { ++mWaysBad; row("JARS_NOT_AS_ASKED"); }
            // eight groups of the way, from the shore to the top, and two in caves
            std::vector<size_t> starts, caves;
            for (size_t i = 0; i < jars.size(); ++i)
                if (i == 0 || group(i) != group(i - 1)) (jars[i].Id[0] == 'c' ? caves : starts).push_back(i);
            for (int k = 0; k < 8 && !starts.empty(); ++k) mWaysPicks.push_back(starts[(starts.size() - 1) * static_cast<size_t>(k) / 7]);
            for (int k = 0; k < 2 && !caves.empty(); ++k) mWaysPicks.push_back(caves[(caves.size() - 1) * static_cast<size_t>(k)]);
            mWaysPhase = 1; mWaysPick = 0; mWaysClock = 0;
            return;
        }
        if (mWaysPhase == 1)
        {
            if (mWaysPick >= static_cast<int>(mWaysPicks.size())) { mWaysPhase = 2; mWaysClock = 0; return; }
            const size_t j = mWaysPicks[static_cast<size_t>(mWaysPick)];
            const XMFLOAT3 jar = jars[j].P;
            if (mWaysClock < dt * 1.5f)
            {   // she stands 1.5 m from the group's middle jar, on the road's side of it, facing it
                XMFLOAT3 road = jar; float best = 1e30f;
                const auto nearest = [&](const XMFLOAT3& q) { const float d = (q.x - jar.x) * (q.x - jar.x) + (q.z - jar.z) * (q.z - jar.z); if (d < best && std::abs(q.y - jar.y) < 4) { best = d; road = q; } };
                if (jars[j].Id[0] == 'c') { for (const auto& cave : mMap.Caves()) for (const auto& q : cave.Line) nearest({q.X, q.Y, q.Z}); }
                else for (const auto& q : mMap.Trail) nearest(q);
                float ax = road.x - jar.x, az = road.z - jar.z; const float l = std::max(.01f, std::sqrt(ax * ax + az * az)); ax /= l; az /= l;
                // (with her slide: on the way itself where it is nearest the jar, at the way's own height; a group of the
                // rings has no way within 6 m of it, and she stands by it as for her cuts)
                const XMFLOAT3 at = mWaysDash && best < 36.f ? road : XMFLOAT3{jar.x + ax * 1.5f, jar.y, jar.z + az * 1.5f};
                mWaysFrom = std::hypot(at.x - jar.x, at.z - jar.z);
                Put(host, at, std::atan2(-ax, -az));
                world.MainCamera.Yaw = std::atan2(-ax, -az);
                mWaysHad = mGrowth.Souls; mWaysPotions = mGrowth.Potions; mWaysLeft = static_cast<int>(mWayside.LeftIds().size());
                mWaysWhole[0] = whole(true); mWaysWhole[1] = whole(false); mWaysWhole[2] = mStanding.Laid() ? mStanding.Left() : 0;
            }
            if (mWaysClock > 1.4f && mWaysClock - dt <= 1.4f) mTourShot = L"jars_" + std::to_wstring(mWaysPick) + L"_whole";
            if (mWaysDash) mWaysKeys.K1 = mWaysClock > 1.6f && mWaysClock < 1.7f;   // (F once)
            else for (const float at : {1.6f, 2.3f, 3.0f}) if (mWaysClock > at && mWaysClock < at + .1f) mWaysKeys.Lmb = true;
            if (mWaysClock > 4.2f && mWaysClock - dt <= 4.2f) mTourShot = L"jars_" + std::to_wstring(mWaysPick) + L"_broken";
            if (mWaysClock > 4.4f)
            {
                const int broken = brokenIn(j);
                const auto& her = world.MainPlayer.Position;
                // what it gave: the souls of the jars she broke (and of any soul standing about she touched meanwhile), counted
                // as they set out to her; their potions as far as she has room for them (more stands where its jar stood)
                const int soulsOut = mWaysWhole[0] - whole(true), potionsOut = mWaysWhole[1] - whole(false);
                const int touched = mStanding.Laid() ? mWaysWhole[2] - mStanding.Left() : 0;
                const int gained = mGrowth.Souls - mWaysHad, kept = mGrowth.Potions - mWaysPotions, room = MaxPotions - mWaysPotions;
                const int counted = mGrowth.Gear >= 3 ? 0 : soulsOut + touched;
                std::ostringstream line; line << std::fixed << std::setprecision(2) << "cut\t" << group(j) << "\tbroken=" << broken << "\tsouls_out=" << soulsOut
                                              << "\ttouched=" << touched << "\tgained=" << gained << "\tsouls=" << mGrowth.Souls << "\tpotions_out=" << potionsOut
                                              << "\tpotions=" << mGrowth.Potions << "\ther_dy=" << her.y - jar.y << "\tjar=" << jar.x << "," << jar.y << "," << jar.z;
                if (mWaysDash) line << "\tby_her_slide_from=" << mWaysFrom << "\tshe_went=" << std::hypot(her.x - jar.x, her.z - jar.z);
                if (mWaysDash && jars[j].Id[0] == 'c')
                {   // (in a cave she slid at its wall: she must be in the cave still)
                    const bool in = mMap.InCave(her);
                    line << "\tin_the_cave=" << (in ? 1 : 0);
                    if (!in) { ++mWaysBad; line << "\tOUT_OF_THE_CAVE"; }
                }
                if (broken == 0) { ++mWaysBad; line << "\tNONE_BROKEN"; }
                if (gained != counted) { ++mWaysBad; line << "\tSOULS_NOT_COUNTED"; }
                if (kept != (std::min)(potionsOut, room)) { ++mWaysBad; line << "\tPOTIONS_NOT_KEPT"; }
                if (static_cast<int>(mWayside.LeftIds().size()) - mWaysLeft != potionsOut - kept) { ++mWaysBad; line << "\tPOTIONS_NOT_LEFT"; }
                row(line.str());
                ++mWaysPick; mWaysClock = 0;
            }
            return;
        }
        if (mWaysPhase == 2)
        {   // saved at the first nest; then more jars broken (and a jar with souls); then she falls (RollBack): all as saved
            const int nest = mMap.Nests.empty() ? 0 : mMap.Nests.front().Station;
            SaveHere(nest);
            const Growth::State saved = mGrowth;
            const size_t brokenSaved = mWayside.BrokenIds().size();
            int more = 0;
            for (const auto& jar : jars)
                if (!jar.Broken && more < 12) { Collect(mWayside.Strike(jar.P, 0, .2f, 359.f, MaxPotions - mGrowth.Potions)); ++more; }
            {   // a jar with souls, broken where it stands: they are hers as they set out
                const Wayside::Jar* pick = nullptr;
                for (const auto& jar : jars)
                    if (!jar.Broken && jar.Souls > 0) { pick = &jar; break; }
                if (!pick) { ++mWaysBad; row("soul_jar\tNO_JAR"); }
                else
                {
                    const int had = mGrowth.Souls, held = pick->Souls; const std::string id = pick->Id;
                    const auto gain = mWayside.Strike(pick->P, 0, .2f, 359.f, MaxPotions - mGrowth.Potions);
                    Collect(gain);
                    const bool ok = gain.Souls >= held && mGrowth.Souls - had == (mGrowth.Gear >= 3 ? 0 : gain.Souls);
                    row("soul_jar\t" + id + "\theld=" + std::to_string(held) + "\tgained=" + std::to_string(mGrowth.Souls - had) + "\ton_their_way=" + std::to_string(mSoulsOnWay) +
                        (ok ? "" : "\tSOULS_FAIL"));
                    if (!ok) ++mWaysBad;
                }
            }
            const int gained = mGrowth.Souls - saved.Souls; const size_t brokenThen = mWayside.BrokenIds().size();
            RollBack();
            const bool back = mGrowth.Souls == saved.Souls && mGrowth.Potions == saved.Potions && mGrowth.Gear == saved.Gear && mSoulsOnWay == 0 &&
                              mWayside.BrokenIds().size() == brokenSaved;
            row("rollback\tsaved_souls=" + std::to_string(saved.Souls) + "\tgained_after=" + std::to_string(gained) + "\tbroken_saved=" + std::to_string(brokenSaved) +
                "\tbroken_then=" + std::to_string(brokenThen) + "\tsouls_now=" + std::to_string(mGrowth.Souls) + "\tbroken_now=" + std::to_string(mWayside.BrokenIds().size()) +
                (back && gained > 0 && brokenThen > brokenSaved ? "" : "\tROLLBACK_FAIL"));
            if (!(back && gained > 0 && brokenThen > brokenSaved)) ++mWaysBad;
            LoadSave();
            const bool read = mSavedNest == nest && mSavedGrowth.Souls == saved.Souls && mSavedGrowth.Potions == saved.Potions && mSavedGrowth.Gear == saved.Gear &&
                              mSavedJars.size() == brokenSaved;
            row("reload\tnest=" + std::to_string(mSavedNest) + "\tsouls=" + std::to_string(mSavedGrowth.Souls) + "\tpotions=" + std::to_string(mSavedGrowth.Potions) + "\tjars=" +
                std::to_string(mSavedJars.size()) + (read ? "" : "\tRELOAD_FAIL"));
            if (!read) ++mWaysBad;
            mWaysPhase = 3; mWaysStep = 0; mWaysClock = 0;
            return;
        }
        if (mWaysPhase == 3)
        {   // (0.5.6) a potion she has no room for: it stands where its jar stood, is not hers while she carries five, is
            // saved there, is hers within her reach once she has room, and stands there again after a fall
            const int nest = mMap.Nests.empty() ? 0 : mMap.Nests.front().Station;
            const auto leftNow = [&] { return mWaysLeftJar < jars.size() && jars[mWaysLeftJar].Left; };
            const auto fail = [&](const std::string& what) { ++mWaysBad; row("left\t" + what); };
            if (mWaysStep == 0)
            {
                mWaysLeftJar = jars.size();
                for (size_t i = 0; i < jars.size(); ++i)
                    if (!jars[i].Broken && jars[i].Potion && jars[i].Id[0] == 't') { mWaysLeftJar = i; break; }
                if (mWaysLeftJar >= jars.size()) { fail("NO_POTION_JAR"); mWaysStep = 9; return; }
                const XMFLOAT3 at = jars[mWaysLeftJar].P; const std::string id = jars[mWaysLeftJar].Id;
                mGrowth.Potions = MaxPotions;
                const auto gain = mWayside.Strike(at, 0, .2f, 359.f, MaxPotions - mGrowth.Potions);
                Collect(gain);
                const bool stands = gain.Left == 1 && gain.Potions == 0 && leftNow() && mGrowth.Potions == MaxPotions;
                SaveHere(nest, true);
                const bool saved = std::find(mSavedLeft.begin(), mSavedLeft.end(), id) != mSavedLeft.end();
                row("left\tjar=" + id + "\tleft_by_the_blow=" + std::to_string(gain.Left) + "\tpotions=" + std::to_string(mGrowth.Potions) + "\tin_the_save=" + (saved ? "1" : "0") +
                    (stands ? "" : "\tNOT_LEFT") + (saved ? "" : "\tNOT_SAVED"));
                if (!stands) ++mWaysBad;
                if (!saved) ++mWaysBad;
                // she stands 2.2 m from it on the way's side, facing it, seen a little from her side: before she steps onto it
                XMFLOAT3 road = at; float best = 1e30f;
                for (const auto& q : mMap.Trail)
                {
                    const float d = (q.x - at.x) * (q.x - at.x) + (q.z - at.z) * (q.z - at.z);
                    if (d < best && std::abs(q.y - at.y) < 4) { best = d; road = q; }
                }
                float ax = road.x - at.x, az = road.z - at.z; const float l = (std::max)(.01f, std::sqrt(ax * ax + az * az)); ax /= l; az /= l;
                Put(host, {at.x + ax * 2.2f, at.y, at.z + az * 2.2f}, std::atan2(-ax, -az));
                world.MainCamera.Yaw = std::atan2(-ax, -az) + .6f;
                mWaysStep = 1; mWaysClock = 0;
                return;
            }
            const XMFLOAT3 where = jars[mWaysLeftJar].P;
            if (mWaysStep == 1)
            {
                if (mWaysClock > .8f && mWaysClock - dt <= .8f) mTourShot = L"potion_left";
                if (mWaysClock > 1.2f) { Put(host, where, world.MainCamera.Yaw); mWaysStep = 2; mWaysClock = 0; }   // (onto it, carrying five)
                return;
            }
            if (mWaysStep == 2 && mWaysClock > .6f)
            {
                const bool waits = leftNow() && mGrowth.Potions == MaxPotions;
                row(std::string("left\tshe_stands_on_it_with_five\tstill_there=") + (leftNow() ? "1" : "0") + "\tpotions=" + std::to_string(mGrowth.Potions) + (waits ? "" : "\tTAKEN_WITHOUT_ROOM"));
                if (!waits) ++mWaysBad;
                mGrowth.Potions = MaxPotions - 1;   // (as if she had drunk one)
                mWaysStep = 3; mWaysClock = 0;
                return;
            }
            if (mWaysStep == 3 && mWaysClock > .5f)
            {
                const bool hers = !leftNow() && mGrowth.Potions == MaxPotions;
                row(std::string("left\twith_room_for_it\tstill_there=") + (leftNow() ? "1" : "0") + "\tpotions=" + std::to_string(mGrowth.Potions) + (hers ? "" : "\tNOT_TAKEN"));
                if (!hers) ++mWaysBad;
                // she falls: as saved, it stands there again, and she carries the five she saved with
                RollBack();
                const bool back = leftNow() && mGrowth.Potions == MaxPotions;
                LoadSave();
                const bool read = std::find(mSavedLeft.begin(), mSavedLeft.end(), jars[mWaysLeftJar].Id) != mSavedLeft.end();
                row(std::string("left\tafter_a_fall\tthere_again=") + (back ? "1" : "0") + "\tpotions=" + std::to_string(mGrowth.Potions) + "\tread_from_the_save=" + (read ? "1" : "0") +
                    (back ? "" : "\tNOT_BACK") + (read ? "" : "\tNOT_READ"));
                if (!back) ++mWaysBad;
                if (!read) ++mWaysBad;
                mWaysStep = 9;
            }
            if (mWaysStep != 9) return;
            row(mWaysBad == 0 ? "WAYS_PASS" : "WAYS_FAIL\tbad=" + std::to_string(mWaysBad));
            Evidence(world, mWaysBad == 0 ? "WAYS_PASS" : "WAYS_FAIL");
            mWays = false; PostQuitMessage(mWaysBad == 0 ? 0 : 2);
        }
    }

    void EaglesAscentGame::CameraTest(DoorwaysGameHost& host, float dt)
    {
        auto& world = host.World;
        if (mClock < 3 || !world.RuntimeScene || !world.RuntimeScene->Loaded) return;
        const auto table = std::filesystem::path(mLog).parent_path() / "camera.tsv";
        if (!mCamWalks.empty())
        {   // her walks up and down (stairs): the camera as a player has it, following her
            auto& session = GameSession(); auto& p = world.MainPlayer; auto& c = world.MainCamera;
            const auto walks = std::filesystem::path(mLog).parent_path() / "camera-walk.tsv";
            const auto trailAt = [&](float along) { return mMap.Trail[static_cast<size_t>(std::clamp(along / EaglesAscent::TrailStep, 0.f, static_cast<float>(mMap.Trail.size() - 1)))]; };
            if (mCamStep < 0) { std::ofstream(walks, std::ios::trunc) << "walk\tway\tt\talong\ther_y\tcamera_y\tcamera_distance\ther_on_screen\tview_pitch\ttrees_hiding_her\n"; mCamStep = 0; mCamWay = 0; mCamClock = -1; }
            if (mCamWalk >= static_cast<int>(mCamWalks.size()))
            {
                session.ScriptedMove = 0;
                std::ofstream(walks, std::ios::app) << "CAMERA_DONE\n"; Evidence(world, "CAMERA_DONE"); mCameraTest = false; PostQuitMessage(0); return;
            }
            const auto [from, to] = mCamWalks[static_cast<size_t>(mCamWalk)];
            const float start = mCamWay == 0 ? from : to, goal = mCamWay == 0 ? to : from, step = mCamWay == 0 ? 1.f : -1.f;
            if (mCamClock < 0)
            {   // at its foot (or top), facing the way she goes, the camera as it is at the start
                XMFLOAT3 at = trailAt(start), next = trailAt(start + 8.f * step); float y = at.y;
                if (Standable(*world.RuntimeScene, at, y)) at.y = y;
                Put(host, at, std::atan2(next.x - at.x, next.z - at.z));
                c.Pitch = CameraPitch; c.FollowDistance = CameraDistance;
                session.ScriptedMove = 0; mCamClock = 0; mCamShot = 0; mCamLastY = at.y;
                return;
            }
            mCamClock += dt;
            if (mCamClock < 1.f) return;   // (the camera settles)
            // where she is along the way, and on toward the goal
            float best = 1e30f; size_t closest = 0;
            for (size_t i = 0; i < mMap.Trail.size(); ++i)
            {
                const float d = std::hypot(mMap.Trail[i].x - p.Position.x, mMap.Trail[i].z - p.Position.z) + std::abs(mMap.Trail[i].y - p.Position.y) * .5f;
                if (d < best) { best = d; closest = i; }
            }
            const float along = static_cast<float>(closest) * EaglesAscent::TrailStep;
            const XMFLOAT3 aim = trailAt(along + 6.f * step);
            c.Yaw = std::atan2(aim.x - p.Position.x, aim.z - p.Position.z);
            session.ScriptedMove = 'W'; session.ScriptedFast = false;
            {
                const XMFLOAT3 chest{p.Position.x, p.Position.y + 1.2f, p.Position.z};
                const float dx = chest.x - c.Position.x, dy = chest.y - c.Position.y, dz = chest.z - c.Position.z, d = std::sqrt(dx * dx + dy * dy + dz * dz);
                const float off = (std::atan2(dy, std::hypot(dx, dz)) - (c.Pitch + c.ViewPitchOffset)) / (c.FieldOfViewY * .5f);
                char line[220]; std::snprintf(line, sizeof line, "%d\t%s\t%.3f\t%.1f\t%.3f\t%.3f\t%.2f\t%.2f\t%.3f\t%d\n", mCamWalk, mCamWay == 0 ? "up" : "down", mCamClock, along,
                                                p.Position.y, c.Position.y, d, off, c.Pitch + c.ViewPitchOffset, mTrees.SeeThrough);
                std::ofstream(walks, std::ios::app) << line;
            }
            mCamShot += dt;
            if (mCamShot >= .5f && !mTourShots.empty())
            {
                mCamShot = 0;
                wchar_t name[64]; swprintf_s(name, L"walk_%d_%s_%05.1f", mCamWalk, mCamWay == 0 ? L"up" : L"down", mCamClock); mTourShot = name;
            }
            if ((step > 0 ? along >= goal : along <= goal) || mCamClock > 60.f)
            {
                session.ScriptedMove = 0; mCamClock = -1;
                if (++mCamWay > 1) { mCamWay = 0; ++mCamWalk; }
            }
            return;
        }
        constexpr float Pitches[] = {-1.2f, -.8f, -.5f, -.25f, -.04f, .15f, .3f, .45f, .6f, .75f, .9f, 1.1f};
        constexpr int Steps = static_cast<int>(sizeof(Pitches) / sizeof(Pitches[0]));
        const float end = static_cast<float>(mMap.Trail.size() - 1) * EaglesAscent::TrailStep;
        if (mCamStep < 0)
        {
            std::ofstream(table, std::ios::trunc) << "along\tpitch\tset_pitch\tcamera_distance\tcamera_over_her\ther_on_screen\n";
            mCamAlong = 60.f; mCamStep = Steps;
        }
        if (mCamStep >= Steps)
        {   // the next place: on the way, facing up it, where she can stand
            if (mCamAlong > end - 20.f) { std::ofstream(table, std::ios::app) << "CAMERA_DONE\n"; Evidence(world, "CAMERA_DONE"); mCameraTest = false; PostQuitMessage(0); return; }
            const auto trailAt = [&](float along) { return mMap.Trail[static_cast<size_t>(std::clamp(along / EaglesAscent::TrailStep, 0.f, static_cast<float>(mMap.Trail.size() - 1)))]; };
            XMFLOAT3 p = trailAt(mCamAlong), q = trailAt(mCamAlong + 8.f); float y = p.y;
            if (Standable(*world.RuntimeScene, p, y)) p.y = y;
            Put(host, p, std::atan2(q.x - p.x, q.z - p.z));
            mCamStep = 0; mCamClock = 0; mCamAlong += mCamEvery;
            return;
        }
        mCamClock += dt;
        world.MainCamera.Pitch = Pitches[mCamStep]; world.MainCamera.Yaw = world.MainPlayer.Yaw;
        if (mCamClock > .9f && mCamClock - dt <= .9f && !mTourShots.empty())
        {
            wchar_t name[64]; swprintf_s(name, L"cam_%05d_%d", static_cast<int>(mCamAlong - mCamEvery), mCamStep); mTourShot = name;
        }
        if (mCamClock > 1.1f)
        {   // where the camera came to, and where she is in its view (0 the middle .. 1 the top or bottom edge; > 1 out)
            const auto& c = world.MainCamera; const auto& her = world.MainPlayer.Position;
            const XMFLOAT3 chest{her.x, her.y + 1.2f, her.z};
            const float dx = chest.x - c.Position.x, dy = chest.y - c.Position.y, dz = chest.z - c.Position.z, d = std::sqrt(dx * dx + dy * dy + dz * dz);
            const float toHer = std::atan2(dy, std::hypot(dx, dz)), off = std::abs(toHer - (c.Pitch + c.ViewPitchOffset)) / (c.FieldOfViewY * .5f);
            char line[200]; std::snprintf(line, sizeof line, "%.0f\t%.2f\t%.2f\t%.2f\t%.2f\t%.2f\n", mCamAlong - mCamEvery, c.Pitch, Pitches[mCamStep], d, c.Position.y - her.y, off);
            std::ofstream(table, std::ios::app) << line;
            ++mCamStep; mCamClock = 0;
        }
    }

    void EaglesAscentGame::SideWalk(DoorwaysGameHost& host, float dt)
    {
        auto& world = host.World; auto& session = GameSession(); auto& p = world.MainPlayer;
        if (mClock < 3 || !world.RuntimeScene || !world.RuntimeScene->Loaded || mMap.Trail.empty()) return;
        host.Combat.RestorePlayerHealth(world, 10000);   // (she is kept whole: a long drop is not a death here)
        const auto table = std::filesystem::path(mLog).parent_path() / "side.tsv";
        const float end = static_cast<float>(mMap.Trail.size() - 1) * EaglesAscent::TrailStep;
        const auto trailAt = [&](float along) { return mMap.Trail[static_cast<size_t>(std::clamp(along / EaglesAscent::TrailStep, 0.f, static_cast<float>(mMap.Trail.size() - 1)))]; };
        const auto flown = [&](float along) { for (const auto& f : mMap.FlyStretches) if (along > f.From - 6.f && along < f.To + 6.f) return true; return false; };
        if (mSideAlong < 0)
        {
            std::ofstream(table, std::ios::trunc) << "along\tside\tresult\toff_m\tdrop_m\tseconds\tx\ty\tz\tslope_ahead\tstep_ahead\ton_stair\tsteep_held\tgame_wall\tgame_into\n";
            if (mSideTrace) std::ofstream(std::filesystem::path(mLog).parent_path() / "side-trace.tsv", std::ios::trunc) << "along\tside\tt\toff\tx\ty\tz\tgrounded\tland\tland_low\tground_under\tground_over\tcam_x\tcam_y\tcam_z\tcam_land\tcam_cave\ther_cave\n";
            mSideAlong = std::max(mSideFrom, 8.f); mSideSide = 0; mSideClock = -1;
        }
        if (mSideClock < 0)
        {   // the next run: on the way, facing straight off it
            while (mSideAlong <= std::min(mSideTo, end - 8.f) && flown(mSideAlong)) mSideAlong += mSideEvery;
            if (mSideAlong > std::min(mSideTo, end - 8.f))
            {
                session.ScriptedMove = 0;
                std::ofstream out(table, std::ios::app);
                for (const auto& [what, n] : mSideCount) out << "count\t" << what << '\t' << n << '\n';
                out << (mSideBad == 0 ? "SIDE_PASS" : "SIDE_FAIL") << "\tbad=" << mSideBad << '\n';
                out.close();
                Evidence(world, mSideBad == 0 ? "SIDE_PASS" : "SIDE_FAIL"); mSideWalk = false; PostQuitMessage(mSideBad == 0 ? 0 : 2); return;
            }
            const XMFLOAT3 a = trailAt(mSideAlong - 4.f), b = trailAt(mSideAlong + 4.f);
            XMFLOAT3 at = trailAt(mSideAlong); float y = at.y;
            if (Standable(*world.RuntimeScene, at, y)) at.y = y;
            mSideYaw = std::atan2(b.x - a.x, b.z - a.z) + (mSideAhead ? 0.f : mSideSide == 0 ? -XM_PIDIV2 : XM_PIDIV2);
            Put(host, at, mSideYaw);
            session.ScriptedMove = 0; mSideClock = 0; mSideStill = 0; mSideUnder = 0; mSideStart = at; mSideLast = at; mSideLow = at.y;
            mSideKeys = {}; GetNyxaraKit().ResetCooldowns();
            mSideSteep = mSideSteepLast = GetDoorwaysRuntimeSteepGroundStats().HeldMoves; mSideWall = mMap.WallHolds;
            return;
        }
        mSideClock += dt;
        world.MainCamera.Yaw = mSideYaw; world.MainCamera.Pitch = -.12f; p.Yaw = mSideYaw;
        if (mSideDash && mSideClock < 1.2f)
        {   // (with her slide: held where she was stood until a slide of the run before is over; it takes a second)
            Put(host, mSideStart, mSideYaw); session.ScriptedMove = 0; mSideLast = p.Position; mSideLow = mSideStart.y; return;
        }
        if (mSideClock < (mSideDash ? 1.5f : .4f)) { session.ScriptedMove = 0; mSideLast = p.Position; return; }
        session.ScriptedMove = 'W'; session.ScriptedFast = !mSideJog;
        mSideKeys.K1 = mSideDash && mSideClock < 1.6f;   // (F, as she sets off)
        const float fx = std::sin(mSideYaw), fz = std::cos(mSideYaw);
        const float off = std::hypot(p.Position.x - mSideStart.x, p.Position.z - mSideStart.z);
        const float moved = std::hypot(p.Position.x - mSideLast.x, p.Position.z - mSideLast.z);
        mSideLast = p.Position; mSideLow = std::min(mSideLow, p.Position.y);
        mSideStill = (dt > 0 && moved / dt < .6f) ? mSideStill + dt : 0;
        if (mSideTrace)
        {   // the frame: and the walkable ground under her (to 40 m down) and over her (to 40 m up), as the engine finds it;
            // the camera's place, the land at it, and whether it and she are in a cave (the camera under the land outside one)
            const float x = p.Position.x, z = p.Position.z, y = p.Position.y;
            const auto below = QueryDoorwaysRuntimeSceneWalkableGroundInHeightRange(*world.RuntimeScene, x, z, y - 40.f, y + .3f);
            const auto above = QueryDoorwaysRuntimeSceneWalkableGroundInHeightRange(*world.RuntimeScene, x, z, y + .3f, y + 40.f);
            const XMFLOAT3 eye = world.MainCamera.Position;
            char row[420];
            std::snprintf(row, sizeof row, "%.0f\t%s\t%.3f\t%.2f\t%.2f\t%.2f\t%.2f\t%d\t%.2f\t%.2f\t%s\t%s\t%.2f\t%.2f\t%.2f\t%.2f\t%d\t%d\n", mSideAlong, mSideAhead ? "ahead" : mSideSide == 0 ? "left" : "right", mSideClock, off, x, y, z,
                          p.IsGrounded ? 1 : 0, mMap.Land(x, z), mMap.LandLow(x, z), below.Hit ? std::to_string(below.GroundY).substr(0, 7).c_str() : "-", above.Hit ? std::to_string(above.GroundY).substr(0, 7).c_str() : "-",
                          eye.x, eye.y, eye.z, mMap.Land(eye.x, eye.z), mMap.InCave(eye) ? 1 : 0, mMap.InCave({x, y + 1.f, z}) ? 1 : 0);
            std::ofstream(std::filesystem::path(mLog).parent_path() / "side-trace.tsv", std::ios::app) << row;
            mSideShot += dt;
            if (mSideFilm && mSideShot >= mSideShotEvery && !mTourShots.empty())
            {
                mSideShot = 0;
                wchar_t name[64]; swprintf_s(name, L"film_%05d_%s_%05.2f", static_cast<int>(mSideAlong), mSideAhead ? L"ahead" : mSideSide == 0 ? L"left" : L"right", mSideClock); mTourShot = name;
            }
        }
        const auto steepHeld = GetDoorwaysRuntimeSteepGroundStats().HeldMoves;   // (the engine's steep walls held her this frame)
        const bool steepNow = steepHeld != mSideSteepLast; mSideSteepLast = steepHeld;
        const bool under = !p.IsGrounded && p.Position.y < mMap.LandLow(p.Position.x, p.Position.z) - 4.f && !mMap.InCave(p.Position);
        mSideUnder = under ? mSideUnder + dt : 0;
        std::string result;
        if (off >= 30.f) result = "free";
        else if (mSideUnder > .3f) result = "FELL_THROUGH";
        else if (mSideClock > (mSideJog ? 14.f : mSideDash ? 9.5f : 8.4f)) result = "timeout";
        else if (mSideStill > .8f && p.IsGrounded)
        {
            EaglesAscent::Trunk t;
            const float l0 = mMap.Land(p.Position.x + fx * .5f, p.Position.z + fz * .5f), l1 = mMap.Land(p.Position.x + fx * 3.f, p.Position.z + fz * 3.f);
            const float slope = (l1 - l0) / 2.5f;
            const auto ahead = QueryDoorwaysRuntimeSceneWalkableGroundInHeightRange(*world.RuntimeScene, p.Position.x + fx * .9f, p.Position.z + fz * .9f, p.Position.y - 3.f, p.Position.y + 4.f);
            if (mMap.NearestTrunk(p.Position.x + fx * .6f, p.Position.y, p.Position.z + fz * .6f, 1.2f, t)) result = "tree";
            else if (mMap.DrawnTop(p.Position.x + fx * .6f, p.Position.z + fz * .6f) > p.Position.y + EaglesAscent::IntoRock) result = "wall";   // a face as drawn
            else if (mMap.IntoHolds != mSideInto) result = "held_at_edge";   // held from walking into the mountain where its ground ended
            else if (steepNow) result = "steep_wall";                         // the engine's steep walls (a face of the collision)
            else if (l1 < .5f) result = "water";
            else if (slope > 1.2f || mMap.Sliding) result = "steep";
            else if (ahead.Hit && ahead.GroundY > p.Position.y + .45f) result = "step";
            else if (const auto* block = FindDoorwaysRuntimeSceneBlockingProxyForPlayer(*world.RuntimeScene, {p.Position.x + fx * .6f, p.Position.y + .05f, p.Position.z + fz * .6f},
                                                                                         p.CollisionRadius, p.CollisionHeight);
                     block && (block->Name.find("PieceBlock") != std::string::npos || block->SourceObjectName.find("PieceBlock") != std::string::npos))
                result = "post_or_rail";   // (2026-11-29: a post, a rail or a lamp of the path's stone pieces, build_mountain.py's blocks_of: the
                                           // lamp bridge's railing at 2,900 m, BLOCKED in every run since 2026-11-28)
            else result = "BLOCKED";
        }
        if (result.empty()) return;
        const float l0 = mMap.Land(p.Position.x + fx * .5f, p.Position.z + fz * .5f), l1 = mMap.Land(p.Position.x + fx * 3.f, p.Position.z + fz * 3.f);
        const auto ahead = QueryDoorwaysRuntimeSceneWalkableGroundInHeightRange(*world.RuntimeScene, p.Position.x + fx * .9f, p.Position.z + fz * .9f, p.Position.y - 3.f, p.Position.y + 4.f);
        const bool stair = std::isfinite(mMap.TreadTop(mSideStart.x, mSideStart.z, mSideStart.y));
        const bool bad = result == "BLOCKED" || result == "FELL_THROUGH";
        mSideBad += bad ? 1 : 0; ++mSideCount[result + (stair ? "_on_stair" : "")];
        char line[360];
        std::snprintf(line, sizeof line, "%.0f\t%s\t%s\t%.1f\t%.1f\t%.1f\t%.2f\t%.2f\t%.2f\t%.2f\t%s\t%d\t%llu\t%d\t%d\n", mSideAlong, mSideAhead ? "ahead" : mSideSide == 0 ? "left" : "right", result.c_str(), off,
                      mSideStart.y - mSideLow, mSideClock, p.Position.x, p.Position.y, p.Position.z, (l1 - l0) / 2.5f,
                      ahead.Hit ? std::to_string(ahead.GroundY - p.Position.y).substr(0, 5).c_str() : "-", stair ? 1 : 0,
                      static_cast<unsigned long long>(steepHeld - mSideSteep), mMap.WallHolds - mSideWall, mMap.IntoHolds - mSideInto);
        std::ofstream(table, std::ios::app) << line;
        if ((bad || result == "timeout") && !mTourShots.empty())
        {
            wchar_t name[64]; swprintf_s(name, L"side_%05d_%s_%S", static_cast<int>(mSideAlong), mSideAhead ? L"ahead" : mSideSide == 0 ? L"left" : L"right", result.c_str()); mTourShot = name;
        }
        session.ScriptedMove = 0; mSideClock = -1; mSideInto = mMap.IntoHolds;
        if (mSideAhead || ++mSideSide > 1) { mSideSide = 0; mSideAlong += mSideEvery; }
    }

    // The soul test (CAUCASIAN_EAGLE_DEMO=15): her soul, Q (THREAD STEP), at places along the way (EaglesAscentGame.h).
    // Its steps, each on its own clock: stood on the way; (the first place) Q in flight; settled; Q, her leaving; her run
    // on; (the first place) her window opened and closed; Q, her way back; on her feet; (the first place) put at a nest.
    // Unattended (CAUCASIAN_EAGLE_DEMO=16): her horses on their rings. For each ring with both its stables: she is put by
    // its first stable's horse and takes it (G); rides 150 m of the way, steered along its middle (W, A and D); then before
    // each of its gaps in turn (put 55 m short of it, she on it): cantering on, Space 2 to 6 m before its brink: it must
    // land beyond with her on it; at the second gap first without Space: it must go over the brink and fall into the gap
    // (2026-11-29, the owner: it "should fall if where crossed the edges"); she gets down there, it must wait where she
    // left it, she takes it again, and that gap is leapt from 55 m short; then put
    // 60 m short of the last stable, ridden past it: the ring's end must hold it within 7 m of the stable's door; G there:
    // given back (its stable the last). The jars its hooves break are counted: none on a ring is a failure; nor may it
    // stray further from the way's middle than its half width (RingHalf). G's prompt is read before each G and once she is 160 m from her horse:
    // RIDE THE ... by it, nothing on it at a gap or far from it, LEAVE THE ... IN ITS STABLE on it by its last stable
    // (CAUCASIAN_EAGLE_RIDE_SHOTS: the runner takes pictures, the HUD too, by its horse and at its last stable). ride.tsv:
    // a line a step; RIDE_PASS or RIDE_FAIL at its end.
    // The cliff cities' townspeople's test (CAUCASIAN_EAGLE_DEMO=17; EaglesAscentGame.h: FolkTest)
    void EaglesAscentGame::FolkTest(DoorwaysGameHost& host, float dt)
    {
        auto& world = host.World; auto& session = GameSession();
        session.ScriptedMove = 0; session.ScriptedFast = false;
        if (mClock < 3) return;
        host.Combat.RestorePlayerHealth(world, 10000);
        const auto table = std::filesystem::path(mLog).parent_path() / "folk.tsv";
        const auto row = [&](const std::string& line) { std::ofstream(table, std::ios::app) << line << '\n'; };
        const auto finish = [&]()
        {
            row(mFolkBad == 0 ? "FOLK_PASS" : "FOLK_FAIL\tbad=" + std::to_string(mFolkBad));
            Evidence(world, mFolkBad == 0 ? "FOLK_PASS" : "FOLK_FAIL");
            mFolkTest = false; PostQuitMessage(mFolkBad == 0 ? 0 : 2);
        };
        const auto groundNear = [&](float x, float z, float nearY, float& y)
        {
            if (!world.RuntimeScene) return false;
            const auto hit = QueryDoorwaysRuntimeSceneWalkableGroundInHeightRange(*world.RuntimeScene, x, z, nearY - .8f, nearY + .8f);
            if (!hit.Hit) return false;
            y = hit.GroundY; return true;
        };
        const int people = mFolk.Count();
        if (mFolkStep < 0)
        {
            if (!mFolkOn || !mFolk.Placed())
            {
                if (mClock < 9) return;
                std::ofstream(table, std::ios::trunc) << "what\tvalues\n";
                row(std::string("NO_TOWNSPEOPLE\tloaded=") + (mFolk.Loaded() ? "yes" : "no")); ++mFolkBad; finish(); return;
            }
            std::ofstream(table, std::ios::trunc) << "what\tvalues\n";
            for (const auto& line : mFolk.PlaceReport) row(line);
            row("people\t" + std::to_string(people));
            if (people < 15) { ++mFolkBad; row("TOO_FEW"); }
            mFolkStep = 0; mFolkCity = 0; mFolkClock = 0;
            return;
        }
        if (mFolkCity >= static_cast<int>(mMap.CliffCities.size())) { finish(); return; }
        const EaglesAscent::CityWalk* stair = nullptr;
        for (const auto& w : mMap.CityWalks) if (w.City == mFolkCity && w.P.size() >= 14) { stair = &w; break; }
        if (!stair) { row("city\t" + std::to_string(mFolkCity) + "\tNO_STAIRWAY"); ++mFolkBad; ++mFolkCity; return; }
        const bool first = mFolkClock < dt * .5f + 1e-4f;
        mFolkClock += dt;
        const auto ofCity = [&](int i) { return mFolk.Look(i).City == mFolkCity; };
        const auto city = std::to_string(mFolkCity);
        if (mFolkStep == 0)
        {   // by the foot of its first stairway, 5 m out, looking up at it; its people watched for 14 s
            const XMFLOAT3 foot = stair->P[0], up = stair->P[3];
            float dx = foot.x - up.x, dz = foot.z - up.z; const float l = std::max(.01f, std::hypot(dx, dz)); dx /= l; dz /= l;
            XMFLOAT3 at{foot.x + dx * 5, foot.y, foot.z + dz * 5};
            if (!groundNear(at.x, at.z, foot.y, at.y)) at = foot;
            const float yaw = std::atan2(-dx, -dz);
            if (first)
            {
                Put(host, at, yaw);
                mFolkChecks.assign(static_cast<size_t>(people), 0); mFolkOff.assign(static_cast<size_t>(people), 0);
                mFolkInHouse.assign(static_cast<size_t>(people), 0); mFolkClips0.assign(static_cast<size_t>(people), 0);
                mFolkWalked0.assign(static_cast<size_t>(people), 0.f); mFolkCheck = 0;
                for (int i = 0; i < people; ++i) { const auto s = mFolk.Look(i); mFolkClips0[static_cast<size_t>(i)] = s.Clips; mFolkWalked0[static_cast<size_t>(i)] = s.Walked; }
            }
            world.MainCamera.Yaw = yaw; world.MainCamera.Pitch = .14f;
            if (mFolkClock > 2.5f && mFolkClock - dt <= 2.5f) mTourShot = L"folk_" + std::to_wstring(mFolkCity) + L"_street";
            if (mFolkClock > 1.f && mFolkClock - mFolkCheck >= .25f)
            {
                mFolkCheck = mFolkClock;
                for (int i = 0; i < people; ++i)
                {
                    if (!ofCity(i)) continue;
                    const auto s = mFolk.Look(i);
                    float y = 0;
                    ++mFolkChecks[static_cast<size_t>(i)];
                    if (!groundNear(s.P.x, s.P.z, s.P.y, y) || std::abs(y - s.P.y) > .35f) ++mFolkOff[static_cast<size_t>(i)];
                    if (mFolk.InHouse(mFolkCity, s.P.x, s.P.z, -.15f)) ++mFolkInHouse[static_cast<size_t>(i)];
                }
            }
            if (mFolkClock >= 15.f)
            {
                for (int i = 0; i < people; ++i)
                {
                    if (!ofCity(i)) continue;
                    const auto s = mFolk.Look(i);
                    const auto k = static_cast<size_t>(i);
                    const float walked = s.Walked - mFolkWalked0[k];
                    const int clips = s.Clips - mFolkClips0[k];
                    const bool walker = s.Role == CityFolk::Carrier || s.Role == CityFolk::Head;
                    std::string why;
                    if (mFolkChecks[k] == 0 || mFolkOff[k] * 10 > mFolkChecks[k]) why += " OFF_GROUND";
                    if (mFolkInHouse[k] > 0) why += " IN_A_HOUSE";
                    if (clips < 1 && walked < 1.f) why += " STILL";   // (neither its moves changed nor walked)
                    if (walker && walked < 3.f) why += " NOT_WALKING";
                    std::ostringstream line; line << std::fixed << std::setprecision(2);
                    line << "person\t" << city << "\t" << i << "\t" << CityFolk::KindName(s.Kind) << "\t" << CityFolk::RoleName(s.Role) << "\twalked=" << walked
                         << "\tmoves=" << clips << "\toff=" << mFolkOff[k] << "/" << mFolkChecks[k] << "\tin_house=" << mFolkInHouse[k] << "\tnow=" << s.Clip
                         << "\tat=" << s.P.x << "," << s.P.y << "," << s.P.z << (why.empty() ? "\tOK" : "\tBAD" + why);
                    row(line.str());
                    if (!why.empty()) ++mFolkBad;
                }
                mFolkStep = 1; mFolkClock = 0;
            }
            return;
        }
        if (mFolkStep == 1)
        {   // on a terrace of it, looking along it
            const size_t i = std::min<size_t>(12, stair->P.size() - 2);
            const float yaw = std::atan2(stair->P[i + 1].x - stair->P[i].x, stair->P[i + 1].z - stair->P[i].z);
            if (first) Put(host, stair->P[i], yaw);
            world.MainCamera.Yaw = yaw; world.MainCamera.Pitch = .02f;
            if (mFolkClock > 2.5f && mFolkClock - dt <= 2.5f) mTourShot = L"folk_" + std::to_wstring(mFolkCity) + L"_terrace";
            if (mFolkClock >= 3.f) { mFolkStep = 2; mFolkClock = 0; mFolkGreet = -1; }
            return;
        }
        if (mFolkStep == 2)
        {   // before one who stands at its place (the farthest from the terrace she stood on of those free to meet her: one
            // that met her by the stairway's foot, step 0, meets her again only MeetAgain seconds after): it must turn to her
            if (first)
            {
                const XMFLOAT3 terrace = stair->P[std::min<size_t>(12, stair->P.size() - 2)];
                float best = -1;
                for (int i = 0; i < people; ++i)
                {
                    if (!ofCity(i)) continue;
                    const auto s = mFolk.Look(i);
                    if (s.Walking || s.Meeting || s.MetAgo <= CityFolk::MeetAgain || s.Role == CityFolk::Carrier || s.Role == CityFolk::Head) continue;
                    const float d = std::hypot(s.P.x - terrace.x, s.P.z - terrace.z);
                    if (d > best) { best = d; mFolkGreet = i; }
                }
                if (mFolkGreet < 0) { row("greet\t" + city + "\tNO_ONE_STANDING"); ++mFolkBad; ++mFolkCity; mFolkStep = 0; mFolkClock = 0; return; }
                const auto s = mFolk.Look(mFolkGreet);
                const float fx = std::sin(s.Yaw), fz = std::cos(s.Yaw);
                bool put = false;
                for (const auto& dir : {XMFLOAT2{fx, fz}, XMFLOAT2{-fx, -fz}, XMFLOAT2{fz, -fx}, XMFLOAT2{-fz, fx}})
                {
                    XMFLOAT3 at{s.P.x + dir.x * 2.4f, s.P.y, s.P.z + dir.y * 2.4f};
                    if (!groundNear(at.x, at.z, s.P.y, at.y) || mFolk.InHouse(mFolkCity, at.x, at.z, .3f)) continue;
                    Put(host, at, std::atan2(-dir.x, -dir.y)); put = true; break;
                }
                if (!put) { row("greet\t" + city + "\tNO_GROUND_BEFORE\t" + CityFolk::KindName(s.Kind)); ++mFolkBad; ++mFolkCity; mFolkStep = 0; mFolkClock = 0; return; }
            }
            const auto s = mFolk.Look(mFolkGreet);
            const auto& her = world.MainPlayer.Position;
            world.MainCamera.Yaw = std::atan2(s.P.x - her.x, s.P.z - her.z) + .75f; world.MainCamera.Pitch = -.08f;   // (from aside: it, not her back)
            if (mFolkClock > 2.6f && mFolkClock - dt <= 2.6f) mTourShot = L"folk_" + std::to_wstring(mFolkCity) + L"_greet";
            if (mFolkClock >= 3.f)
            {
                const float off = std::abs(std::remainder(std::atan2(her.x - s.P.x, her.z - s.P.z) - s.Yaw, 6.2831853f)) * 57.29578f;
                const bool ok = s.Meeting && off < 30.f;
                std::ostringstream line; line << std::fixed << std::setprecision(1);
                line << "greet\t" << city << "\t" << mFolkGreet << "\t" << CityFolk::KindName(s.Kind) << "\t" << CityFolk::RoleName(s.Role) << "\tmeeting=" << (s.Meeting ? "yes" : "no")
                     << "\toff_degrees=" << off << "\tnow=" << s.Clip << (ok ? "\tOK" : "\tBAD");
                row(line.str());
                if (!ok) ++mFolkBad;
                mFolkStep = 3; mFolkClock = 0; mFolkShot = 0; mFolkShown.clear();
            }
            return;
        }
        if (mFolkStep == 3)
        {   // three of its people pictured near (the camera close, beside her): at their work, 4.3 m from her (not met)
            if (mFolkShot >= 3)
            {
                world.MainCamera.FollowDistance = CameraDistance;
                ++mFolkCity; mFolkStep = 0; mFolkClock = 0;
                return;
            }
            if (first)
            {
                int pick = -1, score = 1 << 20;   // (one standing at its place, of a kind not pictured yet)
                for (int i = 0; i < people; ++i)
                {
                    if (!ofCity(i) || std::find(mFolkShown.begin(), mFolkShown.end(), i) != mFolkShown.end()) continue;
                    const auto s = mFolk.Look(i);
                    if (s.Walking || s.Meeting) continue;
                    bool kindShown = false;
                    for (const int j : mFolkShown) kindShown = kindShown || mFolk.Look(j).Kind == s.Kind;
                    const int sc = (kindShown ? 1000 : 0) + i;
                    if (sc < score) { score = sc; pick = i; }
                }
                if (pick < 0) { mFolkShot = 3; return; }
                mFolkShown.push_back(pick);
                const auto s = mFolk.Look(pick);
                bool put = false;
                for (const float da : {.8f, -.8f, 1.57f, -1.57f, 0.f, 2.4f, -2.4f})   // (she 4.3 m off, before it and aside first)
                {
                    const float a = s.Yaw + da;
                    XMFLOAT3 at{s.P.x + std::sin(a) * 4.3f, s.P.y, s.P.z + std::cos(a) * 4.3f};
                    if (!groundNear(at.x, at.z, s.P.y, at.y) || std::abs(at.y - s.P.y) > .5f || mFolk.InHouse(mFolkCity, at.x, at.z, .3f)) continue;
                    bool seen = true;   // (no house between them)
                    for (float u = .1f; u < .95f && seen; u += .1f) seen = !mFolk.InHouse(mFolkCity, s.P.x + (at.x - s.P.x) * u, s.P.z + (at.z - s.P.z) * u, .05f);
                    if (!seen) continue;
                    Put(host, at, std::atan2(-std::sin(a), -std::cos(a))); put = true; break;
                }
                if (!put) { ++mFolkShot; mFolkClock = 0; return; }
                mFolkGreet = pick;
            }
            const auto s = mFolk.Look(mFolkGreet);
            const auto& her = world.MainPlayer.Position;
            world.MainCamera.FollowDistance = 2.4f;
            world.MainCamera.Yaw = std::atan2(s.P.x - her.x, s.P.z - her.z) + .45f; world.MainCamera.Pitch = -.06f;
            if (mFolkClock > 1.6f && mFolkClock - dt <= 1.6f)
                mTourShot = L"folk_" + std::to_wstring(mFolkCity) + L"_near_" + std::to_wstring(mFolkShot);
            if (mFolkClock >= 2.f)
            {
                row("near\t" + city + "\t" + std::to_string(mFolkShot) + "\t" + CityFolk::KindName(s.Kind) + "\t" + CityFolk::RoleName(s.Role) + "\t" + s.Clip);
                ++mFolkShot; mFolkClock = 0;
            }
        }
    }

    void EaglesAscentGame::RideTest(DoorwaysGameHost& host, float dt)
    {
        auto& world = host.World; auto& session = GameSession(); auto& p = world.MainPlayer; auto& kit = GetNyxaraKit();
        if (mClock < 3 || !world.RuntimeScene || !world.RuntimeScene->Loaded || !mWayside.Laid()) return;
        host.Combat.RestorePlayerHealth(world, 10000);   // (she is kept whole)
        // m from a ring way's middle to its edge (the map's rings.HALF: 2.6 until 2026-11-29, the owner: "round pathes are so
        // small for horse and make it 3x time width")
        constexpr float RingHalf = 7.8f;
        const auto table = std::filesystem::path(mLog).parent_path() / "ride.tsv";
        const auto fail = [&](const std::string& why) { ++mRideBad; mRideWhy += (mRideWhy.empty() ? "" : ",") + why; std::ofstream(table, std::ios::app) << "FAIL\t" << why << '\n'; };
        const auto note = [&](const std::string& what) { std::ofstream(table, std::ios::app) << mRideRing + 1 << '\t' << what << '\n'; };
        // (ride-test.ps1 -Shots, CAUCASIAN_EAGLE_RIDE_SHOTS: a picture of the game's window, its HUD too, asked of the runner
        // by want.txt in that folder, which it removes once it has the picture: true while the step waits, 8 s at most)
        const auto rideShot = [&](const std::string& name)
        {
            if (mRideShots.empty()) return false;
            std::error_code e;
            const auto ask = mRideShots / "want.txt";
            if (mRideShotName != name)
            {
                mRideShotName = name; mRideShotWait = 0;
                { std::ofstream(mRideShots / "want.tmp") << name << '\n'; }
                std::filesystem::rename(mRideShots / "want.tmp", ask, e);
                return !e;
            }
            mRideShotWait += dt;
            return std::filesystem::exists(ask, e) && mRideShotWait < 8.f;
        };
        enum : int { AtRing, AtTake, AtWarm, AtGap, AtGapRide, AtLeave, AtEnd, AtEndRide, AtGive, AtNext };
        const auto go = [&](int step) { mRideStep = step; mRideClock = 0; mRideOnce = 0; mRideStill = 0; mRideJumped = false; };
        if (mRideStep < 0) { std::ofstream(table, std::ios::trunc) << "ring\tstep\n"; go(AtRing); }
        mRideClock += dt;
        session.ScriptedJump = false;
        // ring r's line, its m along each point, a point and a heading m along it
        const int r = mRideRing, kind = r < RingHorseCount ? RingHorse[r] : -1;
        const std::wstring horse = r == 0 ? L"CAUCASIAN HORSE" : r == 1 ? L"FIRE HORSE" : L"FROST HORSE";   // (as the game calls it)
        // what G's prompt says where she is: what G does there, or nothing (2026-11-28)
        const auto promptIs = [&](const std::wstring& want, const std::string& what)
        {
            const std::wstring said = kit.RidePrompt();
            std::string words;
            for (const wchar_t c : said) words += c == L' ' ? '_' : static_cast<char>(c);
            const XMFLOAT3 its = kit.HorseAt(kind);
            const std::string apart = std::to_string(std::hypot(its.x - p.Position.x, its.z - p.Position.z));
            if (said != want) fail("ring" + std::to_string(r + 1) + "_prompt_" + what + "_said_" + (words.empty() ? std::string("nothing") : words) + "_apart_" + apart);
            else note("prompt_" + what + "_" + (words.empty() ? std::string("none") : words) + "_apart_" + apart);
        };
        const std::vector<XMFLOAT3>* line = r < static_cast<int>(mMap.Rings().size()) ? &mMap.Rings()[static_cast<size_t>(r)] : nullptr;
        std::vector<float> along;
        if (line) { along.assign(line->size(), 0.f); for (size_t i = 1; i < line->size(); ++i) along[i] = along[i - 1] + std::hypot((*line)[i].x - (*line)[i - 1].x, (*line)[i].z - (*line)[i - 1].z); }
        const auto at = [&](float m, float& yaw)
        {
            const size_t n = line->size();
            size_t i = static_cast<size_t>(std::upper_bound(along.begin(), along.end(), m) - along.begin());
            i = std::clamp<size_t>(i, 1, n - 1);
            const XMFLOAT3 a = (*line)[i - 1], b = (*line)[i];
            const float t = std::clamp((m - along[i - 1]) / (std::max)(along[i] - along[i - 1], 1e-3f), 0.f, 1.f);
            yaw = std::atan2(b.x - a.x, b.z - a.z);
            return XMFLOAT3{a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t};
        };
        const auto alongOf = [&](const XMFLOAT3& q)
        {
            float best = 1e30f, m = 0;
            for (size_t i = 1; i < line->size(); ++i)
            {
                const XMFLOAT3 a = (*line)[i - 1], b = (*line)[i];
                const float dx = b.x - a.x, dz = b.z - a.z, l2 = (std::max)(dx * dx + dz * dz, 1e-6f);
                const float t = std::clamp(((q.x - a.x) * dx + (q.z - a.z) * dz) / l2, 0.f, 1.f);
                const float d = std::hypot(a.x + dx * t - q.x, a.z + dz * t - q.z);
                if (d < best) { best = d; m = along[i - 1] + t * std::sqrt(l2); }
            }
            return m;
        };
        const EaglesAscent::RingStable* ends[2] = {};
        std::vector<const EaglesAscent::RingGap*> gaps;
        if (line)
        {
            for (const auto& s : mMap.RingStables) if (s.Ring == r && s.End >= 0 && s.End < 2) ends[s.End] = &s;
            for (const auto& q : mMap.RingGaps) if (q.Ring == r) gaps.push_back(&q);
            std::sort(gaps.begin(), gaps.end(), [](const EaglesAscent::RingGap* a, const EaglesAscent::RingGap* b) { return a->Along < b->Along; });
        }
        // riding: W, and A or D toward the way 9 m ahead of it (outBy: so many m to its right; the way's middle is held to
        // unless off its way on purpose)
        const auto ride = [&](bool forward, float outBy, bool held)
        {
            const float m = kit.HorseAlong(kind);
            float yaw = 0; XMFLOAT3 ahead = at(m + (forward ? 9.f : -9.f), yaw);
            ahead.x += std::cos(yaw) * outBy; ahead.z -= std::sin(yaw) * outBy;
            const float want = std::atan2(ahead.x - p.Position.x, ahead.z - p.Position.z);
            float off = want - p.Yaw;
            while (off > XM_PI) off -= XM_2PI;
            while (off < -XM_PI) off += XM_2PI;
            session.ScriptedMove = 'W'; session.ScriptedSteer = off > .04f ? 1 : off < -.04f ? -1 : 0;
            session.ScriptedFast = false; session.ScriptedSlow = false;
            if (held && kit.RiddenHorse() == kind && p.IsGrounded) mRideAside = (std::max)(mRideAside, std::abs(kit.HorseAside(kind)));
        };
        const auto stop = [&] { session.ScriptedMove = 0; session.ScriptedSteer = 0; };
        // her place by a stable: behind its horse on its way, on the way's top there (2026-11-28: the way climbs beside
        // the stables, and put at its horse's height she was 0.9 m in it by the frost ring's first, fell through to the
        // rock 2.4 m under and was out of its reach)
        const auto putBy = [&](const EaglesAscent::RingStable& st)
        {
            XMFLOAT3 spot{st.Wait.x - std::sin(st.Heading) * 2.6f, st.Wait.y, st.Wait.z - std::cos(st.Heading) * 2.6f};
            const auto top = QueryDoorwaysRuntimeSceneWalkableGroundInHeightRange(*world.RuntimeScene, spot.x, spot.z, spot.y - 3.f, spot.y + 3.f);
            if (top.Hit) spot.y = top.GroundY;
            Put(host, spot, st.Heading);
        };
        // where she and it are, for a failure's line
        const auto where = [&]
        {
            const XMFLOAT3 its = kit.HorseAt(kind);
            return "_her_y_" + std::to_string(p.Position.y) + (p.IsGrounded ? "_grounded" : "_in_the_air") + "_its_y_" + std::to_string(its.y) +
                   "_apart_" + std::to_string(std::hypot(its.x - p.Position.x, its.z - p.Position.z));
        };
        switch (mRideStep)
        {
        case AtRing:
            if (r >= RingHorseCount || !line)
            {   // the end
                stop();
                std::ofstream out(table, std::ios::app);
                out << "jars_broken\t" << mRideJars << "\nleapt\t" << mRideLeapt << '\n' << (mRideBad == 0 ? "RIDE_PASS" : "RIDE_FAIL") << "\tbad=" << mRideBad << '\t' << mRideWhy << '\n';
                out.close();
                Evidence(world, mRideBad == 0 ? "RIDE_PASS" : "RIDE_FAIL"); mRideTest = false; PostQuitMessage(mRideBad == 0 ? 0 : 2);
                return;
            }
            if (!ends[0] || !ends[1]) { fail("ring" + std::to_string(r + 1) + "_no_stables"); ++mRideRing; go(AtRing); return; }
            if (kit.HorseHome(kind) == -2) { fail("ring" + std::to_string(r + 1) + "_no_horse"); ++mRideRing; go(AtRing); return; }
            if (mRideClock < .2f) return;
            {   // beside its horse at its first stable: behind it on the way
                putBy(*ends[0]);
                mRideAside = 0; mRideRingJars = 0; mRideGap = 0; mRideRefused = false;
                if (kit.HorseHome(kind) != 0) fail("ring" + std::to_string(r + 1) + "_not_at_its_first_stable_" + std::to_string(kit.HorseHome(kind)));
                go(AtTake);
            }
            return;
        case AtTake:
            stop();
            if (mRideOnce == 0)
            {   // by its horse, 2.6 m behind it: G's prompt says she may ride it; then G
                if (mRideClock < 1.5f || rideShot("ring" + std::to_string(r + 1) + "_1_by_its_horse")) return;
                promptIs(L"RIDE THE " + horse, "by_its_horse");
                kit.RideKey(); mRideOnce = 1; mRideClock = 0;
                return;
            }
            if (mRideClock >= 1.5f)
            {
                if (kit.RiddenHorse() != kind) { fail("ring" + std::to_string(r + 1) + "_not_taken" + where()); ++mRideRing; go(AtRing); return; }
                note("taken"); mRideFrom = kit.HorseAlong(kind); go(AtWarm);
            }
            return;
        case AtWarm:
        {   // along its way: first onto it from its stable's yard (its horse waits there since 2026-11-28, 10 m from the
            // way's middle: how far it strays is counted from when it is on its way, within 1.5 m of its middle); then off
            // its way (2026-11-28, the owner: "let us move out of path"), RingHalf + 2.9 m to the side (past its edge), on the
            // longest run where the way's side is open (ground stepping out to there, at most 0.6 m up or 1.5 m down at each
            // step, and no rail of a walk or wall across a ray at the horse's knees or its chest: on the frost ring it rode
            // into a walk's rail), looked at every 3 m from 50 m to 60 m short of its first gap (or 900 m): of 30 m at least,
            // off it for all but its last 12 m, 48 m at most (the fire and frost rings' first 500 m are mostly walks, drops
            // and gorges, the frost ring's side open 30 m at most before its first gap); back to its middle after, held to it
            // 20 m on
            const float m = kit.HorseAlong(kind) - mRideFrom;
            if (mRideOnce == 0)
            {
                mRideOnce = 1; mRideSide = 0; mRideOff = 0; mRideOffAt = 50.f; mRideJoined = false;
                const auto open = [&](float s, float side)
                {
                    float yaw = 0; const XMFLOAT3 q = at(mRideFrom + s, yaw);
                    const float ox = std::cos(yaw) * side, oz = -std::sin(yaw) * side;
                    float h = q.y;
                    for (const float d : {2.f, RingHalf - 3.3f, RingHalf - .8f, RingHalf + .9f, RingHalf + 1.9f, RingHalf + 2.9f})
                    {
                        const auto g = QueryDoorwaysRuntimeSceneWalkableGroundInHeightRange(*world.RuntimeScene, q.x + ox * d, q.z + oz * d, h - 1.5f, h + .6f);
                        if (!g.Hit) return false;
                        h = g.GroundY;
                    }
                    for (const float up : {.6f, 1.2f})
                    {
                        DoorwaysRuntimeCameraObstructionResult hit{};
                        const float d = RingHalf + 2.9f;
                        if (QueryDoorwaysRuntimeSceneCameraObstruction(*world.RuntimeScene, XMFLOAT3{q.x, q.y + up, q.z}, XMFLOAT3{q.x + ox * d, h + up, q.z + oz * d}, .05f, 0.f, hit))
                            return false;
                    }
                    return true;
                };
                float until = 900.f;
                if (!gaps.empty()) until = (std::min)(until, gaps.front()->Along - .5f * gaps.front()->Width - mRideFrom - 60.f);
                std::vector<char> right, left;   // (every 3 m from 50 m)
                for (float s = 50.f; s <= until; s += 3.f) { right.push_back(open(s, 1.f) ? 1 : 0); left.push_back(open(s, -1.f) ? 1 : 0); }
                size_t longest = 0;
                for (const float side : {1.f, -1.f})
                {
                    const std::vector<char>& o = side > 0 ? right : left;
                    size_t run = 0;
                    for (size_t i = 0; i < o.size(); ++i)
                    {
                        run = o[i] ? run + 1 : 0;
                        if (run > longest) { longest = run; mRideSide = side; mRideOffAt = 50.f + 3.f * static_cast<float>(i + 1 - run); }
                    }
                }
                mRideOffFor = (std::min)(48.f, 3.f * static_cast<float>(longest) - 15.f);
                if (longest < 11) mRideSide = 0;
            }
            const float offAt = mRideOffAt, offFor = mRideOffFor, upTo = offAt + offFor + 40.f;
            const bool off = mRideSide != 0 && m > offAt && m < offAt + offFor;
            if (!mRideJoined && kit.RiddenHorse() == kind && p.IsGrounded && std::abs(kit.HorseAside(kind)) < 1.5f) mRideJoined = true;
            ride(true, off ? (RingHalf + 2.9f) * mRideSide : 0.f, mRideJoined && (m < offAt - 5.f || m > offAt + offFor + 20.f));
            if (off && p.IsGrounded) mRideOff = (std::max)(mRideOff, kit.HorseAside(kind) * mRideSide);
            if (!mRideJoined && m > 45.f)
            {
                fail("ring" + std::to_string(r + 1) + "_never_on_its_way_aside_" + std::to_string(kit.HorseAside(kind)) + where());
                go(AtGap);
            }
            else if (m > upTo)
            {
                note("rode_" + std::to_string(static_cast<int>(upTo)) + "_m_aside_" + std::to_string(mRideAside) +
                     (mRideSide != 0 ? "_off_its_way_" + std::to_string(mRideOff) + "_m_from_" + std::to_string(static_cast<int>(offAt)) + "_m_for_" +
                                           std::to_string(static_cast<int>(offFor)) + "_m"
                                     : std::string("_no_open_side_of_30_m_before_its_first_gap")));
                if (mRideSide != 0 && mRideOff < RingHalf + .9f) fail("ring" + std::to_string(r + 1) + "_held_to_its_way_" + std::to_string(mRideOff));
                go(AtGap);
            }
            else if (mRideClock > 40.f + (std::max)(0.f, upTo - 150.f) / 4.f)
            {
                fail("ring" + std::to_string(r + 1) + "_warm_stuck_at_" + std::to_string(kit.HorseAlong(kind)) + "_aside_" + std::to_string(kit.HorseAside(kind)) + where());
                go(AtGap);
            }
            return;
        }
        case AtGap:
            stop();
            if (kit.RiddenHorse() != kind) { fail("ring" + std::to_string(r + 1) + "_not_ridden_before_gap_" + std::to_string(mRideGap)); go(AtEnd); return; }
            if (mRideGap >= static_cast<int>(gaps.size())) { go(AtEnd); return; }
            if (mRideClock < .3f) return;
            {
                float yaw = 0; const XMFLOAT3 q = at(gaps[static_cast<size_t>(mRideGap)]->Along - .5f * gaps[static_cast<size_t>(mRideGap)]->Width - 45.f, yaw);
                kit.PutRingHorse(world, kind, q, yaw);
                mRideBest = 0; go(AtGapRide);
            }
            return;
        case AtGapRide:
        {
            const auto& gap = *gaps[static_cast<size_t>(mRideGap)];
            const float m = kit.HorseAlong(kind), nearEdge = gap.Along - .5f * gap.Width, farEdge = gap.Along + .5f * gap.Width;
            // (at its second gap: ridden at without Space, it goes over its brink and falls into it: 2026-11-29, the owner:
            // "it should fall if where crossed the edges"; it stopped there before)
            const bool without = mRideGap == 1 && !mRideRefused;
            const std::string name = "ring" + std::to_string(r + 1) + "_gap" + std::to_string(mRideGap) + "_" + gap.Kind;
            if (mRideClock < .4f) { stop(); return; }
            ride(true, 0.f, true);
            if (kit.RiddenHorse() != kind) { fail(name + "_not_ridden" + where()); mRideGap = static_cast<int>(gaps.size()); go(AtEnd); return; }
            if (without)
            {
                mRideBest = (std::max)(mRideBest, m);
                if (m > nearEdge && p.Position.y < gap.P.y - 6.f)
                {   // down in it: there she gets down, leaves it, and comes back to it (AtLeave), and the next gap from where
                    // she is put
                    note(name + "_rode_over_its_brink_without_a_leap_and_fell_" + std::to_string(gap.P.y - p.Position.y) + "_m");
                    mRideRefused = true; go(AtLeave); return;
                }
                mRideStill = kit.HorseSpeed(kind) < .2f && m > nearEdge - 6.f ? mRideStill + dt : 0.f;
                if (mRideStill > 1.f) { fail(name + "_stopped_at_its_brink_" + std::to_string(nearEdge - m)); mRideRefused = true; ++mRideGap; go(AtGap); return; }
                if (mRideClock > 25.f) { fail(name + "_never_reached"); mRideRefused = true; ++mRideGap; go(AtGap); }
                return;
            }
            if (m > nearEdge && m < farEdge && p.Position.y < gap.P.y - 6.f)
            {   // short: into the gap (no throw since 2026-11-28: she rides on down there); the next from where she is put
                fail(name + "_fell_into_it_" + std::to_string(mRideBest - nearEdge) + "_m_past_its_brink" +
                     (mRideJumped ? "_asked_" + std::to_string(mRideAskFrom) + "_off_" + std::to_string(mRideLeapFrom) + "_m_before_it" : std::string()));
                ++mRideGap; go(AtGap); return;
            }
            // its leap asked 5 to 6 m before the brink: on its ring it is taken at the brink (2026-11-28: taken where asked, from
            // 6 m before it the canter's leap, 8.8 to 10 m on the level, fell short of some far sides); where it left the
            // ground and where it came down
            if (!mRideJumped && m > nearEdge - 6.f && m < nearEdge - 5.f && p.IsGrounded)
            {
                session.ScriptedJump = true; mRideJumped = true; mRideAskFrom = nearEdge - m; mRideLeapAt = -1; mRideLand = -1e9f;
            }
            if (mRideJumped && mRideLeapAt < 0 && !p.IsGrounded) { mRideLeapAt = mRideClock; mRideLeapFrom = nearEdge - m; }
            if (mRideLeapAt >= 0 && mRideLand < -1e8f && p.IsGrounded && mRideClock > mRideLeapAt + .15f) mRideLand = m - farEdge;
            mRideBest = (std::max)(mRideBest, m);
            if (m > farEdge + 4.f && p.IsGrounded)
            {
                note(name + "_leapt_" + std::to_string(gap.Width) + "_m_asked_" + std::to_string(mRideAskFrom) + "_m_before_it_off_" +
                     std::to_string(mRideLeapFrom) + "_m_before_down_" + std::to_string(mRideLand) + "_m_past_it");
                ++mRideLeapt; ++mRideGap; go(AtGap); return;
            }
            if (mRideClock > 25.f) { fail(name + "_not_crossed_best_" + std::to_string(mRideBest - farEdge)); ++mRideGap; go(AtGap); }
            return;
        }
        case AtLeave:
        {   // left out on its ring it waits there (2026-11-28, the owner: "do not dissappear horse before she reaches other side
            // of ring or death"): down from it where it fell (in its second gap); she put 160 m back along the way (once, it went back to its stable
            // when she was 150 m from it); 3 s; it is where she left it; she put by it and on it again
            stop();
            const XMFLOAT3 its = kit.HorseAt(kind);
            const std::string name = "ring" + std::to_string(r + 1) + "_gap" + std::to_string(mRideGap);
            if (mRideOnce == 0 && mRideClock > .5f) { promptIs(L"", "on_it_at_a_gap"); kit.RideKey(); mRideOnce = 1; mRideClock = 0; return; }
            if (mRideOnce == 1)
            {   // (G in its fall, 6 m into it: it cannot carry her, and she is off it at once, in the air; it falls on alone and
                // waits where it comes down, or, fallen over 40 m, as down a cliff beside the frost ring's second gap, goes back
                // to its stable. Before 2026-11-29 G reined it in, WHOA, and there she stayed on it as it fell)
                if (kit.RiddenHorse() == kind)
                {
                    if (mRideClock > 8.f) { fail(name + "_would_not_get_down"); go(AtGap); }
                    return;
                }
                if (mRideClock < 3.f) return;   // (its fall alone is over in 2.1 s at the most: 40 m from where it left the ground)
                mRideHomeDown = kit.HorseHome(kind);
                note(name + "_off_it_in_its_fall_" + (mRideHomeDown >= 0 ? "it_fell_far_and_went_back_to_its_stable_" + std::to_string(mRideHomeDown)
                                                                          : "it_came_down_" + std::to_string(gaps[static_cast<size_t>(mRideGap)]->P.y - its.y) + "_m_under_its_way"));
                mRideLeftAt = its;
                float yaw = 0; const XMFLOAT3 q = at(kit.HorseAlong(kind) - 160.f, yaw);
                Put(host, q, yaw); mRideOnce = 2; mRideClock = 0; return;
            }
            if (mRideOnce == 2 && mRideClock > 3.f)
            {
                const float moved = std::hypot(its.x - mRideLeftAt.x, its.z - mRideLeftAt.z);
                if (kit.HorseHome(kind) != mRideHomeDown || moved > 1.f) fail(name + "_left_out_it_went_home_" + std::to_string(kit.HorseHome(kind)) + "_moved_" + std::to_string(moved));
                else note(name + (mRideHomeDown >= 0 ? "_in_its_stable_it_waited_" : "_left_out_it_waited_") + std::to_string(std::hypot(its.x - p.Position.x, its.z - p.Position.z)) + "_m_from_her");
                promptIs(L"", "far_from_it");
                const float yaw = kit.HorseYaw(kind);
                XMFLOAT3 spot{its.x - std::sin(yaw) * 2.6f, its.y, its.z - std::cos(yaw) * 2.6f};
                const auto top = QueryDoorwaysRuntimeSceneWalkableGroundInHeightRange(*world.RuntimeScene, spot.x, spot.z, spot.y - 3.f, spot.y + 3.f);
                if (top.Hit) spot.y = top.GroundY;
                Put(host, spot, yaw); mRideOnce = 3; mRideClock = 0; return;
            }
            if (mRideOnce == 3 && mRideClock > 1.5f) { promptIs(L"RIDE THE " + horse, "by_it_left_out"); kit.RideKey(); mRideOnce = 4; mRideClock = 0; return; }
            if (mRideOnce == 4 && mRideClock > 2.f)
            {
                if (kit.RiddenHorse() != kind) { fail(name + "_not_taken_again" + where()); ++mRideRing; go(AtRing); return; }
                go(AtGap);
            }
            return;
        }
        case AtEnd:
            stop();
            if (mRideClock < .3f) return;
            if (kit.RiddenHorse() != kind)
            {   // (thrown before: taken again at the stable it went back to, once she stands by it: 2026-11-28, G the frame
                // she was put there found her still in her fall's air)
                const int home = kit.HorseHome(kind);
                if (home < 0 || mRideOnce > 1) { fail("ring" + std::to_string(r + 1) + "_cannot_end" + where()); ++mRideRing; go(AtRing); return; }
                if (mRideOnce == 0) { putBy(*ends[home]); mRideOnce = 1; mRideClock = -1.2f; return; }
                kit.RideKey(); mRideOnce = 2; mRideClock = -1.2f; return;
            }
            {
                const float last = alongOf(ends[1]->Wait);
                float yaw = 0; const XMFLOAT3 q = at(last - 60.f, yaw);
                kit.PutRingHorse(world, kind, q, yaw);
                mRideBest = 0; go(AtEndRide);
            }
            return;
        case AtEndRide:
        {
            if (mRideClock < .4f) { stop(); return; }
            ride(true, 0.f, true);
            const float m = kit.HorseAlong(kind), last = alongOf(ends[1]->Wait);
            mRideBest = (std::max)(mRideBest, m);
            mRideStill = kit.HorseSpeed(kind) < .2f ? mRideStill + dt : 0.f;
            if (m > last + 7.5f) { fail("ring" + std::to_string(r + 1) + "_rode_past_its_end_" + std::to_string(m - last)); go(AtGive); return; }
            if (mRideStill > 1.f || mRideClock > 20.f)
            {
                if (mRideBest < last - 3.f) fail("ring" + std::to_string(r + 1) + "_stopped_short_of_its_last_stable_" + std::to_string(last - mRideBest));
                else note("its_end_held_" + std::to_string(mRideBest - last) + "_m_past_the_stable");
                go(AtGive);
            }
            return;
        }
        case AtGive:
            stop();
            if (mRideOnce == 0)
            {   // on it by its last stable: G's prompt says she may leave it there; then G
                if (mRideClock < .5f || rideShot("ring" + std::to_string(r + 1) + "_2_at_its_last_stable")) return;
                promptIs(L"LEAVE THE " + horse + L" IN ITS STABLE", "at_its_last_stable");
                kit.RideKey(); mRideOnce = 1; mRideClock = 0;
                return;
            }
            if (mRideClock >= 2.5f)
            {
                if (kit.RiddenHorse() == kind) fail("ring" + std::to_string(r + 1) + "_not_given_back");
                else if (kit.HorseHome(kind) != 1) fail("ring" + std::to_string(r + 1) + "_given_back_to_" + std::to_string(kit.HorseHome(kind)));
                else note("given_back_at_its_last_stable");
                note("jars_broken_" + std::to_string(mRideRingJars) + "_aside_most_" + std::to_string(mRideAside));
                if (mRideRingJars == 0) fail("ring" + std::to_string(r + 1) + "_no_jar_broken");
                if (mRideAside > RingHalf) fail("ring" + std::to_string(r + 1) + "_strayed_" + std::to_string(mRideAside));
                ++mRideRing; go(AtRing);
            }
            return;
        default: return;
        }
    }

    void EaglesAscentGame::SoulTest(DoorwaysGameHost& host, float dt)
    {
        auto& world = host.World; auto& session = GameSession(); auto& p = world.MainPlayer; auto& kit = GetNyxaraKit();
        if (mClock < 3 || !world.RuntimeScene || !world.RuntimeScene->Loaded || mMap.Trail.empty()) return;
        host.Combat.RestorePlayerHealth(world, 10000);   // (she is kept whole)
        const auto table = std::filesystem::path(mLog).parent_path() / "soul.tsv";
        const float end = static_cast<float>(mMap.Trail.size() - 1) * EaglesAscent::TrailStep;
        const auto trailAt = [&](float along) { return mMap.Trail[static_cast<size_t>(std::clamp(along / EaglesAscent::TrailStep, 0.f, static_cast<float>(mMap.Trail.size() - 1)))]; };
        const auto flown = [&](float along) { for (const auto& f : mMap.FlyStretches) if (along > f.From - 10.f && along < f.To + 10.f) return true; return false; };
        const auto fail = [&](const char* why) { mSoulWhy += (mSoulWhy.empty() ? "" : ",") + std::string(why); };
        const auto shot = [&](const wchar_t* what)
        {
            if (mTourShots.empty() || mSoulPlace >= 3) return;
            wchar_t name[64]; swprintf_s(name, L"soul_%05d_%s", static_cast<int>(mSoulAlong), what); mTourShot = name;
        };
        enum : int { AtPlace, AtFly, AtSettle, AtCut, AtLeave, AtRun, AtWindow, AtAir, AtBack, AtStand, AtRest, AtNest, AtNext };
        const auto go = [&](int step) { mSoulStep = step; mSoulClock = 0; mSoulOnce = 0; };
        if (mSoulStep < 0)
        {
            std::ofstream(table, std::ios::trunc) << "along\tway_m\theld_s\tout_of\tapart_m\tback_s\tmiss_m\tquads\tresult\n";
            mSoulAlong = std::max(mSoulFrom, 10.f); go(AtPlace);
        }
        mSoulKeys.Q = mSoulKeys.Lmb = false;   // (each down for a frame)
        mSoulClock += dt;
        const float t = mSoulClock;
        if (mSoulStep == AtBack || mSoulStep == AtStand)
        {   // every frame of her way back and of the check after it (here: after the engine's step and the Ascent's rules,
            // before the kit's): her place, the engine's ground for her, her soul's state, the rules' holds so far
            const auto trace = std::filesystem::path(mLog).parent_path() / "soul-trace.tsv";
            if (!std::filesystem::exists(trace))
                std::ofstream(trace) << "along\tstep\tt\tx\ty\tz\tgrounded\tvy\tground_state\tground_y\ttarget_ground_y\tmissing_ground\tsoul\tinto_holds\twall_holds\tsteep_held\tland_low\tdrawn_top\n";
            char row[400];
            std::snprintf(row, sizeof row, "%.0f\t%s\t%.3f\t%.2f\t%.2f\t%.2f\t%d\t%.2f\t%d\t%.2f\t%.2f\t%d\t%d\t%d\t%d\t%d\t%.2f\t%.2f\n",
                          static_cast<double>(mSoulAlong), mSoulStep == AtBack ? "back" : "stand", static_cast<double>(t),
                          static_cast<double>(p.Position.x), static_cast<double>(p.Position.y), static_cast<double>(p.Position.z), p.IsGrounded ? 1 : 0,
                          static_cast<double>(p.VerticalVelocity), static_cast<int>(p.GroundState), static_cast<double>(p.GroundY), static_cast<double>(p.TargetGroundY),
                          p.MissingAuthoritativeGround ? 1 : 0, kit.SoulState(), mMap.IntoHolds, mMap.WallHolds, static_cast<int>(GetDoorwaysRuntimeSteepGroundStats().HeldMoves),
                          static_cast<double>(mMap.LandLow(p.Position.x, p.Position.z)), static_cast<double>(mMap.DrawnTop(p.Position.x, p.Position.z)));
            std::ofstream(trace, std::ios::app) << row;
        }
        const bool firstPlace = mSoulPlace == 0;
        const auto face = [&] { p.Yaw = mSoulYaw; world.MainCamera.Yaw = mSoulYaw; world.MainCamera.Pitch = -.12f; };
        const bool pictures = !mTourShots.empty();
        const auto picture = [&](const char* name) { std::ofstream(table, std::ios::app) << "picture\t" << name << '\n'; };   // (the window with its HUD: soul-test.ps1 takes it)
        switch (mSoulStep)
        {
        case AtPlace:
        {   // the next place: on the way, facing up it
            while (mSoulAlong <= end - 10.f && flown(mSoulAlong)) mSoulAlong += mSoulEvery;
            if (mSoulAlong > end - 10.f)
            {
                session.ScriptedMove = 0; kit.LetSoulGo();
                std::ofstream out(table, std::ios::app);
                out << "places\t" << mSoulPlace << "\nshort_ways\t" << mSoulShort << '\n' << (mSoulBad == 0 ? "SOUL_PASS" : "SOUL_FAIL") << "\tbad=" << mSoulBad << '\n';
                out.close();
                Evidence(world, mSoulBad == 0 ? "SOUL_PASS" : "SOUL_FAIL"); mSoulTest = false; PostQuitMessage(mSoulBad == 0 ? 0 : 2);
                return;
            }
            const XMFLOAT3 a = trailAt(mSoulAlong - 4.f), b = trailAt(mSoulAlong + 4.f);
            XMFLOAT3 at = trailAt(mSoulAlong); float y = at.y;
            if (Standable(*world.RuntimeScene, at, y)) at.y = y;
            mSoulYaw = std::atan2(b.x - a.x, b.z - a.z);
            kit.LetSoulGo(); kit.ResetCooldowns();
            Put(host, at, mSoulYaw);
            session.ScriptedMove = 0; mSoulKeys = {}; mSoulStart = at; mSoulWhy.clear();
            mSoulWay = mSoulApart = mSoulBack = mSoulMiss = mSoulHeld = 0; mSoulQuads = 0; mSoulOutOf.clear();
            go(firstPlace ? AtFly : AtSettle);
            return;
        }
        case AtFly:   // (the first place) in flight, Q does nothing: she is flying as the kit reads Q
            if (t >= .5f && mSoulOnce == 0) { p.TraversalMode = DoorwaysPlayerTraversalMode::Flight; p.Position.y += 2.f; mSoulKeys.Q = true; mSoulOnce = 1; }
            if (t >= 1.f)
            {
                if (kit.SoulState() != 0) fail("FLIGHT_LEFT");
                kit.LetSoulGo(); Put(host, mSoulStart, mSoulYaw); go(AtSettle);
            }
            return;
        case AtSettle:
            face();
            if (pictures && firstPlace && t >= .5f && mSoulOnce == 0) { mSoulOnce = 1; picture("soul_hud_ready"); }
            if (t >= (pictures && firstPlace ? 2.5f : 1.f) && p.IsGrounded) { mSoulKeys.Lmb = true; go(AtCut); }
            else if (t >= 4.f) { fail("NOT_GROUNDED"); go(AtNext); }
            return;
        case AtCut:   // a cut clicked as this step began (her gear's first move); 0.15 s into it, Q (the owner, 2026-11-26: "Q can
                      // be pressed anytime while fighting/combo")
            if (t >= .15f) { mSoulAt = p.Position; mSoulKeys.Q = true; go(AtLeave); }
            return;
        case AtLeave:   // Q pressed as this step began: her leaving, out of the cut; W held from 0.1 s, as its throw carries her (as
                        // the throw is over she runs: no longer held to the end of its leaving; the owner, 2026-11-26)
            face();
            session.ScriptedMove = t >= .1f ? 'W' : 0; session.ScriptedFast = true;
            if (t >= .5f && mSoulOnce == 0) { mSoulOnce = 1; shot(L"left"); if (kit.SoulState() == 0) { fail("NO_LEAVE"); go(AtNext); return; } }
            if (t >= 1.4f)
            {
                if (kit.SoulState() != 2) { fail("NOT_AWAY"); go(AtNext); return; }
                mSoulWay = kit.SoulLastWay(); mSoulHeld = kit.SoulLastHeld(); mSoulOutOf = kit.SoulLastOutOf();
                if (mSoulWay < .5f || mSoulWay > 7.5f) fail("WAY");
                else if (mSoulWay < 4.5f) ++mSoulShort;
                if (mSoulOutOf.empty()) fail("NOT_OUT_OF_CUT");
                if (mSoulHeld <= 0 || mSoulHeld > .35f) fail("HELD");
                go(AtRun);
            }
            return;
        case AtRun:   // she runs on, away from it
            face();
            session.ScriptedMove = t < 3.f ? 'W' : 0; session.ScriptedFast = true;
            mSoulQuads = std::max(mSoulQuads, kit.SoulQuads());
            if (pictures && firstPlace && t >= .4f && mSoulOnce == 0) { mSoulOnce = 1; picture("soul_hud_away"); }
            if (t >= 2.6f && mSoulOnce < 2) { mSoulOnce = 2; shot(L"away"); }
            if (t >= 3.3f)
            {
                session.ScriptedMove = 0; mSoulApart = kit.SoulApart();
                if (kit.SoulState() != 2) { fail("LOST"); go(AtNext); return; }
                if (mSoulQuads < 50) fail("NOT_DRAWN");
                if (firstPlace) go(AtWindow);
                else if (mSoulPlace == 1) go(AtAir);   // (the second place: back to it from the air)
                else { go(AtBack); mSoulKeys.Q = true; }
            }
            return;
        case AtWindow:   // (the first place) her window opened and closed, her soul away (with pictures: held open for one)
        {
            const float shut = pictures ? 3.6f : 1.6f;
            if (t >= .3f && mSoulOnce == 0) { mSoulOnce = 1; mSoulWas = p.Position; mGrowthOpen = true; }
            if (pictures && t >= .8f && mSoulOnce == 1) { mSoulOnce = 2; picture("soul_window"); }
            if (t >= shut && (mSoulOnce == 1 || mSoulOnce == 2)) { mSoulOnce = 3; mGrowthOpen = false; session.FreeCursor = false; }
            if (t >= shut + .6f)
            {
                if (kit.SoulState() != 2 || std::hypot(p.Position.x - mSoulWas.x, p.Position.y - mSoulWas.y, p.Position.z - mSoulWas.z) > .05f) fail("WINDOW");
                mSoulKeys.Q = true; go(AtBack);
            }
            return;
        }
        case AtAir:   // (the second place) away from it she takes wing (the game's take-off: 6 m up in 0.8 s); 2 m up, Q
                      // again takes her back to it from the air
            if (mSoulOnce == 0)
            {
                mSoulOnce = 1; mSoulWas = p.Position;
                session.FreeFlightEnd = false; session.FreeFlightLandSpeed = 0; session.FreeFlightTakeoff = true;
            }
            if (p.TraversalMode == DoorwaysPlayerTraversalMode::Flight && !p.IsGrounded && p.Position.y > mSoulWas.y + 2.f)
            {
                if (kit.SoulState() != 2) { fail("NOT_AWAY_IN_AIR"); go(AtNext); return; }
                mSoulKeys.Q = true; go(AtBack);
            }
            else if (t >= 5.f) { fail("NOT_IN_AIR"); go(AtNext); }
            return;
        case AtBack:   // Q pressed as this step began: her way back
            if (t >= .3f && mSoulOnce == 0) { mSoulOnce = 1; shot(L"back"); if (kit.SoulState() != 3 && kit.SoulState() != 0) { fail("NO_RECALL"); go(AtNext); return; } }
            if (t >= 1.8f)
            {
                mSoulBack = kit.SoulLastBack(); mSoulMiss = kit.SoulLastMiss();
                if (kit.SoulState() != 0) fail("NO_JOIN");
                else
                {
                    if (mSoulBack < .6f || mSoulBack > 1.3f) fail("BACK_TIME");
                    if (mSoulMiss > .15f) fail("MISS");
                }
                go(AtStand);
            }
            return;
        case AtStand:   // in it again: on her feet, where she stood
            if (t >= .1f && mSoulOnce == 0) { mSoulOnce = 1; shot(L"joined"); }
            if (t >= .8f)
            {
                if (!p.IsGrounded || p.Position.y < mSoulAt.y - 1.f || std::hypot(p.Position.x - mSoulAt.x, p.Position.z - mSoulAt.z) > 1.f)
                {   // (and where she is: how far from where she stood, how much higher, on the ground or not)
                    char why[96];
                    std::snprintf(why, sizeof why, "FELL(%.2f m off, %+.2f m, ground %d)", static_cast<double>(std::hypot(p.Position.x - mSoulAt.x, p.Position.z - mSoulAt.z)),
                                  static_cast<double>(p.Position.y - mSoulAt.y), p.IsGrounded ? 1 : 0);
                    fail(why);
                }
                if (firstPlace) { mSoulKeys.Q = true; go(AtRest); } else go(AtNext);
            }
            return;
        case AtRest:   // (the first place) Q pressed as this step began, 0.8 s after she was in it again: nothing, it rests (15 s
                       // from her return: the owner, 2026-11-26, "give it a 15second cooldown for a skill"); with pictures, its
                       // slot counting down. Then ready again (a test's) and Q: she leaves it again
            if (t >= .5f && mSoulOnce == 0)
            {
                mSoulOnce = 1; mSoulRest = kit.SoulCooldownLeft();
                std::ofstream(table, std::ios::app) << "resting\t" << mSoulRest << '\n';
                if (kit.SoulState() != 0) { fail("LEFT_RESTING"); go(AtNext); return; }
                if (mSoulRest < 11.f || mSoulRest > 15.f) fail("NOT_RESTING");
                if (pictures) picture("soul_hud_resting");
            }
            if (t >= (pictures ? 2.5f : .8f)) { kit.ResetCooldowns(); mSoulKeys.Q = true; go(AtNest); }
            return;
        case AtNest:   // (the first place) she leaves it again and is put at a nest more than 30 m off: she lets it go
            if (t >= 1.2f && mSoulOnce == 0)
            {
                mSoulOnce = 1;
                if (kit.SoulState() != 2) { fail("NOT_AWAY_2"); go(AtNext); return; }
                for (const auto& n : mMap.Nests)
                    if (std::hypot(n.P.x - p.Position.x, n.P.z - p.Position.z) > 30.f) { mMap.Visit(host, n.Station); mSoulOnce = 2; break; }
                if (mSoulOnce != 2) go(AtNext);
            }
            if (t >= 1.6f && mSoulOnce == 2) { if (kit.SoulState() != 0) fail("NEST_KEPT"); go(AtNext); }
            return;
        case AtNext:
        {
            session.ScriptedMove = 0;
            const bool bad = !mSoulWhy.empty();
            mSoulBad += bad ? 1 : 0;
            char line[260];
            std::snprintf(line, sizeof line, "%.0f\t%.2f\t%.2f\t%s\t%.1f\t%.2f\t%.3f\t%d\t%s\n", mSoulAlong, mSoulWay, mSoulHeld, mSoulOutOf.empty() ? "-" : mSoulOutOf.c_str(),
                          mSoulApart, mSoulBack, mSoulMiss, mSoulQuads, bad ? mSoulWhy.c_str() : "ok");
            std::ofstream(table, std::ios::app) << line;
            if (bad && !mTourShots.empty()) { wchar_t name[64]; swprintf_s(name, L"soul_%05d_FAIL", static_cast<int>(mSoulAlong)); mTourShot = name; }
            ++mSoulPlace; mSoulAlong += mSoulEvery; go(AtPlace);
            return;
        }
        default: return;
        }
    }

    void EaglesAscentGame::BossFilm(DoorwaysGameHost& host, float dt)
    {
        auto& world = host.World; auto& her = world.MainPlayer;
        if (mClock < 3 || !world.RuntimeScene || !world.RuntimeScene->Loaded || (mCreaturesOn && !mAroundPlaced)) return;
        const auto table = std::filesystem::path(mLog).parent_path() / "boss.tsv";
        const auto row = [&](const std::string& line) { std::ofstream(table, std::ios::app) << line << '\n'; };
        host.Combat.RestorePlayerHealth(world, 10000);   // (she is kept whole)
        int index = -1;
        for (int i = 0; i < static_cast<int>(mMap.Placements.size()); ++i) if (mMap.Placements[static_cast<size_t>(i)].Id == mBossId) index = i;
        if (index < 0) { row("BOSS_FAIL\tno_placement_" + mBossId); PostQuitMessage(2); mBossFilm = false; return; }
        const auto& pl = mMap.Placements[static_cast<size_t>(index)];
        if (mBossPhase == 0)
        {   // on the way before it, where she can stand, within its sight
            std::ofstream(table, std::ios::trunc) << "t\tx\ty\tz\tground\tfloor\tfeet_under_floor\ther_x\ther_y\ther_z\tdist\thealth\tcalm\n";
            const auto trailAt = [&](float along) { return mMap.Trail[static_cast<size_t>(std::clamp(along / EaglesAscent::TrailStep, 0.f, static_cast<float>(mMap.Trail.size() - 1)))]; };
            XMFLOAT3 at = trailAt(pl.At - 20.f);
            for (const float back : {20.f, 16.f, 24.f, 12.f, 28.f, 8.f})
            {
                const XMFLOAT3 q = trailAt(pl.At - back); float y = 0;
                if (Standable(*world.RuntimeScene, q, y) && std::hypot(q.x - pl.P.x, y - pl.P.y, q.z - pl.P.z) < 34.f) { at = {q.x, y, q.z}; break; }
            }
            Put(host, at, std::atan2(pl.P.x - at.x, pl.P.z - at.z));
            mBossPhase = 1; mBossClock = 0; mBossLog = 0; mBossShot = 0;
            return;
        }
        mBossClock += dt;
        const auto looks = mCreatures.MountainLooks();
        const Journey::MountainLook* boss = nullptr;
        for (const auto& l : looks) if (l.Group == index) boss = &l;
        mBossKeys = {};
        for (const auto& [at, key] : mBossTaps)
            if (mBossClock >= at && mBossClock < at + .1f)
                switch (key)
                {
                case 'L': mBossKeys.Lmb = true; break; case 'R': mBossKeys.Rmb = true; break; case 'F': mBossKeys.K1 = true; break;
                case 'V': mBossKeys.K2 = true; break; case 'C': mBossKeys.K3 = true; break; case 'E': mBossKeys.E = true; break;
                case 'J': mBossKeys.Space = true; break;
                default: break;
                }
        if (mBossWalk && !boss) GameSession().ScriptedMove = 0;   // (it is beaten: she stands)
        if (boss)
        {
            // the camera behind her, the boss in the picture
            const float toward = std::atan2(boss->Pos.x - her.Position.x, boss->Pos.z - her.Position.z);
            const float d = std::hypot(boss->Pos.x - her.Position.x, boss->Pos.z - her.Position.z);
            world.MainCamera.Yaw = toward;   // (and up at it, as high as it is)
            world.MainCamera.Pitch = std::clamp(std::atan2(boss->Pos.y + 2.5f - (her.Position.y + 1.6f), d + 5.f) - .05f, -.12f, .75f);
            if (mBossFight)
            {   // she goes at it when it is low, and cuts when it is close
                const bool low = boss->Pos.y - 1.3f - her.Position.y < 2.5f;
                if (low && d > 4.f && d < 16.f) { her.Position.x += std::sin(toward) * 5.f * dt; her.Position.z += std::cos(toward) * 5.f * dt; }
                if (d < 7.f) { her.Yaw = toward; if (std::fmod(mBossClock, .5f) < dt) mBossKeys.Lmb = true; }
            }
            if (mBossWalk)
            {   // on foot at it, up the way as a player goes (W by the view, which looks at it); within reach she cuts,
                // her left string for three seconds and her right for three, in turn. While a slide of the film's keys
                // carries her she is not turned and does not cut: it goes on through the creature, as a player's does
                auto& session = GameSession();
                bool sliding = false;
                for (const auto& [at, key] : mBossTaps) sliding = sliding || (key == 'F' && mBossClock >= at && mBossClock < at + 1.4f);
                session.ScriptedMove = d > 2.4f && !sliding ? 'W' : 0; session.ScriptedFast = d > 9.f;
                if (d < 3.4f && !sliding)
                {
                    her.Yaw = toward;
                    if (std::fmod(mBossClock, .4f) < dt) (std::fmod(mBossClock, 6.f) < 3.f ? mBossKeys.Lmb : mBossKeys.Rmb) = true;
                }
            }
            mBossLog += dt;
            if (mBossLog >= .1f)
            {
                mBossLog = 0;
                float floor = std::numeric_limits<float>::quiet_NaN();   // the highest walkable floor under it, from 12 m over it down
                for (float top = boss->Pos.y + 12.f; top > boss->Pos.y - 14.f; top -= 2.f)
                {
                    const auto hit = QueryDoorwaysRuntimeSceneWalkableGroundInHeightRange(*world.RuntimeScene, boss->Pos.x, boss->Pos.z, top - 2.f, top);
                    if (hit.Hit) { floor = hit.GroundY; break; }
                }
                char line[300];
                std::snprintf(line, sizeof line, "%.1f\t%.2f\t%.2f\t%.2f\t%.2f\t%.2f\t%.2f\t%.2f\t%.2f\t%.2f\t%.1f\t%.2f\t%d", mBossClock, boss->Pos.x, boss->Pos.y, boss->Pos.z, boss->Ground,
                              floor, std::isnan(floor) ? 0.f : floor - (boss->Pos.y - 1.3f), her.Position.x, her.Position.y, her.Position.z, d, boss->Health, boss->Calm);
                row(line);
            }
        }
        mBossShot += dt;
        if (mBossShot >= mBossEvery && !mTourShots.empty())
        {
            mBossShot = 0;
            wchar_t name[48]; swprintf_s(name, L"boss_%03d", mBossShots++);
            mTourShot = name;
        }
        if (mBossClock > mBossFor)
        {
            row("BOSS_DONE");
            Evidence(world, "BOSS_DONE");
            mBossFilm = false; PostQuitMessage(0);
        }
    }

    void EaglesAscentGame::Tour(DoorwaysGameHost& host, float dt)
    {
        auto& world = host.World; const auto& her = world.MainPlayer.Position;
        if (mClock < 3) return;
        const auto table = std::filesystem::path(mLog).parent_path() / "tour.tsv";
        const auto row = [&](const std::string& line) { std::ofstream(table, std::ios::app) << line << '\n'; };
        const auto bad = [&](const std::string& why) { ++mTourBad; mTourNote += (mTourNote.empty() ? "" : ",") + why; };
        const auto finish = [&]()
        {
            row(std::string(mTourBad == 0 ? "CREATURES_PASS" : "CREATURES_FAIL") + "\tbad=" + std::to_string(mTourBad));
            Evidence(world, mTourBad == 0 ? "CREATURES_PASS" : "CREATURES_FAIL");
            mTour = false; PostQuitMessage(mTourBad == 0 ? 0 : 2);
        };
        mTourDamage += static_cast<float>(host.Combat.RestorePlayerHealth(world, 10000));   // she is kept whole: what they took is counted
        mTourClock += dt; mTourFinClock += dt;

        if (mTourAt < 0)
        {   // the stops: every placement, by where it is along the way (a cave's: where its mouth is nearest the way)
            std::ofstream(table, std::ios::trunc) << "stop\tid\tkinds\talong\twoke\tground_off_m\troused\tclosed_m\tdamage\ther_dy\tbeaten\tnote\n";
            for (int i = 0; i < static_cast<int>(mMap.Placements.size()); ++i)
            {
                const auto& pl = mMap.Placements[static_cast<size_t>(i)];
                float best = 1e30f, along = 0;
                for (size_t t = 0; t < mMap.Trail.size(); ++t)
                {
                    const float dx = mMap.Trail[t].x - pl.P.x, dy = mMap.Trail[t].y - pl.P.y, dz = mMap.Trail[t].z - pl.P.z, d = dx * dx + dy * dy + dz * dz;
                    if (d < best) { best = d; along = static_cast<float>(t) * EaglesAscent::TrailStep; }
                }
                mTourStops.push_back({i, pl.Cave < 0 ? pl.At : along});
            }
            std::stable_sort(mTourStops.begin(), mTourStops.end(), [](const TourStop& a, const TourStop& b) { return a.Along < b.Along; });
            mTourAt = 0; mTourPhase = 0; mTourClock = 0;
        }

        if (mTourAt < static_cast<int>(mTourStops.size()))
        {   // a stop: put her before it, watch, strike, check
            const int index = mTourStops[static_cast<size_t>(mTourAt)].Placement;
            const auto& pl = mMap.Placements[static_cast<size_t>(index)];
            const auto looks = mCreatures.MountainLooks();
            std::vector<const Journey::MountainLook*> mine;
            for (const auto& l : looks) if (l.Group == index && !l.Dying) mine.push_back(&l);
            const auto closest = [&]()
            {
                float d = 1e30f;
                for (const auto* l : mine) d = std::min(d, std::hypot(l->Pos.x - her.x, l->Pos.z - her.z));
                return d;
            };
            if (mTourPhase == 0)
            {   // where she stands: on the way (a cave's line) this far before it, facing it
                mTourNote.clear();
                mTourHad = mGrowth.Souls;
                XMFLOAT3 at{};
                const float back = pl.Boss ? 24.f : pl.Cave >= 0 ? 9.f : 14.f;
                if (pl.Cave < 0 && pl.Spur.empty())
                {   // the first point back along the way, from `back`, where she can stand (not over a stretch only wings
                    // cross: tour 2 put her in the air before way-1800 and way-2800, and she fell 56 and 77 m)
                    const auto trailAt = [&](float along) { return mMap.Trail[static_cast<size_t>(std::clamp(along / EaglesAscent::TrailStep, 0.f, static_cast<float>(mMap.Trail.size() - 1)))]; };
                    // and within sight of it (tour 3: before way-5100 the way climbs a cliff on wings; 26 m back she
                    // stood at its foot, 36 m off and 31 m below, out of its sight): if need be past it, coming down
                    at = trailAt(pl.At - back);
                    bool stood = false;
                    const float reach = pl.Boss ? 34.f : 24.f;
                    for (const float more : {0.f, -4.f, 4.f, -8.f, 8.f, 12.f, -2.f * back + 4.f, -2.f * back})
                    {
                        const XMFLOAT3 p = trailAt(pl.At - back - more);
                        float y = 0;
                        if (!world.RuntimeScene || !Standable(*world.RuntimeScene, p, y)) continue;
                        if (std::hypot(p.x - pl.P.x, y - pl.P.y, p.z - pl.P.z) > reach) continue;
                        at = {p.x, y, p.z}; stood = true; break;
                    }
                    if (!stood) bad("no_place_to_stand");
                }
                else if (pl.Cave < 0)
                {   // a group around the way: on its line out from the way (PlaceAround), `back` before its place
                    const float want = std::max(0.f, pl.SpurAt - back);
                    float along = 0;
                    at = pl.Spur[0];
                    for (size_t i = 1; i < pl.Spur.size(); ++i)
                    {
                        const XMFLOAT3 a = pl.Spur[i - 1], b = pl.Spur[i];
                        const float step = std::sqrt((b.x - a.x) * (b.x - a.x) + (b.y - a.y) * (b.y - a.y) + (b.z - a.z) * (b.z - a.z));
                        if (along + step >= want && step > 1e-3f)
                        {
                            const float u = (want - along) / step;
                            at = {a.x + (b.x - a.x) * u, a.y + (b.y - a.y) * u, a.z + (b.z - a.z) * u};
                            break;
                        }
                        along += step;
                    }
                }
                else
                {
                    const auto& line = mMap.Caves()[static_cast<size_t>(pl.Cave)].Line;
                    float along = 0, want = std::max(0.f, pl.At - back);
                    at = {line[0].X, line[0].Y, line[0].Z};
                    for (size_t i = 1; i < line.size(); ++i)
                    {
                        const float step = std::sqrt((line[i].X - line[i - 1].X) * (line[i].X - line[i - 1].X) + (line[i].Y - line[i - 1].Y) * (line[i].Y - line[i - 1].Y) +
                                                     (line[i].Z - line[i - 1].Z) * (line[i].Z - line[i - 1].Z));
                        if (along + step >= want && step > 1e-3f)
                        {
                            const float t = (want - along) / step;
                            at = {line[i - 1].X + (line[i].X - line[i - 1].X) * t, line[i - 1].Y + (line[i].Y - line[i - 1].Y) * t, line[i - 1].Z + (line[i].Z - line[i - 1].Z) * t};
                            break;
                        }
                        along += step;
                    }
                }
                mCreatures.MountainHome(index);   // (awake since an earlier stop and walking its stretch: at its place, as it woke)
                Put(host, at, std::atan2(pl.P.x - at.x, pl.P.z - at.z)); mTourStand = at;
                mTourPhase = 1; mTourClock = 0; mTourDamage = 0; mTourWoke = 0; mTourFirst = 0; mTourOff = -1;
                return;
            }
            if (mTourPhase == 1 && mTourOff < 0 && !mine.empty())
            {   // the frame it wakes: it stands on its ground (later it may already be on its way down the stairs to her)
                mTourOff = 0;
                for (const auto* l : mine) mTourOff = std::max(mTourOff, std::abs(l->Ground - l->Home.y));
            }
            if (mTourPhase == 1 && mTourClock > .8f)
            {   // it woke, and it stood on its ground
                mTourWoke = static_cast<int>(mine.size());
                mTourOff = std::max(mTourOff, 0.f);
                if (mine.empty()) bad("never_woke");
                if (mTourOff > 2.5f) bad("off_its_ground");
                mTourFirst = closest();
                mTourPhase = 2;
            }
            else if (mTourPhase == 2 && mTourClock > 2.2f)
            {   // a picture of it, as it has seen her
                if (!mTourShots.empty())
                {
                    wchar_t name[96]; swprintf_s(name, L"%03d_%S", mTourAt, pl.Id.c_str());
                    mTourShot = name;
                }
                mTourPhase = 3;
            }
            else if (mTourPhase == 3 && mTourClock > 2.6f)
            {   // it has seen her: none of it waits any more
                mTourCalm = 0;
                for (const auto* l : mine) if (l->Calm > 0) ++mTourCalm;
                if (mTourCalm > 0) bad("never_roused");
                mTourPhase = 4;
            }
            else if (mTourPhase == 4 && mTourClock > 5.f)
            {   // it came at her (those that shoot, to their distance); then it falls
                const float closed = mTourFirst - closest();
                const bool keeps = pl.Kinds.size() == 1 && (pl.Kinds[0] == "ali" || pl.Kinds[0] == "kudiani");
                if (!mine.empty() && closed < 2.5f && closest() > (keeps ? 10.5f : 5.f) && mTourDamage <= 0) bad("never_came");
                std::ostringstream line; line << std::fixed << std::setprecision(1);
                line << mTourAt << '\t' << pl.Id << '\t';
                for (size_t k = 0; k < pl.Kinds.size(); ++k) line << (k ? "+" : "") << pl.Kinds[k];
                line << '\t' << mTourStops[static_cast<size_t>(mTourAt)].Along << '\t' << mTourWoke << '\t' << mTourOff << '\t'
                     << (mTourWoke - mTourCalm) << '\t' << closed << '\t' << mTourDamage << '\t' << her.y - mTourStand.y << '\t';
                if (her.y - mTourStand.y < -3) bad("she_fell");
                mTourRow = line.str();
                if (mTourFinish) { mTourPhase = 10; return; }   // (her finishing kill of each: below)
                mCreatures.MountainStrike(index);
                mTourPhase = 5;
            }
            else if (mTourPhase == 5 && mTourClock > 6.2f)
            {   // beaten for good
                int beaten = 0, wanted = 0;
                const auto& done = mCreatures.MountainBeaten();
                for (const auto& c : mCreatureList)
                    if (c.Group == index) { ++wanted; if (std::find(done.begin(), done.end(), c.Id) != done.end()) ++beaten; }
                if (beaten != wanted) bad("not_beaten");
                if (mGrowth.Souls != mTourHad) bad("souls_from_creatures_" + std::to_string(mGrowth.Souls - mTourHad));   // (since 0.5.5 they leave her none)
                row(mTourRow + std::to_string(beaten) + "/" + std::to_string(wanted) + '\t' + mTourNote);
                ++mTourAt; mTourPhase = 0; mTourClock = 0;
            }
            else if (mTourPhase == 10)
            {   // the finishers' tour: the next creature of it she may finish; she is put 2.5 m before its edge where she can
                // stand (from the side she is on first), facing it
                auto& kit = GetNyxaraKit();
                auto& enemies = kit.Enemies();
                const Journey::MountainLook* next = nullptr;
                for (const auto* l : mine)
                {
                    if (l->Slot < 0 || l->Slot >= static_cast<int>(enemies.size())) continue;
                    const auto& e = enemies[static_cast<size_t>(l->Slot)];
                    if (e.Finishable && e.Alive && e.Doom <= 0) { next = l; break; }
                }
                if (!next)
                {   // none left of it she may finish (a boss): the rest struck down, as in the creatures' tour
                    mCreatures.MountainStrike(index);
                    mTourPhase = 5; mTourClock = 5.6f;
                    return;
                }
                const XMFLOAT3 feet{next->Pos.x, next->Ground, next->Pos.z};
                const float from = std::atan2(her.x - feet.x, her.z - feet.z);
                bool put = false;
                for (const float turn : {0.f, .7f, -.7f, 1.4f, -1.4f, 2.1f, -2.1f, 3.1416f})
                {
                    const float edge = enemies[static_cast<size_t>(next->Slot)].Radius;   // (from its edge: a boss is wide)
                    for (const float d : {edge + 2.5f, edge + 1.9f, edge + 3.1f})
                    {
                        const XMFLOAT3 at{feet.x + d * std::sin(from + turn), feet.y, feet.z + d * std::cos(from + turn)};
                        float y = 0;
                        if (!world.RuntimeScene || !Standable(*world.RuntimeScene, at, y) || std::abs(y - feet.y) > 1.2f) continue;
                        // (and not in a wall: she could never walk there, and from there every way of hers seems blocked)
                        if (FindDoorwaysRuntimeSceneBlockingProxyForPlayer(*world.RuntimeScene, {at.x, y, at.z}, world.MainPlayer.CollisionRadius,
                                                                           world.MainPlayer.CollisionHeight)) continue;
                        Put(host, {at.x, y, at.z}, std::atan2(feet.x - at.x, feet.z - at.z));
                        mTourVictimY = y; put = true; break;
                    }
                    if (put) break;
                }
                mTourVictim = next->Slot; mTourVictimId = next->Id; mTourVictimKind = next->Kind;
                mTourKind = 0; mTourFinClock = 0; mTourFinStart = 0; mTourFinAir = 0; mTourFinShot = false;
                if (!put)
                {   // nowhere before it to stand: it is struck down
                    row("finish\t" + std::to_string(mTourAt) + '\t' + next->Id + "\tkind=" + std::to_string(next->Kind) + "\tno_place");
                    auto& e = enemies[static_cast<size_t>(next->Slot)]; e.Health = 0; e.Alive = false;
                    ++mTourFinNoPlace; mTourPhase = 13;
                    return;
                }
                mTourPhase = 11;
            }
            else if (mTourPhase == 11 && mTourFinClock > .35f)
            {   // she stands: it is doomed, as a blow of hers that would kill it dooms it (one that would not, out of her
                // reach or over her head, as a spirit riding the air: struck down, and counted apart)
                auto& kit = GetNyxaraKit();
                if (kit.CanDoom(mTourVictim))
                {
                    kit.Doom(mTourVictim);
                    mTourPhase = 12; mTourFinClock = 0;
                }
                else
                {
                    auto& e = kit.Enemies()[static_cast<size_t>(mTourVictim)];
                    std::ostringstream line; line << std::fixed << std::setprecision(2);
                    line << "finish\t" << mTourAt << '\t' << mTourVictimId << "\tkind=" << mTourVictimKind << "\tout_of_reach\tgap="
                         << std::hypot(e.Pos.x - her.x, e.Pos.z - her.z) - e.Radius << "\tits_dy=" << e.Pos.y - 1.3f + e.Lift - her.y;
                    row(line.str());
                    e.Health = 0; e.Alive = false; ++mTourFinOut;
                    mTourPhase = 13; mTourFinClock = 0;
                }
            }
            else if (mTourPhase == 12)
            {   // her finisher: which; a picture of it as it kills; she must stay on her ground (not over an edge)
                auto& kit = GetNyxaraKit();
                auto& e = kit.Enemies()[static_cast<size_t>(mTourVictim)];
                const int now = kit.Finishing();
                if (now && !mTourKind) { mTourKind = now; mTourFinStart = mTourFinClock; }
                const float into = mTourFinClock - mTourFinStart;
                if (mTourKind && !world.MainPlayer.IsGrounded) mTourFinAir += dt;
                constexpr float ShotAt[11] = {0, 1.f, 1.2f, 1.6f, .75f, 1.35f, 1.1f, 1.6f, 1.55f, 1.45f, .55f};   // (the cross past it; the plunge's blades in; the slide's blow; the others' kills)
                if (mTourKind && !mTourFinShot && into >= ShotAt[mTourKind] && !mTourShots.empty())
                {
                    wchar_t name[128]; swprintf_s(name, L"%03d_%S_f%d_%S", mTourAt, pl.Id.c_str(), mTourKind, mTourVictimId.c_str());
                    mTourShot = name; mTourFinShot = true;
                }
                const bool over = mTourKind && !now, none = !mTourKind && mTourFinClock > 1.2f, stuck = mTourKind && now && into > 4.5f;
                if (over || none || stuck)
                {
                    std::ostringstream line; line << std::fixed << std::setprecision(2);
                    line << "finish\t" << mTourAt << '\t' << mTourVictimId << "\tkind=" << mTourVictimKind << "\tfinisher=" << mTourKind
                         << "\ther_dy=" << her.y - mTourVictimY << "\tair=" << mTourFinAir;
                    if (none)
                    {   // (how far it was from her, how much higher, whether it was doomed; then it is struck down)
                        const XMFLOAT3 its{e.Pos.x, e.Pos.y - 1.3f + e.Lift, e.Pos.z};
                        line << "\tno_room\tgap=" << std::hypot(its.x - her.x, its.z - her.z) - e.Radius << "\tits_dy=" << its.y - her.y
                             << "\tdoomed=" << (e.Doom > 0 ? 1 : 0) << "\tgrounded=" << (world.MainPlayer.IsGrounded ? 1 : 0);
                        ++mTourFinNoRoom; e.Health = 0; e.Alive = false;
                    }
                    else ++mTourFinPlayed[mTourKind];
                    if (stuck) { line << "\tSTUCK"; bad("finisher_stuck"); }
                    if (mTourFinAir > .3f) { line << "\tFELL"; bad("finisher_fell"); ++mTourFinFell; }
                    row(line.str());
                    mTourPhase = 13; mTourFinClock = 0;
                }
            }
            else if (mTourPhase == 13 && mTourFinClock > .7f) mTourPhase = 10;
            return;
        }
        if (mTourFinish)
        {   // the finishers' tour ends with the stops (the nests and the save are the creatures' tour's)
            row("finishers\twheel=" + std::to_string(mTourFinPlayed[5]) + "\tbreaker=" + std::to_string(mTourFinPlayed[6]) + "\tflurry=" +
                std::to_string(mTourFinPlayed[8]) + "\theadsman=" + std::to_string(mTourFinPlayed[9]) + "\tothers=" +
                std::to_string(mTourFinPlayed[1] + mTourFinPlayed[2] + mTourFinPlayed[3] + mTourFinPlayed[4] + mTourFinPlayed[7] + mTourFinPlayed[10]) + "\tno_room=" + std::to_string(mTourFinNoRoom) + "\tno_place=" + std::to_string(mTourFinNoPlace) +
                "\tfell=" + std::to_string(mTourFinFell) + "\tout=" + std::to_string(mTourFinOut));
            finish();
            return;
        }

        const int nests = static_cast<int>(mMap.Nests.size());
        if (mTourAt < static_cast<int>(mTourStops.size()) + nests)
        {   // every Eagle Nest: she stands in it; it must become the place she wakes at, and the save must say so
            const auto& n = mMap.Nests[static_cast<size_t>(mTourAt - static_cast<int>(mTourStops.size()))];
            if (mTourPhase == 0) { Put(host, mMap.Rest(n.Station), mMap.Stations[static_cast<size_t>(n.Station)].Yaw); mTourPhase = 1; mTourClock = 0; return; }   // into the nest
            if (mTourPhase == 1 && mTourClock > 1.6f)
            {
                if (!mTourShots.empty()) { wchar_t name[64]; swprintf_s(name, L"nest_%d", n.Station); mTourShot = name; }
                if (world.RuntimeScene)
                {   // how the nest sits where it is, and the best place beside the way at its station (for the placing model):
                    // the side the land rises first (against the mountain), 4.5 to 10.5 m out, up to 6 m along
                    const auto& st = mMap.Stations[static_cast<size_t>(n.Station)];
                    const float fx = std::sin(st.Yaw), fz = std::cos(st.Yaw), rx = std::cos(st.Yaw), rz = -std::sin(st.Yaw);
                    float y = 0;
                    const float here = NestFooting(*world.RuntimeScene, n.P.x, n.P.z, n.P.y, y);
                    const float up = mMap.Land(st.P.x + rx * 15, st.P.z + rz * 15) >= mMap.Land(st.P.x - rx * 15, st.P.z - rz * 15) ? 1.f : -1.f;
                    std::ostringstream line; line << std::fixed << std::setprecision(2) << "nestspot\t" << n.Station << "\there=" << here;
                    bool found = false;
                    for (const float side : {up, -up})
                    {
                        for (const float lateral : {6.f, 7.5f, 4.5f, 9.f, 10.5f})
                        {
                            for (const float along : {0.f, 3.f, -3.f, 6.f, -6.f})
                            {
                                const float x = st.P.x + rx * side * lateral + fx * along, z = st.P.z + rz * side * lateral + fz * along;
                                const float worst = NestFooting(*world.RuntimeScene, x, z, st.P.y, y);
                                if (worst < 0) continue;
                                line << "\tlateral=" << side * lateral << "\talong=" << along << "\ty=" << y << "\tstep=" << worst << "\tx=" << x << "\tz=" << z;
                                found = true; break;
                            }
                            if (found) break;
                        }
                        if (found) break;
                    }
                    if (!found) line << "\tNONE";
                    row(line.str());
                }
                if (mMap.Checkpoint == n.Station) SaveHere(n.Station);   // (as she would with H)
                int saved = -1;
                { std::ifstream in(mSavePath); std::string word; while (in >> word) if (word == "nest") in >> saved; }
                const bool ok = mMap.Checkpoint == n.Station && saved == n.Station;
                if (!ok) ++mTourBad;
                row("nest\t" + mMap.Stations[static_cast<size_t>(n.Station)].Name + "\tcheckpoint=" + std::to_string(mMap.Checkpoint) + "\tsaved=" + std::to_string(saved) + (ok ? "" : "\tNEST_FAIL"));
                ++mTourAt; mTourPhase = 0; mTourClock = 0;
            }
            return;
        }

        // the save read back, as when the game is started again: all she beat stays beaten, and nothing of it wakes
        if (mTourPhase == 0)
        {
            const size_t before = mCreatures.MountainBeaten().size();
            LoadSave(); StartCreatures();
            const bool ok = mSavedBeaten.size() == before && mCreatures.MountainBeaten().size() == before && before > 0;
            if (!ok) ++mTourBad;
            row("reload\tbeaten=" + std::to_string(before) + "\tsaved=" + std::to_string(mSavedBeaten.size()) + "\tnest=" + std::to_string(mSavedNest) + (ok ? "" : "\tRELOAD_FAIL"));
            mTourAgain = 0; mTourPhase = 1; mTourClock = 0;
            return;
        }
        if (mTourPhase == 1)
        {   // five of the stops again
            const int stops = static_cast<int>(mTourStops.size());
            if (mTourAgain >= 5 || stops == 0) { finish(); return; }
            const auto& pl = mMap.Placements[static_cast<size_t>(mTourStops[static_cast<size_t>((mTourAgain * 17 + 3) % stops)].Placement)];
            Put(host, pl.P, pl.Yaw); mTourPhase = 2; mTourClock = 0;
            return;
        }
        if (mTourPhase == 2 && mTourClock > 1.2f)
        {
            const int awake = static_cast<int>(mCreatures.MountainLooks().size());
            if (awake > 0) ++mTourBad;
            row("again\t" + std::to_string(mTourAgain) + "\tawake=" + std::to_string(awake) + (awake > 0 ? "\tAGAIN_FAIL" : ""));
            ++mTourAgain; mTourPhase = 1;
        }
    }

    void EaglesAscentGame::GroundProbe(DoorwaysGameHost& host)
    {
        const DoorwaysRuntimeScene* scene = host.World.RuntimeScene;
        if (!scene || !scene->Loaded) { if (++mGroundWait > 600) { std::ofstream(std::filesystem::path(mLog).parent_path() / "ground.tsv") << "GROUND_FAIL\tno scene\n"; mGround = false; PostQuitMessage(2); } return; }
        float x0, z0, x1, z1; mMap.LandExtent(x0, z0, x1, z1);
        const auto t0 = std::chrono::steady_clock::now();
        std::ofstream out(std::filesystem::path(mLog).parent_path() / "ground.tsv");
        out << "x\tz\tland\tground\tresult\n";
        long long columns = 0, land = 0, held = 0, holes = 0, off = 0, caves = 0, walls = 0, rocks = 0;
        constexpr float Step = 16.f, Near = 8.f;
        PrepareDoorwaysRuntimeSceneSteepGround(*scene);
        for (float z = z0 + Step * .5f; z < z1; z += Step)
            for (float x = x0 + Step * .5f; x < x1; x += Step)
            {
                ++columns;
                const float l = mMap.Land(x, z);
                if (l < 0.5f) continue;                          // the sea, the shore's water, off the heights
                ++land;
                if (mMap.InCave({x, l, z}) || mMap.InCave({x, l - 3.f, z})) { ++caves; continue; }
                const DoorwaysGroundQueryResult g = QueryDoorwaysRuntimeSceneWalkableGroundInHeightRange(*scene, x, z, l - Near, l + Near);
                if (g.Hit) { ++held; continue; }
                // too steep to stand on (over ~58 degrees anywhere within 6 m): a wall. The engine's ground is no steeper
                // than 60 degrees; on such a face she is held by EaglesAscent::KeepOutOfRock from these same heights.
                float steep = 0;
                for (float dz = -6.f; dz <= 6.f; dz += 3.f)
                    for (float dx = -6.f; dx <= 6.f; dx += 3.f)
                    {
                        const float gx = (mMap.Land(x + dx + 1.5f, z + dz) - mMap.Land(x + dx - 1.5f, z + dz)) / 3.f;
                        const float gz = (mMap.Land(x + dx, z + dz + 1.5f) - mMap.Land(x + dx, z + dz - 1.5f)) / 3.f;
                        steep = std::max(steep, std::sqrt(gx * gx + gz * gz));
                    }
                if (steep > 1.6f) { ++walls; continue; }
                // or steep by the collision itself (2026-11-29: the carved rock is its own collision wherever it lies off
                // the land's 6 m cells, as drawn, and steeper than they at places): the engine's steep faces hold her
                // there as walls (SteepGroundBlocks). Moved 3 m across the column at about the land's height four ways,
                // a body as hers pushed off a face in one of them: rock too steep to stand on, a wall.
                bool rock = false;
                for (int k = 0; k < 4 && !rock; ++k)
                {
                    const float ax = k == 0 ? 1.f : k == 1 ? -1.f : 0.f, az = k == 2 ? 1.f : k == 3 ? -1.f : 0.f;
                    for (float feet = l - 2.5f; feet <= l + .6f && !rock; feet += 1.f)
                        rock = ResolveDoorwaysRuntimeSceneSteepGround(*scene, {x - ax * 3.f, feet, z - az * 3.f}, {x + ax * 3.f, feet, z + az * 3.f},
                                                                      .35f, 1.7f, .45f).Held;
                }
                if (rock) { ++rocks; out << x << '\t' << z << '\t' << l << "\t-\tsteep_rock\n"; continue; }
                const DoorwaysGroundQueryResult w = QueryDoorwaysRuntimeSceneWalkableGroundInHeightRange(*scene, x, z, l - 400.f, l + 400.f);
                if (w.Hit) { ++off; out << x << '\t' << z << '\t' << l << '\t' << w.GroundY << "\tfar_off\n"; }
                else { ++holes; out << x << '\t' << z << '\t' << l << "\t-\thole\n"; }
            }
        const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        out << "columns\t" << columns << "\tover_land\t" << land << "\theld\t" << held << "\tcaves\t" << caves << "\twalls\t" << walls << "\tsteep_rock\t" << rocks << "\tfar_off\t" << off << "\tholes\t" << holes << "\tseconds\t" << secs << '\n';
        out << (holes == 0 ? "GROUND_PASS" : "GROUND_FAIL") << "\tholes=" << holes << "\tfar_off=" << off << '\n';
        out.close();
        mGround = false; PostQuitMessage(holes == 0 ? 0 : 2);
    }

    void EaglesAscentGame::Update(DoorwaysGameHost& host, float dt, float realDt, bool inputAllowed)
    {
        if (mGround) { GroundProbe(host); return; }
        mViewYawPlaced = host.World.MainCamera.Yaw;   // (the engine has just placed the camera by it: TowerStairs)
        if (mSlowMs > 0) Sleep(static_cast<DWORD>(mSlowMs));   // (a test on a slow computer's frames)
        mClock += realDt; mNotice = std::max(0.f, mNotice - realDt);
        mWindClock += dt; mTrees.SetWindTime(mWindClock);   // (the trees' wind: the world's time)
        if (++mFrames <= 150 || (mFrames % 60 == 0 && mFrames <= 1800))
        {   // (the load's log: each of the climb's first frames, how long the one before it took)
            char line[64]; std::snprintf(line, sizeof line, "frame %d: %.1f ms", mFrames, realDt * 1000.f); LoadMark(line);
        }
        if (mLoadTest && mLoadClock >= 0) FrameTimes(false);
        if (mLoadTest && mLoadClock >= 0 && (mLoadClock += realDt) > 12.f) { LoadMark("out"); FrameTimes(true); mLoadTest = false; PostQuitMessage(0); }
        auto& session = GameSession(); auto& world = host.World; auto& p = world.MainPlayer; auto& kit = GetNyxaraKit();
        const bool flying = p.TraversalMode == DoorwaysPlayerTraversalMode::Flight;
        const bool alive = host.Combat.PlayerActionsAllowed();
        if (mTowerGlideSet >= 0)
        {   // (the camera brought in at a tower last frame for the engine's camera this frame, TowerStairs: the distance
            // wanted put back first, with what the wheel changed since, before anything here reads it)
            auto& glideCam = world.MainCamera;
            glideCam.FollowDistance = std::clamp(mTowerGlideWas + (glideCam.FollowDistance - mTowerGlideSet), glideCam.MinFollowDistance,
                                                 (std::max)(glideCam.MinFollowDistance, glideCam.MaxFollowDistance));
            mTowerGlideSet = -1;
        }
        if (!mTowerGlideRan) { mTowerGlide = -1; mTowerGlideYawSet = false; }   // (TowerStairs not run last frame: anew)
        mTowerGlideRan = false;
        // (Not on her way back to her soul, Q: the kit puts her on it, a straight line through all. Where it went into the
        // land, off the ground, the rule that she does not walk into the mountain put her back where she last stood (no
        // ground under her there to stand her on), frame after frame as the kit carried her on; more than the kit's
        // SoulPutAway (25 m) from where it had left her, the kit let her soul go as if the game had put her elsewhere: in
        // the soul test with her run three times as fast, 73 m from her soul, she was left so 44 to 73 m from it at 7
        // places of 17 (2026-11-27, soul-trace.tsv). The map's rescue (Air) is off then too, below.)
        if (!(mMap.SoulPuts && kit.SoulState() == 3)) mMap.KeepOutOfRock(p, flying, dt, world.RuntimeScene);
        if (mPointerTest) PointerTest(host, realDt);
        if (mGather) GatherTest(host, realDt);   // (here: it opens and closes her window too)
        if (mSoulTest) SoulTest(host, realDt);   // (here: it opens and closes her window too)
        if (mRideTest) RideTest(host, realDt);
        mMouse = ReadMouse(inputAllowed);   // (her menu and her window read it)
        const bool twice = DoubleClicked(realDt);   // (her pin, on either map)

        // Esc: the pause panel (DrawHud); its keys
        // M: the whole mountain from outside, to turn and look over (MountainView.h). The game stands still; M or Esc closes it.
        if (MountainView::Tried() && !mView.Open && mClock > 1 && mClock < 1.5f) mView.Toggle(session, world.MainCamera, mMap.Trail, mMap.Summit, mMap.Reach());
        if (mMapTest) MapTest(host, realDt);
        if (mRadarTest) RadarTest(host, realDt);
        if (mPathTest) PathTest(host, realDt);   // (before the maps' own frames below: it opens them for its pictures)
        // M: the mountain in 3D, as before 0.5.2's detailed map (owner, 2026-11-21: "i like old map better for M"); Tab
        // from it the detailed map (AscentMap) and back; M or Esc closes either
        // (Tab opened her quests in 0.5.4: since 0.5.5 it only goes between the two.) It is read here once a frame, and never
        // with Alt held (Alt+Tab is away to another window).
        const bool keyM = !mPaused && !mSmoke && !mClimb && !mTour && !mGrowthOpen && Press('M', inputAllowed);
        const bool tabKey = Press(VK_TAB, inputAllowed && !IsDoorwaysKeyDown(VK_MENU));
        const bool keyTab = (mChart.Open || mView.Open) && tabKey;
        if (keyM)
        {
            if (mChart.Open) { mChart.Hide(); session.FreeCursor = false; mHoldBlade = true; Sound::PlayUi("ui/close", .6f); }
            else if (mView.Open) { mView.Hide(session, world.MainCamera); session.FreeCursor = false; mHoldBlade = true; Sound::PlayUi("ui/close", .6f); }
            else { mView.Toggle(session, world.MainCamera, mMap.Trail, mMap.Summit, mMap.Reach()); mView.Explored = true; Sound::PlayUi("ui/open", .6f); }
        }
        else if (keyTab && mChart.Open) { mChart.Hide(); mView.Toggle(session, world.MainCamera, mMap.Trail, mMap.Summit, mMap.Reach()); mView.Explored = true; }
        else if (keyTab && mView.Open && mChart.Loaded()) { mView.Hide(session, world.MainCamera); mChart.Show(p.Position); }
        if (mChart.Open)
        {
            if (session.EscapePressed) { session.EscapePressed = false; mChart.Hide(); session.FreeCursor = false; mHoldBlade = true; Sound::PlayUi("ui/close", .6f); }
            else
            {
                session.FreeCursor = true;
                const bool live = inputAllowed && !session.Unattended;
                const auto held = [&](int a, int b2) { return live && (IsDoorwaysKeyDown(a) || IsDoorwaysKeyDown(b2)); };
                const float keyX = (held('D', VK_RIGHT) ? 1.f : 0.f) - (held('A', VK_LEFT) ? 1.f : 0.f);
                const float keyZ = (held('W', VK_UP) ? 1.f : 0.f) - (held('S', VK_DOWN) ? 1.f : 0.f);
                const float zoom = (held(VK_OEM_PLUS, VK_ADD) || held('E', 'E') ? 1.f : 0.f) - (held(VK_OEM_MINUS, VK_SUBTRACT) || held('Q', 'Q') ? 1.f : 0.f);
                if (twice)
                {   // her pin: put where the map was double-clicked; double-clicked itself, taken off
                    float x = 0, z = 0;
                    if (mChart.WorldAt(mMouse.X, mMouse.Y, x, z))
                    {
                        const XMFLOAT2 at = mChart.ScreenOf(mPin.x, mPin.z);
                        PutPin(x, z, mPinned && std::hypot(at.x - mMouse.X, at.y - mMouse.Y) <= PinGrabPixels * mHudS);
                    }
                }
                mChart.Update(mMouse.X, mMouse.Y, mMouse.Down, mMouse.Click, mMouse.Wheel, keyX, keyZ, zoom, Press(VK_SPACE, inputAllowed), p.Position, realDt, mHudW, mHudH, mHudS);
                kit.SetInputBlocked(true);
                kit.Update(world, host.WorldRender, host.Combat, 0, realDt, false);
                return;
            }
        }
        if (mView.Open)
        {
            if (session.EscapePressed) { session.EscapePressed = false; mView.Hide(session, world.MainCamera); session.FreeCursor = false; mHoldBlade = true; Sound::PlayUi("ui/close", .6f); }
            else
            {   // gone over with the pointer, as the detailed map is (MountainView::Explore)
                session.FreeCursor = true;
                const bool live = inputAllowed && !session.Unattended;
                const auto held = [&](int a, int b2) { return live && (IsDoorwaysKeyDown(a) || IsDoorwaysKeyDown(b2)); };
                MountainView::Input in;
                in.X = mMouse.X; in.Y = mMouse.Y; in.Left = mMouse.Down; in.Right = mMouse.Right; in.Wheel = mMouse.Wheel;
                in.KeyX = (held('D', VK_RIGHT) ? 1.f : 0.f) - (held('A', VK_LEFT) ? 1.f : 0.f);
                in.KeyZ = (held('W', VK_UP) ? 1.f : 0.f) - (held('S', VK_DOWN) ? 1.f : 0.f);
                in.Turn = (held('E', 'E') ? 1.f : 0.f) - (held('Q', 'Q') ? 1.f : 0.f);
                in.Zoom = (held(VK_OEM_PLUS, VK_ADD) ? 1.f : 0.f) - (held(VK_OEM_MINUS, VK_SUBTRACT) ? 1.f : 0.f);
                in.Home = Press(VK_SPACE, inputAllowed) || mViewHome; mViewHome = false;
                mView.Explore(world.MainCamera, in, p.Position, realDt, mHudH, [this](float x, float z) { return mMap.Land(x, z); });
                if (twice)
                {   // her pin: on the land under the pointer (the camera as Explore has just set it); double-clicked
                    // itself, taken off; the sky double-clicked: nothing
                    XMFLOAT3 at{}; float sx = 0, sy = 0;
                    if (mPinned && MountainView::OnScreen(world.MainCamera, mPin, mHudW, mHudH, sx, sy) &&
                        std::hypot(sx - mMouse.X, sy - mMouse.Y) <= PinGrabPixels * mHudS) PutPin(mPin.x, mPin.z, true);
                    else if (mView.Pick(world.MainCamera, mMouse.X, mMouse.Y, mHudW, mHudH, [this](float x, float z) { return mMap.Land(x, z); }, at)) PutPin(at.x, at.z, false);
                    else Sound::PlayUi("ui/deny", .5f);
                }
                if (mRadarTest) mRadarPinOn = mPinned && MountainView::OnScreen(world.MainCamera, mPin, mHudW, mHudH, mRadarPinX, mRadarPinY);   // (its test reads it)
                kit.SetInputBlocked(true);
                kit.Update(world, host.WorldRender, host.Combat, 0, realDt, false);
                return;
            }
        }
        // her pin is taken off when she comes to it (not while her window has her up in its sky, StudioIn)
        mPinReached = (std::max)(0.f, mPinReached - realDt);
        if (mPinned && !mStudio && std::hypot(p.Position.x - mPin.x, p.Position.z - mPin.z) <= PinReach && std::abs(p.Position.y - mPin.y) <= PinReachHeight)
        { mPinned = false; mPinReached = PinReachedSeconds; Sound::PlayUi("ui/page", .5f); }
        {   // the radar shows further round her on her horse and on her wings (eased); its signs' clock
            const float reach = p.TraversalMode == DoorwaysPlayerTraversalMode::Flight || kit.Riding() ? RadarReachFast : RadarReachOnFoot;
            mRadarReach = mRadarReach < 1 ? reach : mRadarReach + (reach - mRadarReach) * (std::min)(1.f, realDt * RadarReachEase);
            mRadarSigns += realDt;
        }
        // the groups around the way (0.5.2): their places on the ground once it is up, and the creatures on their lines again
        // (since 2026-11-28 as the program starts, ReadyAtStart; here only with CAUCASIAN_EAGLE_LOAD_AT_PLAY=1, as before)
        if (mCreaturesOn && !mAroundPlaced && world.RuntimeScene && world.RuntimeScene->Loaded)
        {
            PlaceAroundNow(host);
            LoadMark("first frame: the groups around the way placed, the steep walls found");
        }
        // her gear's look (NyxaraLooks), and its light on her attacks (NyxaraKit): at the start, a gear given, back to the save
        if (mGearShown != mGrowth.Gear) ShowGear(host);
        // the jars along the roads (once the map's ground is up), as the save has them (since 2026-11-28 as the program
        // starts, ReadyAtStart; here as before with CAUCASIAN_EAGLE_LOAD_AT_PLAY=1, or after a new climb)
        if (mWaysideOn && !mWayside.Laid() && world.RuntimeScene)
        {
            LoadMark("first frame: the jars");
            mWayside.Lay(*world.RuntimeScene, mMap);
            mWayside.Restore(mSavedJars, mSavedLeft);
            char line[160]; std::snprintf(line, sizeof line, "[EAGLES ASCENT] %zu clay jars laid.\n", mWayside.Jars().size());
            OutputDebugStringA(line);
            if (mTrace) Evidence(world, ("wayside_jars_" + std::to_string(mWayside.Jars().size())).c_str());
        }
        // I: her window (AscentGrowth): her gear, what it gives, her gears to come; her souls and what she carries. I, Esc or
        // a click on CLOSE closes. While it is open the pointer shows and the mouse leaves the camera alone. The climb waits.
        mGrowthFade = std::clamp(mGrowthFade + (mGrowthOpen ? 1.f : -1.f) * realDt / .18f, 0.f, 1.f);
        mGrowthFlash = std::max(0.f, mGrowthFlash - realDt * 2.5f);
        mSavedMark = std::max(0.f, mSavedMark - realDt);
        {   // what G does by her horse (2026-11-28, the owner: "close to horse ,near 1 meter, it should show nyxara that G lets
            // her ride the horse"): shown as long as it holds, in in 0.1 s and out in 0.2 s, its words kept while it fades
            const std::wstring ridePrompt = GetNyxaraKit().RidePrompt();
            if (!ridePrompt.empty()) mRidePrompt = ridePrompt;
            mRidePromptFade = std::clamp(mRidePromptFade + (ridePrompt.empty() ? -realDt / .2f : realDt / .1f), 0.f, 1.f);
        }
        if (!mPaused && !mSmoke && !mClimb && !mTour && alive && Press('I', inputAllowed))
        {
            mGrowthOpen = !mGrowthOpen; Sound::PlayUi(mGrowthOpen ? "ui/open" : "ui/close", .6f);
            if (!mGrowthOpen) { session.FreeCursor = false; mHoldBlade = true; }
        }
        StudioKeep(world);
        if (mShowTest && !mGrowthOpen) ShowTest(host, realDt);
        // her window shows her (HerShowcase): the camera before her while it is open, given back when it closes
        if (mGrowthOpen != mShow.On)
        {
            if (mGrowthOpen) { StudioIn(world); mShow.Begin(world.MainCamera); } else { mShow.End(world.MainCamera); StudioOut(world); }
            kit.SetShowcase(mGrowthOpen);
        }
        if (mGrowthOpen)
        {
            session.FreeCursor = true;
            bool close = session.EscapePressed || !alive;
            session.EscapePressed = false;
            if (mMouse.X >= 0 && mMouse.Click)
            {   // a click on CLOSE closes; anywhere else, she is turned (HerShowcase)
                if (Pointer::Hit(Pointer::CloseKey, mMouse.X, mMouse.Y) >= 0) close = true;
                else mShow.Grab(mMouse.X, mMouse.Y);
            }
            if (mShow.Dragging) { if (mMouse.Down && mMouse.X >= 0) mShow.Drag(mMouse.X, mMouse.Y, realDt, mHudH); else mShow.Release(); }
            if (mMouse.Wheel != 0) mShow.Wheel(mMouse.Wheel);
            if (close) { mGrowthOpen = false; session.FreeCursor = false; mHoldBlade = true; Sound::PlayUi("ui/close", .6f); mShow.End(world.MainCamera); StudioOut(world); kit.SetShowcase(false); }
            kit.SetInputBlocked(true);
            kit.Update(world, host.WorldRender, host.Combat, 0, realDt, false);
            if (mGrowthOpen)
            {
                const float tall = 1 + FormScale * static_cast<float>(AscentGrowth::Form(mGrowth));
                const auto* scene = world.RuntimeScene;
                mShow.Place(world.MainCamera, p.Position, p.Yaw, tall, realDt, [this](float x, float z) { return mMap.Land(x, z); },
                            [this, scene](const XMFLOAT3& from, const XMFLOAT3& to)
                            {   // the scene's collision, as the engine's own follow camera keeps out of it; and the drawn rock,
                                // which is not all in it (a cliff beside a nest): along the line, the first point under the
                                // rock's top there (the map's 1 m grid of it, FlightLand), less a margin
                                float room = -1;
                                DoorwaysRuntimeCameraObstructionResult hit;
                                if (scene && scene->Loaded && QueryDoorwaysRuntimeSceneCameraObstruction(*scene, from, to, .25f, .15f, hit) && hit.Hit) room = hit.ResolvedDistance;
                                const float dx = to.x - from.x, dy = to.y - from.y, dz = to.z - from.z, length = std::sqrt(dx * dx + dy * dy + dz * dz);
                                for (float t = .3f; t <= length + .3f && length > 1e-3f; t += .1f)
                                {
                                    const float u = t / length, x = from.x + dx * u, y = from.y + dy * u, z = from.z + dz * u;
                                    if (y < mMap.FlightLand(x, z) + .2f) { const float r = (std::max)(0.f, t - .45f); room = room < 0 ? r : (std::min)(room, r); break; }
                                }
                                return room;
                            });
            }
            if (mShowTest) ShowTest(host, realDt);   // (its views are judged where the camera has just been put)
            return;
        }
        // Esc: her menu (DrawMenu). Its settings window stands over it and has the keys while it is open.
        mFocused = inputAllowed;
        mMenuFade = std::clamp(mMenuFade + (mPaused ? 1.f : -1.f) * realDt / .15f, 0.f, 1.f);
        const bool settings = Settings::IsOpen();
        if (session.EscapePressed)
        {
            session.EscapePressed = false;
            if (settings) Settings::Back();
            else { mPaused = !mPaused; mMenuRow = 0; mHoldBlade = true; Sound::PlayUi(mPaused ? "ui/open" : "ui/close", .7f); }
        }
        session.FreeCursor = mPaused;   // the pointer shows and the mouse leaves the camera alone
        if (!mPaused && settings) Settings::Close();
        if (mPaused)
        {
            if (!settings)
            {
                bool take = Press(VK_RETURN, inputAllowed) || Press(VK_SPACE, inputAllowed);
                if (mMouse.X >= 0 && (mMouse.Moved || mMouse.Click))
                {   // the pointer: the row it moves over is chosen, a click takes it
                    const int hit = Pointer::Hit(Pointer::PauseRow, mMouse.X, mMouse.Y);
                    if (hit >= 0)
                    {
                        if (hit != mMenuRow) { mMenuRow = hit; Sound::PlayUi("ui/move", .5f); }
                        if (mMouse.Click) take = true;
                    }
                }
                const int move = (Press('S', inputAllowed) || Press(VK_DOWN, inputAllowed) ? 1 : 0) - (Press('W', inputAllowed) || Press(VK_UP, inputAllowed) ? 1 : 0);
                if (move != 0) { mMenuRow = (mMenuRow + move + MenuRows) % MenuRows; Sound::PlayUi("ui/move", .5f); }
                if (take)
                {
                    using Request = DoorwaysGameSession::Request;
                    switch (mMenuRow)
                    {
                    case 0: mPaused = false; break;
                    case 1: mPaused = false; if (alive) { mGrowthOpen = true; Sound::PlayUi("ui/open", .6f); } break;
                    case 2: mPaused = false; mView.Toggle(session, world.MainCamera, mMap.Trail, mMap.Summit, mMap.Reach()); mView.Explored = true; break;
                    case 3: Settings::Open(); break;   // her menu stays open under it
                    case 4: mPaused = false; mMap.Visit(host, mMap.Checkpoint); Notify(BackTitle(), Words(mMap.Stations[static_cast<size_t>(mMap.Checkpoint)].Name), 3); break;
                    case 5: if (!mMap.Nests.empty()) { mPaused = false; NewClimb(host); } break;
                    case 6: mPaused = false; session.MenuRequest = Request::MainMenu; break;
                    default: session.MenuRequest = Request::Exit; break;
                    }
                    if (!mPaused) { session.FreeCursor = mGrowthOpen; mHoldBlade = true; }   // (Nyxara: her window, the pointer still free)
                }
            }
            if (mNature) Nature(host, realDt);   // (the nature test pictures her menu: it goes on while she is paused)
            kit.SetInputBlocked(true);
            kit.Update(world, host.WorldRender, host.Combat, 0, realDt, false);
            return;
        }
        const bool allowed = inputAllowed && alive && !mSmoke && !mClimb && !mTour;

        // Space held 1 s takes her up (NyxaraKit: her flying energy lasts as her gear gives it, 10 to 30 s, then she falls). R in flight lands her
        // early (she sinks at LandSpeed until she stands); on foot R does nothing (owner, 2026-11-18).
        if (Press('R', allowed) && flying)
        {
            session.FreeFlightEnd = true; session.FreeFlightLandSpeed = LandSpeed;
            Sound::Play("nyxara/wing", .8f);
        }
        if (flying && !mFlying)
            Notify(L"IN FLIGHT", L"W flies where you look. Space climbs, Ctrl+Space sinks, R lands. Her wings last " +
                   std::to_wstring(static_cast<int>(kit.FlightSeconds())) + L" seconds, longer with each gear.", 4);
        if (!flying)
        {
            if (mFlying) { Sound::Play("nyxara/land", .6f); session.FreeFlightLandSpeed = 0; }
            session.FreeFlightEnd = false;
        }
        mFlying = flying;
        if (Press(VK_BACK, allowed)) { mMap.Visit(host, mMap.Checkpoint); mMap.Rescued = 3; Notify(BackTitle(), Words(mMap.Stations[static_cast<size_t>(mMap.Checkpoint)].Name), 3); }

        // her speed: the road's. On foot a jog (Shift runs, Ctrl walks); in flight the engine uses her FlightSpeed, unchanged
        p.MoveSpeed = FootSpeed * kit.SpeedScale();
        session.FastMultiplier = flying ? WingBoostMultiplier : FootRunSpeed / FootSpeed;
        kit.SetOnFoot(!flying);
        kit.SetHeightOverGround(std::max(0.f, p.Position.y - mMap.Land(p.Position.x, p.Position.z)));
        if (mHoldBlade && !mMouse.Down) mHoldBlade = false;   // the click that closed a window is no sword blow: they wait for the button to be let go
        kit.SetInputBlocked(mSmoke || mClimb || mTour || mHoldBlade);
        {   // her gear (0.5.3, AscentGrowth): her blades, the blows she takes, how long she flies; a little taller with each
            kit.SetDamageScale(AscentGrowth::Damage(mGrowth));
            kit.SetFlightSeconds(AscentGrowth::FlightSeconds(mGrowth.Gear));
            mCreatures.SetMountainTaken(AscentGrowth::DamageTaken(mGrowth));
            const int form = AscentGrowth::Form(mGrowth);
            const float tall = 1 + FormScale * static_cast<float>(form);
            world.AnimatedPlayerVisual.Scale = {tall, tall, tall};
            if (form > mFormShown && alive)
            {   // a gear given (her souls: Become): she changes, in its light (what she became, the HUD says: NyxaraHud)
                const auto tint = AscentGrowth::GearColour(form);
                const XMFLOAT4 light{tint.R, tint.G, tint.B, 1};
                kit.Effect({p.Position.x, p.Position.y + 1.3f, p.Position.z}, light, 120, 9.f, .34f);
                kit.RingEffect({p.Position.x, p.Position.y + .05f, p.Position.z}, 7.f, light, 1.6f);
                mGrowthFlash = 1;
                Sound::Play("world/gift", .9f, 0);
            }
            mFormShown = form;
        }
        // Z: a potion, the only healing there is (0.5)
        if (Press(PotionKey, allowed))
        {
            if (mGrowth.Potions <= 0) kit.Notice(L"No potions. Clay jars beside the road hold them.", 2.2f);
            else if (host.Combat.RestorePlayerHealth(world, PotionHeal) > 0)
            {
                --mGrowth.Potions; Sound::Play("nyxara/potion", .9f, 0);
                kit.Effect({p.Position.x, p.Position.y + 1.2f, p.Position.z}, {1.f, .35f, .4f, 1}, 26, 3.5f, .24f);
            }
            else kit.Notice(L"She is not wounded.", 1.8f);
        }
        // G: her horse (2026-11-27): by a ring's stable on it; on it, off it (by either of its stables it stays there, else it
        // goes back to its own)
        if (Press('G', allowed)) kit.RideKey();
        // H: saved, at any Eagle Nest, as often as she likes
        if (Press('H', allowed) && !mMap.Nests.empty())
        {
            const int station = NestAt(p.Position);
            if (station > 0) SaveHere(station);
            else Notify(L"NOT SAVED", L"She can save only standing in an Eagle Nest.", 3);
        }
        if (mSmoke) Smoke(host, realDt);
        if (mClimb) Climb(host, dt);
        if (mTour) Tour(host, dt);
        if (mBossFilm) BossFilm(host, realDt);
        if (mCameraTest) CameraTest(host, realDt);
        if (mSideWalk) SideWalk(host, realDt);
        if (mWays) Ways(host, realDt);
        if (mFolkTest) FolkTest(host, realDt);
        if (mTowerTest) TowerTest(host, realDt);
        if (mLockTest) LockTest(host, realDt);
        if (mNature) Nature(host, realDt);
        if (mLedger) Ledger(host);
        const bool soulBack = kit.SoulState() == 3;   // (on her way back to her soul as this frame began)
        kit.Update(world, host.WorldRender, host.Combat, dt, realDt, allowed);
        // Her soul's way back (Q) puts her where it goes: after each frame of it, and the one she is in it again, the
        // map's rules (above: not on it) judge her next step from where the kit put her, not from where she set off
        // (a way back of a few metres, under PutStep, would be taken for a step of hers, and what stood between would
        // hold her short of her soul), and put her back there if they must, not where she stood before it.
        if (mMap.SoulPuts && (soulBack || kit.SoulState() == 3)) mMap.PutHere(p.Position);
        if (!mGrowthOpen && !mStudio && !mView.Open) TowerStairs(host, dt, allowed);   // (in a tower: its stair, her pace, the camera)
        if (mFolkOn) mFolk.Update(world, mMap, dt);   // (the cliff cities' townspeople)
        if (mSoulsOn) Souls(host, dt, alive);          // (her souls: those within her reach, those near her, those reaching her)
        if (mWaysideOn) LeftPotions(host, alive);      // (0.5.6: a potion left where its jar stood, hers within her reach once she has room)
        if (mCreaturesOn)
        {   // the creatures after her (as in the Character Lab): they wake, wait, fight, go home and sleep
            mCreatures.UpdateMountain(world, host.Combat, dt);
            for (const auto& news : mCreatures.TakeMountainNews())
            {
                Notify(news.Title, news.Line, news.Beaten ? 6.f : 4.5f);
                if (mTrace) Evidence(world, news.Beaten ? "boss_beaten" : "boss_roused");
            }
            if (mTrace)
                for (const auto& line : mCreatures.TakeMountainTrace()) Evidence(world, ("creature_" + line).c_str());
            mBeatenWritten = std::min(mBeatenWritten, mCreatures.MountainBeaten().size());
            while (mCreatures.MountainBeaten().size() > mBeatenWritten)
            {   // a creature she beat (it stays beaten only once she saves at a nest; since 0.5.5 it leaves her nothing)
                const std::string id = mCreatures.MountainBeaten()[mBeatenWritten++];
                if (mTrace) Evidence(world, ("beaten_" + id).c_str());
            }
        }

        // the map: where she is, the air, the checkpoints, the safety nets
        mMap.Locate(p.Position);
        const int before = mMap.Checkpoint;
        if (const char* net = mMap.Air(host, dt, flying, !mSmoke && !mTour && !mSideWalk && mClock > 5 && alive && kit.SoulState() != 3))   // (her way back to her soul goes through the mountain)
        {
            Notify(BackTitle(), L"The mountain did not hold her: she is back at " + Words(mMap.Stations[static_cast<size_t>(mMap.Checkpoint)].Name) + L".", 4);
            if (mClimb) { Evidence(host.World, net); Evidence(host.World, "CLIMB_FAIL"); mClimb = false; PostQuitMessage(2); }
        }
        else if (mMap.Checkpoint != before && (mMap.Checkpoint > mReached || !mMap.Nests.empty()))
        {   // an Eagle Nest: H saves her here (0.5: it no longer heals, nor saves by itself)
            mReached = std::max(mReached, mMap.Checkpoint);
            const bool nest = !mMap.Nests.empty() && mMap.Checkpoint > 0;
            const std::wstring where = Words(mMap.Stations[static_cast<size_t>(mMap.Checkpoint)].Name);
            if (nest)
            {
                Notify(L"EAGLE NEST", where + L". Press H to save here.", 4.5f);
                if (mTrace) Evidence(world, "nest_rested");
            }
            else Notify(L"CHECKPOINT", where, 4);
            Sound::PlayUi("ui/open", .6f);
        }

        if (mWaysideOn && mWayside.Laid()) mWayside.Update(dt);
        // she fell (to the creatures, or the engine's own harm): she lies a moment and wakes at the Eagle Nest she last
        // saved at, whole; all since that save is undone (RollBack)
        if (!alive)
        {
            if (!mWasDead)
            {
                mDeadFor = 0; mRespawnAsk = 0; Sound::Play("nyxara/death", 1, 0);
                Notify(L"NYXARA HAS FALLEN", mMap.Nests.empty() ? L"She wakes at the last checkpoint." : L"She wakes at the Eagle Nest she last saved at. All since then is undone.", DeathSeconds + 1.5f);
            }
            mDeadFor += realDt;
            if (mDeadFor >= DeathSeconds && (mRespawnAsk -= realDt) <= 0)
            {
                mRespawnAsk = .5f;
                const int wake = mMap.Nests.empty() ? mMap.Checkpoint : mSavedNest;
                const auto& s = mMap.Stations[static_cast<size_t>(wake)];
                const XMFLOAT3& rest = mMap.Rest(wake);   // she wakes in the nest
                session.SpawnPosition = {rest.x, rest.y + .05f, rest.z}; session.SpawnYaw = s.Yaw;
                const auto& life = host.Combat.PlayerLife();
                host.Combat.RequestRespawn({life.Life, life.Death.Event, life.Death.Destination});
            }
        }
        else if (mWasDead)
        {
            if (!mMap.Nests.empty()) RollBack();
            GetNyxaraKit().HorsesHome(world);   // (2026-11-28, the owner: a horse goes only "before she reaches other side of ring or death")
            mMap.Visit(host, mMap.Checkpoint);
            host.Combat.RestorePlayerHealth(world, 10000);   // (she wakes whole)
        }
        mWasDead = !alive;
    }

    void EaglesAscentGame::DrawShadowCasters(Renderer& renderer, const WorldState& world, const XMMATRIX& lightViewProjection)
    {
        mTrees.DrawShadows(renderer, world.MainCamera.Position, lightViewProjection);
        if (mFolkOn) mFolk.DrawShadows(renderer, world.MainCamera.Position, lightViewProjection);
    }

    void EaglesAscentGame::Draw(Renderer& renderer, const WorldState& world, const XMMATRIX& viewProjection)
    {
        mRenderer = &renderer;
        mMap.DrawModels(renderer, world, viewProjection, 0);
        if (mTowerFramesOn)
        {   // (the tower test's record: the camera as this frame is drawn, written with the next frame's record)
            mTowerShown = world.MainCamera.Position; mTowerShownYaw = world.MainCamera.Yaw; mTowerShownPitch = world.MainCamera.Pitch;
        }
        {   // (the trees between the camera and her drawn see-through, while the camera follows her: where she is drawn,
            // Player::DrawnOffset)
            const XMFLOAT3 her = Doorways::DoorwaysPlayerDrawnPosition(world.MainPlayer); const auto& eye = world.MainCamera.Position;
            const XMFLOAT3 chest{her.x, her.y + 1.2f, her.z};
            const float dx = chest.x - eye.x, dy = chest.y - eye.y, dz = chest.z - eye.z;
            mTrees.SetFocus(chest, dx * dx + dy * dy + dz * dz < 30.f * 30.f);
        }
        mTrees.Draw(renderer, world.MainCamera.Position, viewProjection);
        mGrass.Draw(renderer, world.MainCamera.Position, viewProjection);
        DrawNests(renderer, world, viewProjection);
        if (mCreaturesOn) mCreatures.DrawMountain(renderer, world, viewProjection);
        if (mFolkOn) mFolk.Draw(renderer, world.MainCamera.Position, viewProjection);
        {   // her gear's lights: on her wings, at her blades and at her feet, in its colour (THE HIGHLANDS gold, AMIRANI'S
            // FIRE embers, MOONLIT moonlight)
            const auto& her = world.MainPlayer;
            const XMFLOAT3 herAt = Doorways::DoorwaysPlayerDrawnPosition(her);   // (on her as she is drawn: Player::DrawnOffset)
            const float tall = 1 + FormScale * static_cast<float>(AscentGrowth::Form(mGrowth));
            const XMFLOAT3 forward{std::sin(her.Yaw), 0, std::cos(her.Yaw)}, side{std::cos(her.Yaw), 0, -std::sin(her.Yaw)};
            const auto light = [&](const AscentGrowth::Tint& tint, float t, XMFLOAT3 local, float size, float alpha)
            {
                const XMFLOAT4 color{tint.R, tint.G, tint.B, alpha * (.8f + .2f * std::sin(mClock * 2.6f + local.x * 3))};
                mWayside.Glow({herAt.x + side.x * local.x + forward.x * local.z, herAt.y + local.y * tall, herAt.z + side.z * local.x + forward.z * local.z},
                              size * (1 + .12f * t), color);
            };
            if (const int gear = AscentGrowth::Form(mGrowth))
            {   // her gear's light, stronger with each
                const auto tint = AscentGrowth::GearColour(gear);
                const float t = static_cast<float>(gear);
                for (const float x : {-1.f, 1.f})
                {
                    light(tint, t, {x * .75f, 1.75f, -.45f}, .55f, .10f + .05f * t);
                    light(tint, t, {x * 1.45f, 2.15f, -.55f}, .40f, .08f + .04f * t);
                    light(tint, t, {x * .42f, .95f, .30f}, .26f, .10f + .05f * t);
                }
                light(tint, t, {0, 1.2f, 0}, .60f, .04f + .025f * t);
                light(tint, t, {0, .12f, 0}, .85f, .08f + .04f * t);
            }
        }
        mWayside.Draw(renderer, world, viewProjection, GetNyxaraKit().GlowTexture());
        GetNyxaraKit().Draw(renderer, world, viewProjection);
        if (mSoulsOn) mSoulsFx.Draw(renderer, world.MainCamera.Position, viewProjection, GetNyxaraKit().FlairOn());   // (her souls, 0.5.5)
    }

    void EaglesAscentGame::AdjustEnvironment(EnvironmentSettings& environment)
    {
        EaglesAscent::StyleEnvironment(environment, 0, mView.Open ? 0 : 1);   // day, with the map's haze (Map A Gate 4); clear air for the whole mountain (M)
    }

    void EaglesAscentGame::DrawLoadingScreen(const DoorwaysHudRenderContext& context, HudTextRenderer& text, float progress, const std::string& step)
    {
        StartScreen::DrawLoading(context, text, progress, step);
    }

    void EaglesAscentGame::DrawStartScreen(const DoorwaysHudRenderContext& context, HudTextRenderer& text, bool focused)
    {
        StartScreen::Draw(context, text, focused);
        static const auto shown = std::chrono::steady_clock::now();
        static bool marked = false;
        if (!marked) { marked = true; LoadMark("the start screen shows"); }
        if (mLoadTest && mLoadClock < 0 && std::chrono::steady_clock::now() - shown > std::chrono::seconds(3))
        {   // (the load's test: Play, as if chosen, 3 s after the start screen showed)
            mLoadClock = 0; LoadMark("Play");
            GameSession().StartRequest = DoorwaysGameSession::Start::Play;
        }
    }

    bool EaglesAscentGame::DrawHud(const DoorwaysHudRenderContext& context, HudTextRenderer& text)
    {
        if (!mTourShot.empty() && mRenderer && !mTourShots.empty())
        {   // the tour's picture of this stop (the world as drawn, before the HUD): BMP, made PNG by its runner
            std::error_code ignored; std::filesystem::create_directories(mTourShots, ignored);
            mRenderer->CaptureFrameToBmpAsync(mTourShots / (mTourShot + L".bmp"));
        }
        mTourShot.clear();
        if (!mHudShot.empty() && !mTourShots.empty())
        {   // a test's picture of this frame with her HUD in it: the engine's, as the frame ends (BMP)
            std::error_code ignored; std::filesystem::create_directories(mTourShots, ignored);
            GameSession().FrameCapture = (mTourShots / (mHudShot + L".bmp")).wstring();
        }
        mHudShot.clear();
        if (mSmoke) return true;
        SoulsHud();   // (her souls' bar and her potions: NyxaraHud's)
        Ui ui(context, text);
        mHudW = ui.W; mHudH = ui.H; mHudS = ui.S;
        const float s = std::clamp(ui.S, .8f, 1.5f);
        if (mCaveLines.empty())
            for (const auto& cave : mMap.Caves())
            {   // (each cave's middle line, for the detailed map and the radar: once)
                std::vector<XMFLOAT3> line;
                for (const auto& q : cave.Line) line.push_back({q.X, q.Y, q.Z});
                mCaveLines.push_back(std::move(line));
            }
        if (mChart.Open)
        {   // M: the detailed map (AscentMap): the way, the rings, the caves, the nests, the bosses, the creatures left, her, her pin
            const auto& p = context.World.MainPlayer;
            AscentMap::Data d;
            MapData(d, true);
            d.Her = p.Position; d.HerYaw = p.Yaw; d.LookYaw = context.World.MainCamera.Yaw;
            d.Flying = p.TraversalMode == DoorwaysPlayerTraversalMode::Flight;
            d.Pinned = mPinned; d.Pin = mPin;
            mChart.Draw(ui, d);
            DrawMenu(ui);
            return true;
        }
        if (mView.Open)
        {   // the M view: the nests, the bosses (beaten: dim) and the groups not yet beaten (dots)
            std::vector<MountainView::Mark> marks;
            for (const auto& n : mMap.Nests)
                marks.push_back({n.P, n.Station == mMap.Checkpoint ? L"EAGLE NEST (saved here)" : L"EAGLE NEST", Palette::Gold, 8});
            for (const auto& c : mMap.CliffCities)     // (the cities, their names; the stables: 2026-11-28)
            {
                const Color tint = c.Tint() == 1 ? Color{1.f, .52f, .24f, 1} : c.Tint() == 2 ? Color{.64f, .87f, 1.f, 1} : Color{.95f, .88f, .70f, 1};
                marks.push_back({c.Middle, c.Tint() == 1 ? L"CITY OF FIRE" : c.Tint() == 2 ? L"CITY OF FROST" : L"CITY OF THE WINDS", tint, 12});
            }
            for (const auto& st : mMap.RingStables)
                marks.push_back({st.P, L"", st.Ring == 1 ? Color{1.f, .52f, .24f, .9f} : st.Ring == 2 ? Color{.64f, .87f, 1.f, .9f} : Color{.95f, .88f, .70f, .9f}, 5});
            if (mCreaturesOn)
            {
                const auto& beaten = mCreatures.MountainBeaten();
                std::vector<int> left(mMap.Placements.size(), 0);
                for (const auto& c : mCreatureList)
                    if (c.Group >= 0 && c.Group < static_cast<int>(left.size()) && std::find(beaten.begin(), beaten.end(), c.Id) == beaten.end()) ++left[static_cast<size_t>(c.Group)];
                for (size_t i = 0; i < mMap.Placements.size(); ++i)
                {
                    const auto& pl = mMap.Placements[i];
                    if (pl.Boss)
                        marks.push_back({pl.P, std::wstring(Journey::KindTitle(Journey::KindByName(pl.Kinds[0]))) + (left[i] ? L"" : L"  (beaten)"), left[i] ? Palette::Red : Palette::Dim, 10});
                    else if (left[i])
                        marks.push_back({pl.P, L"", pl.Cave >= 0 ? Color{.85f, .45f, .3f, .9f} : Color{.8f, .3f, .3f, .9f}, 4});
                }
            }
            if (mPinned) marks.push_back({mPin, L"HER PIN", Palette::GoldLight, 10, true});
            mView.DrawHud(ui, context.World.MainCamera, context.World.MainPlayer.Position, mMap.Summit, marks);
            return true;
        }
        if (mGrowthOpen && mGrowthFade > .5f)
        {   // her window open, she shown in it (HerShowcase): nothing of the climb's HUD over her, only the window
            AscentGrowth::View v;
            v.Now = mGrowth; v.Fade = mGrowthFade; v.Flash = mGrowthFlash;
            v.PotionHeal = PotionHeal; v.AtNest = NestAt(context.World.MainPlayer.Position) > 0; v.SoulFill = NyxaraHud().SoulFill;
            for (int e = 0; e < 3; ++e) std::copy(NyxaraHud().SoulColours[e][1], NyxaraHud().SoulColours[e][1] + 3, v.SoulColour[e]);
            AscentGrowth::Draw(ui, v);
            DrawMenu(ui);
            Settings::Draw(ui, mFocused, false);
            return true;
        }
        if (NyxaraHud().Valid && context.World.CombatFeedback.MeleeActive) DrawNyxaraHud(ui, context);
        else if (NyxaraHud().Valid)
        {   // her flying energy (NyxaraKit: Space held 1 s takes her up; 10 to 30 s of flight, as her gear gives it), at the bottom in the middle
            const auto& wings = NyxaraHud();
            const float bw = 260 * s, bx = (ui.W - bw) * .5f, by = ui.H - 46 * s;
            ui.Rect(bx - 6 * s, by - 20 * s, bw + 12 * s, 36 * s, {.015f, .025f, .04f, .7f});
            ui.Text(wings.Flying ? L"WINGS  (R lands)" : wings.FlightCharge > 0 ? L"WINGS  taking off..." : L"WINGS  (hold Space 1 s to fly)", bx, by - 17 * s, 11 * s / DoorwaysUiFontHeight, Palette::Ink);
            ui.Bar(bx, by, bw, 8 * s, wings.Flight, wings.Flight < .1f ? Palette::Red : Palette::Soul, 0, true);
            if (wings.FlightCharge > 0) ui.Rect(bx, by + 10 * s, bw * (std::min)(1.f, wings.FlightCharge), 2 * s, Palette::Gold);
        }
        const float body = 13 * s / DoorwaysUiFontHeight, title = 16 * s / DoorwaysUiFontHeight, big = 24 * s / DoorwaysUiFontHeight, tiny = 12 * s / DoorwaysUiFontHeight;
        const auto& p = context.World.MainPlayer;

        // where she is: the height of the mountain and its zone, at the top left under the radar
        const auto* zone = mMap.ZoneAt(p.Position.y);
        std::wstring place = zone ? Words(zone->Name) : L"";
        if (const size_t cut = place.find(L' '); cut != std::wstring::npos && place.size() > 5 && place[0] == L'M' && place[1] == L'A') place = place.substr(cut + 1);   // "MA05 SHRINE Eagle shrine..." -> without the id
        if (const size_t cut = place.find(L' '); cut != std::wstring::npos && !place.empty() && std::iswupper(place[0]) && std::iswupper(place[1])) place = place.substr(cut + 1);
        std::wostringstream line; line << std::fixed << std::setprecision(0) << std::max(0.f, p.Position.y) << L" m  of  " << mMap.Summit << L" m";
        // The radar at the top left (0.5.6, AscentMap::DrawRadar; the settings' Radar row: it turns with the view, keeps
        // the north up, or is not shown), her pin in the world, and under the radar where she is and how far her pin is.
        const int radarMode = mRadarForced >= 0 ? mRadarForced : std::clamp(context.Interface.RadarMode, 0, DoorwaysRadarModeMost);
        const bool radarOn = radarMode != 2 && mChart.Loaded();
        const float radarR = RadarRadius * s, panelTop = radarOn ? (RadarTop + 8) * s + 2 * radarR : 14 * s;
        const XMFLOAT3 her = DoorwaysPlayerDrawnPosition(p);   // (where she is drawn, at any frame rate)
        const float pinFlat = std::hypot(mPin.x - her.x, mPin.z - her.z), pinUp = mPin.y - her.y;
        const auto metres = [](float m) { return std::to_wstring(static_cast<int>(std::lround(std::abs(m)))) + L" m"; };
        if (mPinned)
        {   // her pin in the world: a gold diamond over its place while that is in view (what is between hides nothing of
            // it: it is a sign, not a thing), how far it is under it; it goes out as she comes to it
            float x = 0, y = 0;
            const float a = std::clamp((pinFlat - PinReach) / 10.f, 0.f, 1.f);
            if (a > 0 && MountainView::OnScreen(context.World.MainCamera, {mPin.x, mPin.y + 1.8f, mPin.z}, ui.W, ui.H, x, y))
            {
                const float pulse = .5f + .5f * std::sin(ui.Time * 3.2f);
                ui.Icon(HudArt::Glow, x, y, (36 + 10 * pulse) * s, Palette::GoldLight.Fade(.35f * a));
                ui.Icon(HudArt::Glow, x, y, 28 * s, Palette::Black.Fade(.6f * a));
                ui.Icon(HudArt::Marker, x, y, 22 * s, Palette::White.Fade(a));
                ui.Centered(metres(pinFlat), x, y + 14 * s, tiny, Palette::GoldLight.Fade(a));
            }
        }
        if (radarOn)
        {
            if (mRadarSigns >= RadarSignsEvery) { MapData(mRadarData, false); mRadarSigns = 0; }   // (its lines and signs: read anew now and then)
            mRadarData.Her = her; mRadarData.HerYaw = p.Yaw; mRadarData.LookYaw = context.World.MainCamera.Yaw;
            mRadarData.Flying = p.TraversalMode == DoorwaysPlayerTraversalMode::Flight;
            mRadarData.Pinned = mPinned; mRadarData.Pin = mPin;
            AscentMap::Radar radar;
            radar.R = radarR; radar.X = RadarLeft * s + radarR; radar.Y = RadarTop * s + radarR; radar.S = s;
            radar.Reach = mRadarReach >= 1 ? mRadarReach : RadarReachOnFoot; radar.NorthUp = radarMode == 1;
            if (mCreaturesOn)
                for (const auto& look : mCreatures.MountainLooks())
                {   // the creatures awake, where they are
                    if (look.Dying) continue;
                    const bool boss = look.Group >= 0 && look.Group < static_cast<int>(mMap.Placements.size()) && mMap.Placements[static_cast<size_t>(look.Group)].Boss;
                    radar.Creatures.push_back({look.Pos, look.Group, boss});
                }
            float least = 1e9f;
            for (const auto& n : mMap.Nests)   // the next Eagle Nest up the way
                if (n.Station > mReached && n.Along < least) { least = n.Along; radar.HasNest = true; radar.Nest = n.P; }
            mChart.DrawRadar(ui, mRadarData, radar);
        }
        const bool pinLine = mPinned || mPinReached > 0;
        const float panelTall = (pinLine ? 76 : 54) * s;
        ui.Rect(14 * s, panelTop, 330 * s, panelTall, {.015f, .025f, .04f, .7f});
        ui.Text(line.str(), 24 * s, panelTop + 6 * s, title, Palette::Gold);
        if (radarOn)
        {   // (how far round her the radar shows: to its glass's edge)
            const std::wstring reach = L"RADAR  " + std::to_wstring(static_cast<int>(std::lround((mRadarReach >= 1 ? mRadarReach : RadarReachOnFoot) / 10.f)) * 10) + L" m";
            ui.Text(reach, (14 + 330 - 10) * s - ui.Width(reach, tiny), panelTop + 10 * s, tiny, Palette::Dim);
        }
        ui.Text(place + (mMap.AirNow[0] ? std::wstring(L"   |   ") + mMap.AirNow : L""), 24 * s, panelTop + 30 * s, body, Palette::Ink);
        if (pinLine)
        {   // her pin: how far it is over the ground, and how much higher or lower than she is
            std::wstring words = L"PIN   she is there";
            if (mPinned)
                words = L"PIN   " + metres(pinFlat) + L"   |   " + (pinUp > .5f ? metres(pinUp) + L" higher" : pinUp < -.5f ? metres(pinUp) + L" lower" : std::wstring(L"as high as she is"));
            ui.Text(words, 24 * s, panelTop + 52 * s, body, Palette::GoldLight);
        }

        // the height ruler at the right: the checkpoints and where she is
        const float top = 90 * s, bottom = ui.H - 90 * s, x = ui.W - 30 * s;
        const auto at = [&](float y) { return bottom - (bottom - top) * std::clamp(y / std::max(mMap.Summit, 1.f), 0.f, 1.03f); };
        ui.Rect(x - 2 * s, top, 4 * s, bottom - top, {.02f, .03f, .05f, .6f});
        for (size_t i = 0; i < mMap.Stations.size(); ++i)
            if (mMap.Stations[i].Checkpoint)
                ui.Rect(x - 7 * s, at(mMap.Stations[i].P.y) - 1 * s, 14 * s, 2 * s, static_cast<int>(i) == mMap.Checkpoint ? Palette::Gold : Palette::Dim);
        ui.Rect(x - 11 * s, at(p.Position.y) - 2 * s, 22 * s, 4 * s, Palette::Soul);

        // (no words hang over the way any more: the nests and where the road needs wings were titled in the world until
        // 2026-11-22; the owner: "no titles on roads ... leave it visible on M map". The M view still names the nests.)

        {   // her window (I), under where she is (0.5.5: her potions are by her health now, NyxaraHud; her crystals are gone)
            const float py = panelTop + panelTall + 8 * s, kh = 20 * s, ix = 34 * s;
            ui.Rect(14 * s, py, 92 * s, 34 * s, {.015f, .025f, .04f, .7f});
            ui.Key(Ui::KeyLabel(L"I", 'I'), ix, py + 7 * s, kh, Palette::White);
            ui.Text(L"GEAR", ix + 14 * s, py + 10 * s, tiny, Palette::Dim);
        }
        if (NestAt(p.Position) > 0 && !mGrowthOpen)
        {   // in a nest: H saves
            const float y = ui.H * .70f, kh = 26 * s;
            const std::wstring words = NestAt(p.Position) == mSavedNest ? L"SAVE AGAIN AT THIS EAGLE NEST" : L"SAVE AT THIS EAGLE NEST";
            const float kw = ui.KeyWidth(L"H", kh), w = kw + 10 * s + ui.Width(words, body);
            const float left = ui.W * .5f - w * .5f;
            ui.Rect(left - 12 * s, y - 6 * s, w + 24 * s, kh + 12 * s, {.015f, .025f, .04f, .75f});
            ui.Key(L"H", left + kw * .5f, y, kh, Palette::GoldLight);
            ui.Text(words, left + kw + 10 * s, y + (kh - ui.Height(body)) * .5f, body, Palette::Ink);
        }
        if (mRidePromptFade > 0 && !mGrowthOpen)
        {   // by her horse: what G does (NyxaraKit::RidePrompt), as a nest's H is shown; under it if she is in a nest too
            const float a = mRidePromptFade, kh = 26 * s, y = ui.H * .70f + (NestAt(p.Position) > 0 ? kh + 18 * s : 0.f);
            const wchar_t* g = Ui::KeyLabel(L"G", 'G');
            const float kw = ui.KeyWidth(g, kh), w = kw + 10 * s + ui.Width(mRidePrompt, body);
            const float left = ui.W * .5f - w * .5f;
            ui.Rect(left - 12 * s, y - 6 * s, w + 24 * s, kh + 12 * s, {.015f, .025f, .04f, .75f * a});
            ui.Key(g, left + kw * .5f, y, kh, Palette::GoldLight.Fade(a));
            ui.Text(mRidePrompt, left + kw + 10 * s, y + (kh - ui.Height(body)) * .5f, body, Palette::Ink.Fade(a));
        }
        if (mSavedMark > 0)
        {   // saved: a gold word under the notice
            const float a = std::clamp(mSavedMark, 0.f, 1.f);
            ui.Centered(L"SAVED", ui.W * .5f, ui.H * .62f, big, Palette::GoldLight.Fade(a));
        }

        {   // the boss she fights: its name and its health, at the top in the middle (right of the radar in a small
            // window with a large interface, narrower if it must)
            std::wstring name; float health = 0;
            if (mCreaturesOn && mCreatures.MountainBoss(name, health))
            {
                const float clear = radarOn ? (RadarLeft + 20) * s + 2 * radarR : 0.f;
                const float bw = (std::min)(520 * s, ui.W - 44 * s - clear), bx = (std::max)((ui.W - bw) * .5f, clear), by = 44 * s;
                ui.Rect(bx - 8 * s, by - 28 * s, bw + 16 * s, 46 * s, {.015f, .025f, .04f, .75f});
                ui.Centered(name, bx + bw * .5f, by - 24 * s, title, Palette::Gold);
                ui.Bar(bx, by, bw, 10 * s, health, Palette::Red, 0, true);
            }
        }

        // a notice in the middle, under the top; clear of the radar at the top left (in a small window with a large
        // interface its line would run over it: it goes right of it then, smaller if it must)
        if (mNotice > 0)
        {
            const float a = std::clamp(mNotice, 0.f, 1.f), y = ui.H * .16f;
            const float wide = (std::max)(ui.Width(mNoticeTitle, big), ui.Width(mNoticeLine, body));
            const float left = radarOn && y < RadarTop * s + 2 * radarR ? (RadarLeft + 12) * s + 2 * radarR : 0.f;
            float cx = ui.W * .5f, fit = 1;
            if (left > 0 && cx - wide * .5f < left)
            {
                fit = std::clamp((ui.W - 44 * s - left) / (std::max)(1.f, wide), .6f, 1.f);
                cx = (std::max)(cx, left + wide * fit * .5f);
            }
            ui.Centered(mNoticeTitle, cx, y, big * fit, Palette::Gold.Fade(a));
            ui.Centered(mNoticeLine, cx, y + 30 * s * fit, body * fit, Palette::Ink.Fade(a));
        }
        if (mGrowthFade > 0)
        {   // her window (I): her gear (AscentGrowth)
            AscentGrowth::View v;
            v.Now = mGrowth; v.Fade = mGrowthFade; v.Flash = mGrowthFlash;
            v.PotionHeal = PotionHeal; v.AtNest = NestAt(p.Position) > 0; v.SoulFill = NyxaraHud().SoulFill;
            for (int e = 0; e < 3; ++e) std::copy(NyxaraHud().SoulColours[e][1], NyxaraHud().SoulColours[e][1] + 3, v.SoulColour[e]);
            AscentGrowth::Draw(ui, v);
        }
        DrawMenu(ui);
        Settings::Draw(ui, mFocused, false);
        return true;
    }

    // Her menu (Esc): the road's panel (Journey::DrawPause), with the climb's rows.
    void EaglesAscentGame::DrawMenu(Ui& ui) const
    {
        if (mMenuFade <= 0) return;
        using namespace Palette;
        const float S = ui.S, a = mMenuFade;
        constexpr float Width = 420, Row = 46, Gap = 5, Pad = 16, Head = 96, Foot = 44, Tiny = 1.55f, Small = 2.0f, Name = 2.6f;
        struct Entry { const wchar_t* Label; const wchar_t* Note; };
        const Entry entries[MenuRows] = {
            {L"Continue the climb", L""}, {L"Nyxara", L"wings, swords, armour"}, {L"The mountain", L"seen from outside"},
            {L"Settings", L"picture, sound, mouse"}, {L"Back to the last nest", L"her last nest"},
            {L"A new climb", L"forgets the save"}, {L"To the start screen", L"H saves at nests"},
            {L"Leave the game", L"H saves at nests"}};
        const float w = Width * S, h = (Head + MenuRows * (Row + Gap) + Foot) * S;
        const float x = (ui.W - w) * .5f, y = (ui.H - h) * .5f;
        ui.Rect(0, 0, ui.W, ui.H, Black.Fade(.5f * a));
        ui.Nine(HudArt::Panel, x, y, w, h, White.Fade(a));
        ui.SpacedCentered(L"CAUCASIAN EAGLE", x + w * .5f, y + 16 * S, Tiny * S, 4 * S, Gold.Fade(a));
        ui.Centered(L"The mountain waits", x + w * .5f, y + 34 * S, Name * S, Ink.Fade(a));
        ui.Centered(L"Nothing moves while this is open.", x + w * .5f, y + 66 * S, Tiny * S, Dim.Fade(a));
        float cy = y + Head * S;
        for (int i = 0; i < MenuRows; ++i)
        {
            const bool selected = i == mMenuRow, off = i == 5 && mMap.Nests.empty();
            const float cx = x + Pad * S, cw = w - 2 * Pad * S, ch = Row * S;
            if (mPaused) Pointer::Add(Pointer::PauseRow, i, cx, cy, cw, ch);
            ui.Rect(cx, cy, cw, ch, Well.Fade(a * (selected ? .92f : .55f)));
            const Color edge = selected ? GoldLight.Fade(a * (.75f + .25f * std::sin(ui.Time * 4))) : Gold.Fade(a * .25f);
            const float line = (selected ? 2 : 1) * S;
            ui.Rect(cx, cy, cw, line, edge); ui.Rect(cx, cy + ch - line, cw, line, edge);
            ui.Rect(cx, cy, line, ch, edge); ui.Rect(cx + cw - line, cy, line, ch, edge);
            ui.Icon(HudArt::Diamond, cx + 20 * S, cy + ch * .5f, (selected ? 13 : 9) * S, (selected ? GoldLight : Faint).Fade(a));
            const Color ink = off ? Faint : i >= 5 ? (selected ? Red : Dim) : (selected ? Ink : Dim);
            ui.Text(entries[i].Label, cx + 40 * S, cy + (ch - ui.Height(Small * S)) * .5f, Small * S, ink.Fade(a));
            ui.RightAligned(entries[i].Note, cx + cw - 14 * S, cy + (ch - ui.Height(Tiny * S)) * .5f, Tiny * S, (selected ? Dim : Faint).Fade(a));
            cy += (Row + Gap) * S;
        }
        ui.Centered(L"W  S  or the mouse      ENTER  take      ESC  back", x + w * .5f, cy + 10 * S, Tiny * S, Dim.Fade(a));
    }

    // The placing model's creatures on their lines (Journey::SetMountainLines): the way is line 0, its points every
    // TrailStep m; each cave with creatures in it is a line of its own, measured along it as the placing model measures
    // it. The creatures of a group stand round its place: the first in the middle, the others to either side across the
    // way and a step behind, no farther out than the way (WayHalf) keeps them.
    // What used to wait for the climb's first frame (EaglesAscentGame.h: ReadyAtStart)
    void EaglesAscentGame::ReadyAtStart(DoorwaysGameHost& host)
    {
        auto& world = host.World;
        if (!world.RuntimeScene || !world.RuntimeScene->Loaded) return;
        BeginLoadingStep("ascent: places");
        if (mCreaturesOn && !mAroundPlaced) { PlaceAroundNow(host); LoadMark("ready: the groups around the way placed, the steep walls found"); }
        else
        {   // (no creatures: the steep walls and her flying body's solid found all the same, before her first step)
            if (GameSession().SteepGroundBlocks) PrepareDoorwaysRuntimeSceneSteepGround(*world.RuntimeScene);
            if (GameSession().FlightBodyRadius > 0) PrepareDoorwaysRuntimeSceneFlightSolid(*world.RuntimeScene);
            LoadMark("ready: the steep walls found");
        }
        if (mWaysideOn && !mWayside.Laid())
        {
            BeginLoadingStep("ascent: laying jars");
            mWayside.Lay(*world.RuntimeScene, mMap);
            mWayside.Restore(mSavedJars, mSavedLeft);
            char line[160]; std::snprintf(line, sizeof line, "[EAGLES ASCENT] %zu clay jars laid.\n", mWayside.Jars().size());
            OutputDebugStringA(line);
            if (mTrace) Evidence(world, ("wayside_jars_" + std::to_string(mWayside.Jars().size())).c_str());
            LoadMark("ready: the jars laid");
        }
        if (mSoulsOn && !mStanding.Laid()) { BeginLoadingStep("ascent: laying souls"); LaySouls(world); }
        BeginLoadingStep("ascent: last");
        if (mFolkOn && !mFolk.Placed()) { mFolk.Update(world, mMap, 0.f); LoadMark("ready: the townspeople placed"); }
        if (mGearShown != mGrowth.Gear) { ShowGear(host); LoadMark("ready: her gear's look"); }
    }

    // The groups around the way on the ground (EaglesAscent::PlaceAround), the engine's steep walls and her flying body's
    // solid found, the creatures on their lines again (EaglesAscentGame.h: PlaceAroundNow)
    void EaglesAscentGame::PlaceAroundNow(DoorwaysGameHost& host)
    {
        auto& world = host.World;
        mAroundReport.clear();
        mMap.PlaceAround(*world.RuntimeScene, &mAroundReport);
        mAroundPlaced = true;
        // and the engine's steep walls found now, before her first step (0.4 s on this map)
        if (GameSession().SteepGroundBlocks) PrepareDoorwaysRuntimeSceneSteepGround(*world.RuntimeScene);
        if (GameSession().FlightBodyRadius > 0) PrepareDoorwaysRuntimeSceneFlightSolid(*world.RuntimeScene);   // (and her flying body's)
        StartCreatures();
        int placed = 0, groups = 0;
        for (const auto& pl : mMap.Placements) if (pl.Around) { ++groups; if (!pl.Spur.empty()) ++placed; }
        char line[160]; std::snprintf(line, sizeof line, "[EAGLES ASCENT] %d of %d groups around the way placed.\n", placed, groups);
        OutputDebugStringA(line);
        if (mTrace) Evidence(world, ("around_placed_" + std::to_string(placed) + "_of_" + std::to_string(groups)).c_str());
    }

    // Her gear's look (NyxaraLooks), and its light on her attacks (NyxaraKit): at the start, a gear given, back to the save
    void EaglesAscentGame::ShowGear(DoorwaysGameHost& host)
    {
        int example = 0, tier = 0, theme = 0, level = 0;
        AscentGrowth::GearLook(mGrowth.Gear, example, tier);
        AscentGrowth::GearStyle(mGrowth.Gear, theme, level);
        if (mLooksOn)
        {
            const int tiers[AscentGrowth::ItemCount] = {tier, tier, tier};
            std::string why;
            if (!NyxaraLooks::Apply(host.Render, host.WorldRender, example, tiers, why)) OutputDebugStringA(("[EAGLES ASCENT] her look: " + why + "\n").c_str());
        }
        GetNyxaraKit().SetTrialTheme(theme, level);
        if (mFlairOn)
        {   // her gear's flair (her three in one, the Character Lab's 7th: AscentGrowth::GearFlair), and the combo that is its own
            int flairGear = 0, style = 0; bool own = false, plain = false;
            AscentGrowth::GearFlair(mGrowth.Gear, flairGear, style, own, plain);
            if (mFlairThird || (mFlairBlue && plain)) style = 2;   // (to compare: each gear's third; as she set out, SKY WHEEL in her own blue)
            GetNyxaraKit().SetFlair(flairGear, style, own, plain && !mFlairBlue);
            GetNyxaraKit().SetAttackCombo(NyxaraKit::FlairCombo(flairGear, style));
        }
        mGearShown = mGrowth.Gear;
        if (mTrace) Evidence(host.World, ("gear_" + std::to_string(mGrowth.Gear)).c_str());
    }

    namespace
    {
        // Whether a point is within c of a tower's stair as testing/MapLab/towerinside.py draws it: of its steps, from the line
        // of their noses down to their underside (TowerStepUnder under the line of their fronts' feet), or of its top floor's
        // slab (TowerTopSlab thick, at the top floor's height, but over the stair's last TowerHeadroom m: its opening); c
        // round the axis as well (c / r). Out of its shaft, no; its newel and its lining are not looked at (they have
        // collision).
        bool NearTowerStair(const EaglesAscent::TowerStair& t, float x, float y, float z, float c)
        {
            const float rise = t.Rise(), dx = x - t.X, dz = z - t.Z, r = std::hypot(dx, dz);
            if (rise <= 0 || t.Turn <= 0 || r > t.R) return false;
            const float alpha = XM_2PI * rise / t.Turn, perTurn = t.Turn / rise;   // (a step's angle; steps a turn)
            float turned = std::remainder(std::atan2(dx, dz) - t.Start, XM_2PI);
            if (turned < 0) turned += XM_2PI;
            const float u0 = turned / alpha, du = c / (std::max)(r, .05f) / alpha, steps = static_cast<float>(t.Steps);
            const float floorEnd = steps + perTurn - TowerHeadroom / rise;   // (the top floor: from the stair's end round to its opening)
            const int m0 = static_cast<int>(std::floor(((y - t.Floor) / rise - u0) / perTurn));
            for (int m = m0 - 1; m <= m0 + 2; ++m)
            {
                const float u = u0 + static_cast<float>(m) * perTurn;   // (steps from the first step's front at this angle, a turn apart)
                if (u < -du) continue;
                if (u < steps + du)
                {
                    if (y >= t.Floor + (u - du) * rise - TowerStepUnder - c && y <= (std::min)(t.Floor + (u + du + 1) * rise, t.Top) + c)
                        return true;
                }
                else if (u < floorEnd + du && y >= t.Top - TowerTopSlab - c && y <= t.Top + c) return true;
            }
            return false;
        }
    }

    // The towers' stairs (EaglesAscentGame.h: TowerStairs)
    void EaglesAscentGame::TowerStairs(DoorwaysGameHost& host, float dt, bool allowed)
    {
        auto& world = host.World; auto& p = world.MainPlayer; auto& session = GameSession(); auto& cam = world.MainCamera;
        auto& kit = GetNyxaraKit();
        const XMFLOAT3 drawn = Doorways::DoorwaysPlayerDrawnPosition(p);   // where she is drawn (Player::DrawnOffset): the view's way round her, below
        const bool flying = p.TraversalMode == DoorwaysPlayerTraversalMode::Flight;
        const bool carried = kit.Riding() || kit.SoulState() == 1 || kit.SoulState() == 3;   // (on a horse; her soul throwing her, pulling her back)
        int in = -1;
        if (!flying && !carried)
            for (size_t i = 0; i < mMap.TowerStairs.size(); ++i)
            {
                const auto& t = mMap.TowerStairs[i];
                const float dx = p.Position.x - t.X, dz = p.Position.z - t.Z;
                if (dx * dx + dz * dz < t.R * t.R && p.Position.y > t.Floor - .6f && p.Position.y < t.Ceiling) { in = static_cast<int>(i); break; }
            }
        if (in != mTowerIn)
        {
            if (mTowerIn >= 0)
            {   // out of it: the camera's distance as it was (the engine lets it out at its own pace; its pivot eased back,
                // below), but its way out held short of the stair and its near plane kept while it is in the shaft (below)
                session.CameraLiftUnder = mTowerLiftWas;
                if (mTowerFollowWas > 0) cam.FollowDistance = mTowerFollowWas;
                mTowerLeft = mTowerIn;
            }
            if (in >= 0)
            {   // (coming back in as she leaves: the camera's distance and near plane outside as they were)
                if (mTowerLeft < 0) { mTowerFollowWas = cam.FollowDistance; mTowerNearWas = cam.NearZ; }
                mTowerLiftWas = session.CameraLiftUnder; cam.NearZ = TowerNearZ; mTowerLeft = -1;
            }
            mTowerIn = in; mTowerOnStair = false; mTowerWay = 0;
        }
        float sideWant = 0, wantOut = 0;
        if (in >= 0)
        {
            const auto& t = mMap.TowerStairs[static_cast<size_t>(in)];
            const float dx = p.Position.x - t.X, dz = p.Position.z - t.Z;
            const float r = std::hypot(dx, dz), a = std::atan2(dx, dz);
            // (and where she is drawn round it: the view, and she with it, go round as she is drawn, below. Until 2026-12-01 as
            // the engine's slices of 1/60 s put her: at 120 frames a second and more they went round only on the frames that
            // moved her, two degrees at a time, and the whole picture turned in jerks)
            const float seenX = drawn.x - t.X, seenZ = drawn.z - t.Z, seenR = std::hypot(seenX, seenZ), seenA = std::atan2(seenX, seenZ);
            const float yawWas = p.Yaw; bool traceW = false; int traceUp = -1;   // (the tower test's trace, below)
            // where she is on the stair: the turn of it nearest her feet, at her angle round it
            float turned = std::remainder(a - t.Start, XM_2PI);
            if (turned < 0) turned += XM_2PI;
            turned += XM_2PI * std::round((p.Position.y - t.Floor - .5f * t.Rise() - t.Turn * turned / XM_2PI) / t.Turn);
            const float sweep = t.Sweep();
            const bool onStair = r > t.Newel && turned > -.12f && turned < sweep + .05f &&
                                 std::abs(p.Position.y - t.At(std::clamp(turned, 0.f, sweep))) < .9f;
            const float went = mTowerOnStair && onStair ? std::clamp(std::remainder(seenA - mTowerAngle, XM_2PI), -.5f, .5f) : 0.f;
            mTowerOnStair = onStair; mTowerAngle = seenA;
            mTowerOff = onStair ? 0.f : mTowerOff + dt;
            if (mTowerOff > .3f) mTowerWay = 0;
            const float line = t.Newel + TowerLine * (t.R - t.Newel);   // (her line up it)
            bool going = false;
            if (onStair)
            {
                cam.Yaw = std::remainder(cam.Yaw + went, XM_2PI);         // the view goes round with her
                const bool played = session.Unattended && session.ScriptedAlongFacing;
                // (the desktop's keys only when no test plays the game: as Press; a test's run has the game's input whatever
                // window has the focus, and a key held in another window had stopped the stair turning her)
                const bool desk = allowed && !session.Unattended;
                const bool keyW = (desk && IsDoorwaysKeyDown('W')) || (played && session.ScriptedMove == 'W');
                const bool keyS = (desk && IsDoorwaysKeyDown('S')) || (played && session.ScriptedMove == 'S');
                going = keyW != keyS && kit.SpeedScale() > 0;
                traceW = keyW;
                if (!keyW && !keyS) mTowerWay = 0;
                if (going)
                {   // she is turned along the stair, up it or down it as she faces as she sets off (stepping back, S, the other
                    // way; kept while that key is held: a frame finding her facing across it does not turn her round): round
                    // it by the chord of a frame's step, and back toward her line within a metre or so
                    const float speed = std::hypot(p.ActualVelocity.x, p.ActualVelocity.z);
                    // (her step: the engine's slice of 1/60 s at the least, 2026-12-01; a frame's time at 120 frames a second
                    // and more was a fraction of it, and she went round wide of her line)
                    const float chord = .5f * speed * (std::max)(dt, 1.f / 60.f) / (std::max)(r, .3f);
                    const float back = std::clamp(1.2f * (r - line), -.5f, .5f);
                    const float up = a + XM_PIDIV2 + back + chord, down = a - XM_PIDIV2 - back - chord;
                    const bool facesUp = std::cos(p.Yaw - (a + XM_PIDIV2)) >= 0;
                    traceUp = facesUp ? 1 : 0;
                    const int key = keyW ? 'W' : 'S';
                    if (mTowerWay == 0 || mTowerKey != key) { mTowerWay = (keyW ? facesUp : !facesUp) ? 1 : -1; mTowerKey = key; }
                    const float way = mTowerWay > 0 ? up : down;
                    const float face = keyW ? way : way + XM_PI;
                    p.Yaw = std::remainder(p.Yaw + went, XM_2PI);
                    p.Yaw = std::remainder(p.Yaw + std::remainder(face - p.Yaw, XM_2PI) * (std::min)(1.f, dt * 14), XM_2PI);
                    // going on (W), the view comes round behind her
                    if (keyW) cam.Yaw = std::remainder(cam.Yaw + std::remainder(p.Yaw - cam.Yaw, XM_2PI) * (1 - std::exp(-dt / .35f)), XM_2PI);
                }
                // the camera's place turned about her with the view (2026-12-01): the engine placed it before this update by
                // the view's yaw then (mViewYawPlaced), and the frame is drawn along the yaw the view has now; so turned by what
                // the view has turned since, about where she is drawn, less the turn of TowerViewLag as she goes round (the
                // place's lag at 30 frames a second), its place and the way it looks go together. Until now that lag was a
                // frame's turn: her place in the picture went with the frame rate, and at frames of uneven times it shook
                const float viewTurn = std::remainder(cam.Yaw - mViewYawPlaced, XM_2PI);
                const float viewLag = dt > 1e-5f ? std::clamp(went / dt * TowerViewLag, -TowerViewLagMost, TowerViewLagMost) : 0.f;
                if (const float swing = viewTurn - viewLag; std::abs(viewTurn) < .5f && swing != 0)
                {
                    const float vx = cam.Position.x - drawn.x, vz = cam.Position.z - drawn.z, cs = std::cos(swing), sn = std::sin(swing);
                    cam.Position.x = drawn.x + vx * cs + vz * sn; cam.Position.z = drawn.z - vx * sn + vz * cs;
                }
            }
            // her pace: round the stair at most TowerTurnRate a second (Shift TowerTurnRun, Ctrl TowerTurnWalk); on its floors
            // at most TowerRoomSpeed (her jog is 9.6 m/s, the room 2.7 to 5 m across)
            const float reach = (std::max)(r, line);
            const float most = onStair ? TowerTurnRate * reach : TowerRoomSpeed;
            const float mostRun = onStair ? TowerTurnRun * reach : TowerRoomSpeed * 1.3f;
            p.MoveSpeed = (std::min)(p.MoveSpeed, most);
            if (session.FastMultiplier > 1 && p.MoveSpeed > .01f) session.FastMultiplier = std::clamp(mostRun / p.MoveSpeed, 1.f, session.FastMultiplier);
            session.SlowWalkSpeed = (std::min)(session.SlowWalkSpeed, onStair ? TowerTurnWalk * reach : TowerRoomSpeed * .6f);
            if (mTowerTest)
            {   // (testing: each frame in a shaft kept, the last 90; when, climbing with W held, the frame that decides her way
                // finds her facing down it after facing up it, they go to tower_flip.tsv by the log: what turned her)
                char row_[320];
                std::snprintf(row_, sizeof row_, "%.3f\t%d\t%.3f\t%.3f\t%.3f\t%.3f\t%.3f\t%.3f\t%.3f\t%d\t%d\t%d\t%d\t%.2f\t%.2f\t%.2f\t%.2f\t%d\t%s",
                              mClock, in, p.Position.y - t.Floor, r, turned, a, yawWas, p.Yaw, std::cos(yawWas - (a + XM_PIDIV2)),
                              onStair ? 1 : 0, going ? 1 : 0, traceW ? 1 : 0, traceUp, std::hypot(p.ActualVelocity.x, p.ActualVelocity.z),
                              p.ActualVelocity.y, p.MoveSpeed, kit.SpeedScale(), p.IsGrounded ? 1 : 0, kit.ShownClip().c_str());
                if (mTowerTrace.size() < 90) mTowerTrace.emplace_back(row_); else mTowerTrace[mTowerTraceAt % 90] = row_;
                ++mTowerTraceAt;
                if (traceUp >= 0 && mTowerStep == 4)
                {
                    if (traceW && mTowerWasUp && traceUp == 0)
                    {
                        std::ofstream f(std::filesystem::path(mLog).parent_path() / "tower_flip.tsv", std::ios::app);
                        f << "flip\ttower " << in << " at " << mClock << " s\n"
                          << "clock\ttower\tup_m\tr\tturned\ta\tyaw_was\tyaw\tfacing_up\ton\tgoing\tw\tup\tspeed\tvy\tmove\tpace\tgrounded\tclip\n";
                        const size_t n = mTowerTrace.size();
                        for (size_t k = 0; k < n; ++k) f << mTowerTrace[(mTowerTraceAt + k) % n] << '\n';
                    }
                    mTowerWasUp = traceUp == 1;
                }
                else if (mTowerStep != 4) mTowerWasUp = true;
            }
            // the camera: behind her and over her, inside the shaft (as far across as the newel and the lining let it), the
            // ground behind her not raising it; going up or down the stair the view eases down to it (TowerPitch), and in the
            // shaft it is kept within TowerPitchLeast..TowerPitchMost; out of the stair (below)
            const float pivotR = t.Newel + .35f, room = t.R - .3f;
            const float across = std::clamp(std::sqrt((std::max)(0.f, room * room - pivotR * pivotR)), .8f, TowerCamera);
            if (going) cam.Pitch += (TowerPitch - cam.Pitch) * (1 - std::exp(-dt / .5f));
            cam.Pitch += (std::clamp(cam.Pitch, TowerPitchLeast, TowerPitchMost) - cam.Pitch) * (1 - std::exp(-dt / .3f));
            const float behind = (std::min)(TowerCamera, across / (std::max)(.5f, std::cos(cam.Pitch)));
            cam.FollowDistance += (behind - cam.FollowDistance) * (1 - std::exp(-dt / .2f));
            wantOut = behind;
            session.CameraLiftUnder = 0;
            if (seenR > 1e-3f) sideWant = (std::max)(0.f, seenR - pivotR) * ((-std::cos(cam.Yaw) * seenX + std::sin(cam.Yaw) * seenZ) / seenR);   // (as she is drawn)
        }
        // leaving it: until she is well away and the camera out of its shaft, the camera's way out held short of its stair
        // (below) and its near plane kept while the camera is in the shaft (2026-11-30: put back at once, it cut the steps
        // at the door); then the near plane and the distance as they were outside
        const EaglesAscent::TowerStair* left = nullptr;
        if (in < 0 && mTowerLeft >= 0)
        {
            const auto& t = mMap.TowerStairs[static_cast<size_t>(mTowerLeft)];
            const bool camIn = std::hypot(cam.Position.x - t.X, cam.Position.z - t.Z) < t.R + .3f && cam.Position.y > t.Floor - 1 &&
                               cam.Position.y < t.Ceiling + 1;
            const float herR = std::hypot(p.Position.x - t.X, p.Position.z - t.Z);
            if (!camIn && (herR > t.R + 3 * TowerCamera || p.Position.y > t.Ceiling + 3 || p.Position.y < t.Floor - 3))
            {
                if (mTowerNearWas > 0) cam.NearZ = mTowerNearWas;
                if (mTowerFollowWas > 0) cam.FollowDistance = mTowerFollowWas;
                mTowerFollowWas = mTowerNearWas = -1; mTowerLeft = -1;
            }
            else
            {
                if (mTowerNearWas > 0) cam.NearZ = camIn ? TowerNearZ : mTowerNearWas;
                if (mTowerFollowWas > 0) cam.FollowDistance = mTowerFollowWas;   // (each frame, then held short below)
                left = &t;
            }
        }
        // the camera's pivot moved toward the newel along the camera's right (CameraSideOffset), eased in and out
        if (in >= 0 || mTowerSide != 0)
        {
            mTowerSide += (sideWant - mTowerSide) * (1 - std::exp(-dt / .15f));
            if (in < 0 && std::abs(mTowerSide) < .002f) mTowerSide = 0;
            session.CameraSideOffset = mTowerSide;
        }
        // her height as the engine's camera follows it (CameraController::UpdateFollow: eased by CameraPivotSmoothing, in the
        // air four times faster, at most CameraPivotLagMost from hers; anew after a jump of 3 m), from where she is drawn
        // (Player::DrawnOffset), as it follows her
        if (session.CameraPivotSmoothing > 0 && mTowerPivotSet && dt > 0 && std::abs(drawn.y - mTowerPivotY) <= 3)
        {
            mTowerPivotY += (drawn.y - mTowerPivotY) * (1 - std::exp(-dt / (session.CameraPivotSmoothing * (p.IsGrounded ? 1.f : .25f))));
            if (session.CameraPivotLagMost > 0)
                mTowerPivotY = std::clamp(mTowerPivotY, drawn.y - session.CameraPivotLagMost, drawn.y + session.CameraPivotLagMost);
        }
        else mTowerPivotY = drawn.y;
        mTowerPivotSet = true;
        // the camera out of the stair: its way out from its pivot (where the engine will put it: CameraPivotHeight over her
        // height as it follows it, CameraSideOffset along the view's right; the orbit's pitch at most CameraOrbitMaxPitch)
        // held where it would come within TowerCameraClear of the stair as drawn (NearTowerStair: neither the steps' nor the
        // top floor's underside has collision), but no nearer her than TowerCameraLeast; its pivot raised (the kit sets its
        // height each frame, in its Update just before this: this is added to it) as far as TowerPivotLift, in fifths, as
        // lets its way out reach the whole distance wanted clear of the stair (the fire towers, their turns taller; the turn
        // over her leaves the others none), eased in and out
        const EaglesAscent::TowerStair* tower = in >= 0 ? &mMap.TowerStairs[static_cast<size_t>(in)] : nullptr;
        const float sy = std::sin(cam.Yaw), cy = std::cos(cam.Yaw);
        const float orbit = (std::min)(cam.Pitch, session.CameraOrbitMaxPitch), sp = std::sin(orbit), cp = std::cos(orbit);
        const float px = drawn.x + cy * session.CameraSideOffset, pz = drawn.z - sy * session.CameraSideOffset;
        const auto clearOut = [&](const EaglesAscent::TowerStair& stair, float pivotY, float most)
        {   // (how far out from a pivot that high the camera's way stays clear of the stair, up to most)
            float clear = 0;
            const int samples = static_cast<int>(std::ceil(most / .05f));
            for (int k = 1; k <= samples; ++k)
            {
                const float d = (std::min)(.05f * static_cast<float>(k), most);
                if (NearTowerStair(stair, px - cp * sy * d, pivotY - sp * d, pz - cp * cy * d, TowerCameraClear)) break;
                clear = d;
            }
            return clear;
        };
        float pivotWant = 0;
        if (tower)
            for (int k = 5; k > 0; --k)
                if (const float lift = TowerPivotLift * static_cast<float>(k) / 5.f;
                    clearOut(*tower, mTowerPivotY + session.CameraPivotHeight + lift, wantOut) >= wantOut - .05f) { pivotWant = lift; break; }
        if ((tower || mTowerPivot != 0) && kit.Ready())
        {
            mTowerPivot += (pivotWant - mTowerPivot) * (1 - std::exp(-dt / .25f));
            if (!tower && mTowerPivot < .002f) mTowerPivot = 0;
            session.CameraPivotHeight += mTowerPivot;
        }
        if (const EaglesAscent::TowerStair* held = tower ? tower : left)
            cam.FollowDistance = (std::min)(cam.FollowDistance,
                                            (std::max)(clearOut(*held, mTowerPivotY + session.CameraPivotHeight, cam.FollowDistance), TowerCameraLeast));
        // near its floor the camera's way out held inside the shaft's lining (out through its door the view's turn brought
        // its jambs into it: GameConstants.h, TowerGlideDoorUp); while the camera is still out of the shaft the glide
        // brings it in (below)
        const auto liningBack = [&](const EaglesAscent::TowerStair& stair)
        {   // (how far back along the view from the pivot the camera's sphere stays inside the lining)
            const float qx = px - stair.X, qz = pz - stair.Z, qb = -(qx * sy + qz * cy);
            const float s = -qb + std::sqrt((std::max)(0.f, qb * qb - (qx * qx + qz * qz) + stair.R * stair.R));
            return (std::max)(TowerCameraLeast, s / (std::max)(cp, .2f) - CameraCollisionRadius - CameraCollisionSafety);
        };
        if (tower && std::abs(p.Position.y - tower->Floor) < TowerGlideDoorUp &&
            std::hypot(cam.Position.x - tower->X, cam.Position.z - tower->Z) < tower->R - .2f)
            cam.FollowDistance = (std::min)(cam.FollowDistance, liningBack(*tower));
        // gliding in at a tower (2026-11-30, the owner: "Glide it in at towers"; GameConstants.h: TowerGlideReach): on foot
        // near one, the distance the engine's camera will have next frame (it follows before this game's update) brought
        // in before anything can stand between the camera and her: its way out from its pivot looked along as the engine
        // will, and to each side of it and over and under it; eased in toward the nearest of those clear, out at the
        // engine's own pace, never past what is clear on the way itself. In a shaft only while the camera is out of it
        // (coming in at its door; over its top going down) or near its floor. What was wanted is put back first thing
        // next frame (Update: mTowerGlideSet).
        int atTower = -1;
        if (!flying && !carried && world.RuntimeScene && world.RuntimeScene->Loaded)
        {
            float closest = TowerGlideReach;
            for (size_t i = 0; i < mMap.TowerStairs.size(); ++i)
            {
                const auto& t = mMap.TowerStairs[i];
                const float off = std::hypot(p.Position.x - t.X, p.Position.z - t.Z) - t.R;
                if (off < closest && p.Position.y > t.Floor - 4 && p.Position.y < t.Top + 6) { closest = off; atTower = static_cast<int>(i); }
            }
            if (atTower >= 0 && in >= 0)
            {   // (in its shaft, under its open top: the camera too; but near its floor)
                const auto& t = mMap.TowerStairs[static_cast<size_t>(atTower)];
                if (std::hypot(cam.Position.x - t.X, cam.Position.z - t.Z) < t.R - .2f && cam.Position.y < t.Top &&
                    p.Position.y - t.Floor > TowerGlideDoorUp)
                    atTower = -1;
            }
        }
        const float yawTurn = dt > 0 && mTowerGlideYawSet ? std::remainder(cam.Yaw - mTowerGlideYaw, XM_2PI) / dt : 0.f;
        const float pitchTurn = dt > 0 && mTowerGlideYawSet ? (cam.Pitch - mTowerGlidePitch) / dt : 0.f;
        mTowerGlideYaw = cam.Yaw; mTowerGlidePitch = cam.Pitch; mTowerGlideYawSet = true; mTowerGlideRan = true;
        if (atTower != mTowerGlideAt || std::hypot(p.Position.x - mTowerGlideX, p.Position.z - mTowerGlideZ) > 3)
            mTowerGlide = -1;   // (another tower, or she was put elsewhere: anew from where the camera is)
        mTowerGlideAt = atTower; mTowerGlideX = p.Position.x; mTowerGlideZ = p.Position.z;
        if (atTower >= 0 && kit.Ready())
        {
            const float glideWant = cam.FollowDistance, glideY = mTowerPivotY + session.CameraPivotHeight;
            const XMFLOAT3 glidePivot{px, glideY, pz};
            const auto clearAt = [&](float yaw, float pitch)
            {   // (how far out from the pivot that way the camera is clear, the engine's query: up to what is wanted)
                const float ps = std::sin(pitch), pc = std::cos(pitch);
                const XMFLOAT3 to{px - pc * std::sin(yaw) * glideWant, glideY - ps * glideWant, pz - pc * std::cos(yaw) * glideWant};
                DoorwaysRuntimeCameraObstructionResult hit{};
                QueryDoorwaysRuntimeSceneCameraObstruction(*world.RuntimeScene, glidePivot, to, CameraCollisionRadius, CameraCollisionSafety, hit);
                return hit.Hit ? std::clamp(hit.ResolvedDistance, 0.f, glideWant) : glideWant;
            };
            const float onWay = clearAt(cam.Yaw, orbit);
            const float lead = std::clamp(yawTurn * TowerGlideLead, -TowerGlideYawMost, TowerGlideYawMost);
            const float tilt = std::clamp(pitchTurn * TowerGlideLead, -TowerGlidePitchMost, TowerGlidePitchMost);
            const auto orbitAt = [&](float pitch)
            {   // (an orbit's pitch as the engine's camera may have it)
                return std::clamp(pitch, (std::min)(session.CameraMinPitch, session.CameraOrbitMaxPitch), session.CameraOrbitMaxPitch);
            };
            const float yawOn = cam.Yaw + lead, pitchOn = orbitAt(orbit + tilt);
            float ahead = (std::min)({onWay, clearAt(cam.Yaw - TowerGlideYaw + (std::min)(lead, 0.f), pitchOn),
                                      clearAt(cam.Yaw + TowerGlideYaw + (std::max)(lead, 0.f), pitchOn),
                                      clearAt(yawOn, orbitAt(orbit + TowerGlidePitch + (std::max)(tilt, 0.f))),
                                      clearAt(yawOn, orbitAt(orbit - TowerGlidePitch + (std::min)(tilt, 0.f)))});
            {   // going in at its door (GameConstants.h: TowerGlideDoorDepth): toward her back; in the shaft near its floor,
                // while the camera is still out of it, no farther than its lining back along the view
                const auto& tg = mMap.TowerStairs[static_cast<size_t>(atTower)];
                const float gx = p.Position.x - tg.X, gz = p.Position.z - tg.Z, gr = std::hypot(gx, gz);
                if (std::abs(p.Position.y - tg.Floor) < TowerGlideDoorUp && gr > 1e-3f &&
                    std::hypot(cam.Position.x - tg.X, cam.Position.z - tg.Z) > tg.R - .2f)
                {
                    const bool front = std::abs(std::remainder(std::atan2(gx, gz) - tg.Yaw, XM_2PI)) < std::atan2(TowerGlideDoorHalf, gr);
                    const float goingIn = -(gx * p.ActualVelocity.x + gz * p.ActualVelocity.z) / gr;
                    if (in == atTower) ahead = (std::min)(ahead, liningBack(tg));
                    else if (front && gr < tg.R + TowerGlideDoorDepth && goingIn > TowerGlideDoorPace)
                        ahead = (std::min)(ahead, TowerCameraLeast + TowerGlideDoorBack * (std::max)(0.f, gr - tg.R));
                }
            }
            if (mTowerGlide < 0)
            {   // (anew: from where the camera is)
                const float hx = cam.Position.x - glidePivot.x, hy = cam.Position.y - glidePivot.y, hz = cam.Position.z - glidePivot.z;
                mTowerGlide = (std::min)(glideWant, std::sqrt(hx * hx + hy * hy + hz * hz));
            }
            if (ahead < mTowerGlide)
                mTowerGlide = (std::max)(mTowerGlide + (ahead - mTowerGlide) * (1 - std::exp(-dt / TowerGlideIn)), mTowerGlide - TowerGlideFastest * dt);
            else mTowerGlide += (ahead - mTowerGlide) * std::clamp(TowerGlideOut * dt, 0.f, 1.f);
            mTowerGlide = (std::min)({mTowerGlide, onWay, glideWant});
            if (mTowerGlide < glideWant - .01f) { mTowerGlideWas = glideWant; mTowerGlideSet = mTowerGlide; cam.FollowDistance = mTowerGlide; }
        }
        else mTowerGlide = -1;
    }

    // The camera's lock's test (CAUCASIAN_EAGLE_DEMO=19; EaglesAscentGame.h: LockTest)
    void EaglesAscentGame::LockTest(DoorwaysGameHost& host, float dt)
    {
        auto& world = host.World; auto& session = GameSession(); auto& p = world.MainPlayer; auto& cam = world.MainCamera; auto& kit = GetNyxaraKit();
        if (mClock < 3 || !world.RuntimeScene || !world.RuntimeScene->Loaded || mMap.Trail.empty()) return;
        host.Combat.RestorePlayerHealth(world, 10000);   // (she is kept whole)
        const auto table = std::filesystem::path(mLog).parent_path() / "lock.tsv";
        const auto off = [&] { return std::remainder(p.Yaw - cam.Yaw, XM_2PI); };   // rad the view is off her back
        const auto fault = [&](const char* why) { ++mLockBad; std::ofstream(table, std::ios::app) << "fault\t" << why << '\n'; };
        const auto row = [&](const char* name, std::initializer_list<std::pair<const char*, float>> values)
        {
            std::ofstream out(table, std::ios::app);
            out << name << std::fixed << std::setprecision(3);
            for (const auto& value : values) out << '\t' << value.first << '=' << value.second;
            out << '\n';
        };
        const auto picture = [&](const wchar_t* name) { if (!mTourShots.empty()) mHudShot = name; };
        // the mouse moved to the right at so many rad a second, as the engine makes it: the view turned, and the turn told
        const auto mouse = [&](float rate) { session.LookTurnedYaw = rate * dt; cam.Yaw = std::remainder(cam.Yaw + rate * dt, XM_2PI); };
        const auto finish = [&]
        {
            kit.SetCameraLock(-1); session.ScriptedMove = 0; session.ScriptedSteer = 0;
            const char* verdict = mLockBad == 0 ? "LOCK_PASS" : "LOCK_FAIL";
            std::ofstream(table, std::ios::app) << verdict << "\tbad=" << mLockBad << '\n';
            Evidence(world, verdict); mLockTest = false; PostQuitMessage(mLockBad == 0 ? 0 : 2);
        };
        enum : int { AtPlace, AtFree, AtLock, AtMouse, AtTurn, AtWalk, AtMove, AtFly, AtFlown, AtHorse, AtRide, AtFreeAgain };
        const auto go = [&](int next)
        {
            mLockStep = next; mLockClock = 0; mLockOnce = 0; mLockMost = 0; mLockTook = -1; mLockBusy = false;
            mLockHer = mLockView = 0; mLockHerWas = p.Yaw; mLockViewWas = cam.Yaw; mLockFrom = p.Position; mLockPitch = cam.Pitch;
        };
        if (mLockStep < 0)
        {   // on the way near its start, facing up it; the camera free
            std::ofstream(table, std::ios::trunc) << "step\twhat\n";
            const auto trailAt = [&](float along) { return mMap.Trail[static_cast<size_t>(std::clamp(along / EaglesAscent::TrailStep, 0.f, static_cast<float>(mMap.Trail.size() - 1)))]; };
            constexpr float Along = 30.f;
            const XMFLOAT3 before = trailAt(Along - 4.f), after = trailAt(Along + 4.f);
            mLockHome = trailAt(Along);
            if (float ground = mLockHome.y; Standable(*world.RuntimeScene, mLockHome, ground)) mLockHome.y = ground;
            Put(host, mLockHome, std::atan2(after.x - before.x, after.z - before.z));
            kit.SetCameraLock(0);
            go(AtPlace);
            return;
        }
        // played as a player plays: W and the turning keys by the session, her click by mLockKeys (down for a frame)
        session.ScriptedAlongFacing = true; session.ScriptedMove = 0; session.ScriptedSteer = 0; session.ScriptedFast = false;
        mLockKeys = {};
        mLockClock += dt;
        const float t = mLockClock;
        // how far she and the view have turned in this step, and how far off her back the view has been in it
        mLockHer += std::remainder(p.Yaw - mLockHerWas, XM_2PI); mLockHerWas = p.Yaw;
        mLockView += std::remainder(cam.Yaw - mLockViewWas, XM_2PI); mLockViewWas = cam.Yaw;
        mLockMost = (std::max)(mLockMost, std::abs(off()));
        if (mLockTook < 0 && std::abs(off()) < .05f) mLockTook = t;
        mLockBusy = mLockBusy || kit.Busy();
        const bool once = mLockOnce == 0;
        const auto about = [](float value, float want, float by) { return std::abs(value - want) <= by; };
        switch (mLockStep)
        {
        case AtPlace:   // on her feet; then the view put aside of her and higher, as a mouse might leave it
            if (t >= 1.f && p.IsGrounded) { cam.Yaw = p.Yaw - 1.2f; cam.Pitch = CameraPitch + .3f; go(AtFree); }
            else if (t >= 6.f) { fault("not_on_her_feet"); finish(); }
            return;
        case AtFree:    // free, as ever: D turns her a quarter round and the view stays; the mouse turns the view and she stays
            if (t < .5f) session.ScriptedSteer = 1;
            if (t >= .6f && t < .9f) mouse(1.5f);
            if (t >= 1.2f && once)
            {
                mLockOnce = 1;
                row("free", {{"her_turned", mLockHer}, {"view_turned", mLockView}, {"off_her_back", off()}});
                if (!about(mLockHer, XM_PIDIV2, .15f)) fault("free_her_turn");            // (D alone: half a turn a second)
                if (!about(mLockView, .45f, .06f)) fault("free_view_turn");               // (the mouse alone)
                if (kit.CameraLockOn()) fault("free_not_free");
                picture(L"lock_1_free");
            }
            if (t >= 1.5f) { kit.SetCameraLock(1); go(AtLock); }
            return;
        case AtLock:    // locked: the view comes round behind her; its height is left alone
            if (t >= 2.f && once)
            {
                mLockOnce = 1;
                row("locked", {{"her_turned", mLockHer}, {"view_turned", mLockView}, {"behind_her_after_s", mLockTook}, {"off_her_back", off()}, {"pitch_moved", cam.Pitch - mLockPitch}});
                if (std::abs(off()) > .03f) fault("locked_view_not_behind_her");
                if (mLockTook < 0 || mLockTook > 1.6f) fault("locked_view_slow_round");
                if (std::abs(mLockHer) > .02f) fault("locked_she_turned");                // (it is the view that comes to her)
                if (std::abs(cam.Pitch - mLockPitch) > .005f) fault("locked_view_height_moved");
                if (!kit.CameraLockOn()) fault("locked_not_locked");
                picture(L"lock_2_locked");
            }
            if (t >= 2.3f) go(AtMouse);
            return;
        case AtMouse:   // the mouse turns her, and the view with her
            if (t >= .2f && t < .7f) mouse(2.f);
            if (t >= 1.2f && once)
            {
                mLockOnce = 1;
                row("mouse", {{"her_turned", mLockHer}, {"view_turned", mLockView}, {"most_off_her_back", mLockMost}, {"off_her_back", off()}});
                if (!about(mLockView, 1.f, .08f)) fault("mouse_view_turn");
                if (!about(mLockHer, 1.f, .08f)) fault("mouse_did_not_turn_her");
                if (mLockMost > .2f) fault("mouse_view_left_her_back");
                if (std::abs(off()) > .03f) fault("mouse_view_not_behind_her");
            }
            if (t >= 1.3f) go(AtTurn);
            return;
        case AtTurn:    // A turns her half round: the view goes with her, never far off her back
            if (t < 1.f) session.ScriptedSteer = -1;
            if (t >= 1.9f && once)
            {
                mLockOnce = 1;
                row("turned", {{"her_turned", mLockHer}, {"view_turned", mLockView}, {"most_off_her_back", mLockMost}, {"off_her_back", off()}});
                if (!about(mLockHer, -XM_PI, .2f)) fault("turn_her_turn");
                if (std::abs(mLockView - mLockHer) > .06f) fault("turn_view_did_not_go_with_her");
                if (mLockMost > .6f) fault("turn_view_fell_behind");
            }
            if (t >= 2.f) go(AtWalk);
            return;
        case AtWalk:    // W and the mouse: she goes where it turns her
            if (t < .8f) session.ScriptedMove = 'W';
            if (t >= .1f && t < .6f) mouse(-1.6f);
            if (t >= 1.6f && once)
            {
                mLockOnce = 1;
                const float went = std::hypot(p.Position.x - mLockFrom.x, p.Position.z - mLockFrom.z);
                row("walked", {{"went_m", went}, {"her_turned", mLockHer}, {"view_turned", mLockView}, {"most_off_her_back", mLockMost}, {"off_her_back", off()},
                               {"her_dy", p.Position.y - mLockFrom.y}});
                if (went < 1.5f) fault("walk_she_did_not_go");
                if (!about(mLockHer, -.8f, .1f)) fault("walk_mouse_did_not_turn_her");
                if (!about(mLockView, -.8f, .1f)) fault("walk_view_turn");
                if (mLockMost > .2f) fault("walk_view_left_her_back");
                if (p.Position.y - mLockFrom.y < -3) fault("she_fell");
            }
            if (t >= 1.7f) go(AtMove);
            return;
        case AtMove:    // the mouse during a move of hers (a click): the view turns with it at once, and she faces it as it ends
            if (t >= .2f && once) { mLockKeys.Lmb = true; mLockOnce = 1; }
            if (t >= .25f && t < .55f) mouse(2.f);
            if (t >= 1.8f && mLockOnce == 1)
            {
                mLockOnce = 2;
                row("move", {{"played", mLockBusy ? 1.f : 0.f}, {"her_turned", mLockHer}, {"view_turned", mLockView}, {"off_her_back", off()}});
                if (!mLockBusy) fault("move_did_not_play");
                if (!about(mLockView, .6f, .12f)) fault("move_view_turn");                 // (the mouse's turn, and no spin of her move's)
                if (std::abs(off()) > .05f) fault("move_she_does_not_face_the_view");
            }
            if (t >= 1.9f) go(AtFly);
            return;
        case AtFly:     // she takes wing (the game's take-off: 6 m up in 0.8 s)
            if (once) { session.FreeFlightEnd = false; session.FreeFlightLandSpeed = 0; session.FreeFlightTakeoff = true; mLockOnce = 1; return; }
            if (p.TraversalMode == DoorwaysPlayerTraversalMode::Flight && !p.IsGrounded && t >= 1.4f) go(AtFlown);
            else if (t >= 6.f) { fault("did_not_take_off"); go(AtHorse); }
            return;
        case AtFlown:   // in flight: the mouse turns her, and D, the view with her
            if (t >= .1f && t < .6f) mouse(2.f);
            if (t >= .7f && t < 1.2f) session.ScriptedSteer = 1;
            if (t >= 2.1f && once)
            {
                mLockOnce = 1;
                const bool flying = p.TraversalMode == DoorwaysPlayerTraversalMode::Flight && !p.IsGrounded;
                row("flying", {{"flying", flying ? 1.f : 0.f}, {"her_turned", mLockHer}, {"view_turned", mLockView}, {"most_off_her_back", mLockMost}, {"off_her_back", off()}});
                if (!flying) fault("not_flying");
                if (!about(mLockHer, 1.f + XM_PIDIV2, .2f)) fault("flying_her_turn");
                if (std::abs(mLockView - mLockHer) > .06f) fault("flying_view_did_not_go_with_her");
            }
            if (t >= 2.2f) { Put(host, mLockHome, p.Yaw); go(AtHorse); }   // (Put ends her flight)
            return;
        case AtHorse:   // by her horse at its first stable (the first ring's), 2.6 m behind it; then on it
        {
            const int kind = RingHorse[0];
            if (once)
            {
                if (t < .2f) return;
                const EaglesAscent::RingStable* stable = nullptr;
                for (const auto& s : mMap.RingStables) if (s.Ring == 0 && s.End == 0) stable = &s;
                if (!stable || kit.HorseHome(kind) == -2) { fault("no_horse_at_its_stable"); go(AtFreeAgain); return; }
                XMFLOAT3 spot{stable->Wait.x - std::sin(stable->Heading) * 2.6f, stable->Wait.y, stable->Wait.z - std::cos(stable->Heading) * 2.6f};
                const auto top = QueryDoorwaysRuntimeSceneWalkableGroundInHeightRange(*world.RuntimeScene, spot.x, spot.z, spot.y - 3.f, spot.y + 3.f);
                if (top.Hit) spot.y = top.GroundY;
                Put(host, spot, stable->Heading);
                mLockOnce = 1;
                return;
            }
            if (mLockOnce == 1 && t >= 1.8f) { kit.RideKey(); mLockOnce = 2; }
            if (mLockOnce == 2 && kit.Seated() && kit.RiddenHorse() == kind) { go(AtRide); return; }
            if (t >= 12.f) { fault("not_on_her_horse"); go(AtFreeAgain); }
            return;
        }
        case AtRide:    // on her horse: the mouse turns it (at its own rate, the view first), and D, the view with it
            if (t >= .5f && t < .8f) mouse(2.f);
            if (t >= 2.f && once)
            {
                mLockOnce = 1;
                row("riding_mouse", {{"horse_turned", mLockHer}, {"view_turned", mLockView}, {"most_off_its_back", mLockMost}, {"off_its_back", off()}});
                if (!kit.Seated()) fault("riding_not_seated");
                if (!about(mLockView, .6f, .1f)) fault("riding_view_turn");
                if (!about(mLockHer, .6f, .1f)) fault("riding_mouse_did_not_turn_her_horse");
            }
            if (t >= 2.1f && t < 2.6f) session.ScriptedSteer = 1;
            if (t >= 3.8f && mLockOnce == 1)
            {
                mLockOnce = 2;
                row("riding_keys", {{"horse_turned", mLockHer}, {"view_turned", mLockView}, {"most_off_its_back", mLockMost}, {"off_its_back", off()}});
                if (mLockHer < .6f + .5f) fault("riding_d_did_not_turn_her_horse");
                if (std::abs(mLockView - mLockHer) > .08f) fault("riding_view_did_not_go_with_it");
            }
            if (t >= 3.9f) { kit.GetOffHorse(world); Put(host, mLockHome, p.Yaw); go(AtFreeAgain); }
            return;
        default:        // free again: as at first
            if (t >= .6f && once) { kit.SetCameraLock(0); mLockOnce = 1; mLockHer = mLockView = 0; mLockHerWas = p.Yaw; mLockViewWas = cam.Yaw; }
            if (t >= .7f && t < 1.1f) session.ScriptedSteer = -1;
            if (t >= 1.2f && t < 1.5f) mouse(1.5f);
            if (t >= 1.8f && mLockOnce == 1)
            {
                mLockOnce = 2;
                row("free_again", {{"her_turned", mLockHer}, {"view_turned", mLockView}});
                if (!about(mLockHer, -.4f * XM_PI, .15f)) fault("free_again_her_turn");
                if (!about(mLockView, .45f, .06f)) fault("free_again_view_turn");
                if (kit.CameraLockOn()) fault("free_again_not_free");
                finish();
            }
            return;
        }
    }

    // The walk paths' test (CAUCASIAN_EAGLE_DEMO=20; EaglesAscentGame.h: PathTest)
    void EaglesAscentGame::PathTest(DoorwaysGameHost& host, float dt)
    {
        auto& world = host.World; auto& session = GameSession(); auto& p = world.MainPlayer; auto& cam = world.MainCamera;
        const auto& kit = GetNyxaraKit();
        session.ScriptedMove = 0; session.ScriptedFast = false; session.ScriptedAlongFacing = true; session.ScriptedSteer = 0;
        if (mClock < 3) return;
        host.Combat.RestorePlayerHealth(world, 10000);
        const auto table = std::filesystem::path(mLog).parent_path() / "path.tsv";
        const auto row = [&](const std::string& text) { std::ofstream(table, std::ios::app) << text << '\n'; };
        const auto num = [](float v) { char b[32]; std::snprintf(b, sizeof b, "%.1f", v); return std::string(b); };
        const auto& paths = mMap.RingPaths();
        if (mPathStep < 0)
        {
            std::ofstream(table, std::ios::trunc) << "path\trings\tway\tresult\tseconds\tmetres\tclimbed_m\toff_line_m\tunder_m\tair_s\tground\tnote\n";
            mPathList.clear();
            const std::string pick = Env("CAUCASIAN_EAGLE_PATHS");
            if (pick.empty() || pick == "all") for (size_t i = 0; i < paths.size(); ++i) mPathList.push_back(static_cast<int>(i));
            else
            {
                std::istringstream in(pick); std::string w;
                while (std::getline(in, w, ','))
                    if (const int i = std::atoi(w.c_str()); !w.empty() && i >= 0 && i < static_cast<int>(paths.size())) mPathList.push_back(i);
            }
            mPathBoth = Env("CAUCASIAN_EAGLE_PATHS_DOWN") != "0";
            int pairs[2] = {};
            for (const auto& rp : paths) ++pairs[rp.Lower >= 2 ? 1 : 0];
            row("paths\t" + std::to_string(paths.size()) + "\tring 1 to 2: " + std::to_string(pairs[0]) + ", ring 2 to 3: " + std::to_string(pairs[1]) +
                "\t\t\t\t\t\t\t\t\ttested " + std::to_string(mPathList.size()) + (mPathBoth ? ", up and down" : ", up"));
            if (paths.empty() || mPathList.empty()) { row("NO_PATHS"); ++mPathBad; }
            mPathPick = 0; mPathStep = 0; mPathClock = 0; mPathMapped = false;
            return;
        }
        if (mPathPick >= static_cast<int>(mPathList.size()))
        {
            row(mPathBad == 0 ? "PATH_PASS" : "PATH_FAIL\tbad=" + std::to_string(mPathBad));
            Evidence(world, mPathBad == 0 ? "PATH_PASS" : "PATH_FAIL");
            session.ScriptedAlongFacing = false;
            mPathTest = false; PostQuitMessage(mPathBad == 0 ? 0 : 2);
            return;
        }
        const int index = mPathList[static_cast<size_t>(mPathPick)];
        const auto& walk = paths[static_cast<size_t>(index)];
        // its line as she walks it: from its lower ring's way (4 m from the ring's line) through its own points to its upper
        // ring's way (mPathLine, made as each path begins); up it, or down it (backwards)
        const auto& line = mPathLine;
        const int n = mPathStep == 0 ? 0 : static_cast<int>(line.size());
        mPathClock += dt;
        const auto pt = [&](int i) -> const XMFLOAT3& { return line[static_cast<size_t>(mPathUp ? i : n - 1 - i)]; };
        const auto S = [&](int i) { return mPathS[static_cast<size_t>(i)]; };
        const std::string name = "path_" + std::to_string(index) + "_ring" + std::to_string(walk.Lower) + "to" + std::to_string(walk.Upper);
        bool firstOfPair = true;
        for (int k = 0; k < mPathPick; ++k)
            if (paths[static_cast<size_t>(mPathList[static_cast<size_t>(k)])].Lower == walk.Lower) firstOfPair = false;
        const auto shot = [&](const std::string& what)
        { if (!mTourShots.empty()) { const std::string s = name + (mPathUp ? "_up_" : "_down_") + what; mTourShot = std::wstring(s.begin(), s.end()); } };
        const auto hudShot = [&](const std::string& what) { if (!mTourShots.empty()) { const std::string s = name + "_" + what; mHudShot = std::wstring(s.begin(), s.end()); } };
        const auto measure = [&]()
        {   // (m along its line from where she sets off, on this way)
            mPathS.assign(static_cast<size_t>(n), 0.f);
            for (int i = 1; i < n; ++i) mPathS[static_cast<size_t>(i)] = S(i - 1) + std::hypot(pt(i).x - pt(i - 1).x, pt(i).z - pt(i - 1).z);
            mPathAt = 0; mPathBest = 0; mPathStill = 0; mPathOff = 0; mPathUnder = 0; mPathAir = 0; mPathAirRun = 0; mPathPics = 0; mPathClock = 0;
        };
        const auto toward = [&](float x, float z) { p.Yaw = std::atan2(x - p.Position.x, z - p.Position.z); };
        const auto view = [&](float yaw) { cam.Yaw = std::remainder(cam.Yaw + std::remainder(yaw - cam.Yaw, XM_2PI) * (std::min)(1.f, dt * 5), XM_2PI); };
        const auto record = [&](bool ok, const std::string& note)
        {
            if (!ok) { ++mPathBad; shot("fail"); }
            const bool measured = n > 1 && mPathS.size() == static_cast<size_t>(n);
            row(std::to_string(index) + "\t" + std::to_string(walk.Lower) + " to " + std::to_string(walk.Upper) + "\t" + (mPathUp ? "up" : "down") + "\t" +
                (ok ? "PASS" : "FAIL") + "\t" + num(mPathClock) + "\t" + num(measured ? S(n - 1) : 0.f) + "\t" + num(measured ? pt(n - 1).y - pt(0).y : 0.f) + "\t" +
                num(mPathOff) + "\t" + num(mPathUnder) + "\t" + num(mPathAir) + "\t" + mPathGround + "\t" + note);
        };
        const auto next = [&]() { ++mPathPick; mPathStep = 0; mPathClock = 0; mPathGround.clear(); };
        switch (mPathStep)
        {
        case 0:   // its line, from ring to ring
        {
            mPathUp = true; mPathLine.clear();
            const auto& rings = mMap.Rings();
            const auto onRing = [&](int ring, const XMFLOAT3& q, XMFLOAT3& at)
            {   // (the point of the ring's way 4 m from its line toward q, its nearest)
                if (ring < 1 || ring > static_cast<int>(rings.size())) return false;
                const XMFLOAT3* c = nullptr; float best = 1e30f;
                for (const auto& r : rings[static_cast<size_t>(ring - 1)])
                    if (const float d = std::hypot(r.x - q.x, r.z - q.z); d < best) { best = d; c = &r; }
                if (!c || best < 4.5f || best > 30.f) return false;
                at = {c->x + (q.x - c->x) * 4.f / best, c->y, c->z + (q.z - c->z) * 4.f / best};
                return true;
            };
            XMFLOAT3 from{}, to{};
            if (walk.P.size() < 2 || !onRing(walk.Lower, walk.P.front(), from) || !onRing(walk.Upper, walk.P.back(), to))
            { record(false, "its ends are not beside its rings' ways"); next(); return; }
            mPathLine.push_back(from); mPathLine.insert(mPathLine.end(), walk.P.begin(), walk.P.end()); mPathLine.push_back(to);
            mPathStep = 1; mPathClock = 0;
            return;
        }
        case 1:   // its collision under its line (walkable ground within a metre of it; at an end of its surface, 0.3 m in from
                  // it too); then she is put on its lower ring beside its foot, facing it
        {
            measure();
            int missing = 0, first = -1; float worst = 0;
            if (world.RuntimeScene)
                for (int i = 0; i < n; ++i)
                {
                    const XMFLOAT3& q = pt(i);
                    const auto ground = [&](float x, float z, float y) { return QueryDoorwaysRuntimeSceneWalkableGroundInHeightRange(*world.RuntimeScene, x, z, y - 1.f, y + .6f); };
                    auto hit = ground(q.x, q.z, q.y);
                    for (int k = -1; k <= 1 && !hit.Hit; k += 2)
                        if (const int j = i + k; j >= 0 && j < n)
                        {
                            const XMFLOAT3& o = pt(j); const float l = (std::max)(std::hypot(o.x - q.x, o.z - q.z), 1e-3f);
                            hit = ground(q.x + (o.x - q.x) * .3f / l, q.z + (o.z - q.z) * .3f / l, q.y + (o.y - q.y) * .3f / l);
                        }
                    if (!hit.Hit) { if (first < 0) first = i; ++missing; }
                    else worst = (std::max)(worst, std::abs(hit.GroundY - q.y));
                }
            mPathGround = std::to_string(n - missing) + " of " + std::to_string(n) + " points, within " + num(worst) + " m";
            if (!world.RuntimeScene || missing > 0)
            {
                record(false, world.RuntimeScene ? "no walkable ground within a metre under " + std::to_string(missing) + " of its points, the first " + num(S(first)) + " m along it"
                                                 : "no scene to look in");
                next(); return;
            }
            Put(host, pt(0), std::atan2(pt(1).x - pt(0).x, pt(1).z - pt(0).z));
            mPathStep = 2; mPathClock = 0;
            return;
        }
        case 2:   // she stands on the ring beside its foot
            if (mPathClock > 1.2f && mPathClock - dt <= 1.2f) shot("1_foot");
            if (mPathClock < 1.6f) return;
            if (std::hypot(p.Position.x - pt(0).x, p.Position.z - pt(0).z) > 1.5f || std::abs(p.Position.y - pt(0).y) > 1.2f)
            { record(false, "no ground on the ring beside its foot: she is " + num(p.Position.y - pt(0).y) + " m from it"); next(); return; }
            mPathStep = (!mPathMapped && !mTourShots.empty()) ? 10 : 3; mPathClock = 0;
            return;
        case 3:   // up it (or down): W held, Shift where it runs on straight; her facing 4.5 m ahead on its line
        {
            // her place on it: the nearest of its spans from the last one found on (by her height too: its legs lie over one
            // another up the slope), how far along, off its line, its surface's height there
            int at = mPathAt; float along = 0, off = 0, surf = pt(0).y, best = 1e30f;
            for (int i = (std::max)(0, mPathAt - 6), last = (std::min)(n - 2, mPathAt + 60); i <= last; ++i)
            {
                const XMFLOAT3& a = pt(i); const XMFLOAT3& b = pt(i + 1);
                const float ex = b.x - a.x, ez = b.z - a.z, l2 = (std::max)(ex * ex + ez * ez, 1e-6f);
                const float t = std::clamp(((p.Position.x - a.x) * ex + (p.Position.z - a.z) * ez) / l2, 0.f, 1.f);
                const float h = std::hypot(a.x + ex * t - p.Position.x, a.z + ez * t - p.Position.z), y = a.y + (b.y - a.y) * t;
                const float d = std::hypot(h, p.Position.y - y);
                if (d < best) { best = d; at = i; along = S(i) + t * (S(i + 1) - S(i)); off = h; surf = y; }
            }
            mPathAt = at;
            const float length = S(n - 1);
            float tx = pt(n - 1).x, tz = pt(n - 1).z;
            for (int i = at; i < n - 1; ++i)
                if (S(i + 1) >= along + 4.5f)
                {
                    const float f = (along + 4.5f - S(i)) / (std::max)(S(i + 1) - S(i), 1e-4f);
                    tx = pt(i).x + (pt(i + 1).x - pt(i).x) * f; tz = pt(i).z + (pt(i + 1).z - pt(i).z) * f;
                    break;
                }
            bool straight = true;
            const float h0 = std::atan2(pt(at + 1).x - pt(at).x, pt(at + 1).z - pt(at).z);
            for (int i = at + 1; i < n - 1 && S(i) < along + 16.f; ++i)
                if (std::abs(std::remainder(std::atan2(pt(i + 1).x - pt(i).x, pt(i + 1).z - pt(i).z) - h0, XM_2PI)) > .6f) { straight = false; break; }
            toward(tx, tz); view(p.Yaw); session.ScriptedMove = 'W'; session.ScriptedFast = straight;
            mPathOff = (std::max)(mPathOff, off); mPathUnder = (std::max)(mPathUnder, surf - p.Position.y);
            if (!p.IsGrounded) { mPathAir += dt; mPathAirRun += dt; } else mPathAirRun = 0;
            if (along > mPathBest + .5f) { mPathBest = along; mPathStill = 0; } else mPathStill += dt;
            // (pictures: on the first of each pair of rings, a quarter of the way, at the first bend past a third, at seven tenths)
            if (firstOfPair && mPathUp)
            {
                if (!(mPathPics & 1) && along > .25f * length) { mPathPics |= 1; shot("2_low"); }
                else if (!(mPathPics & 2) && !straight && along > .33f * length) { mPathPics |= 2; shot("3_bend"); }
                else if (!(mPathPics & 4) && along > .7f * length) { mPathPics |= 4; shot("4_high"); }
            }
            else if (firstOfPair && !(mPathPics & 1) && along > .5f * length) { mPathPics |= 1; shot("2_half"); }
            const std::string where = " at " + num(along) + " m of " + num(length) + " (" + kit.ShownClip() + ", " + (p.IsGrounded ? "grounded" : "in the air") + ", " +
                                      num(std::hypot(p.ActualVelocity.x, p.ActualVelocity.z)) + " m/s)";
            if (off > 3.f) { record(false, "left it: " + num(off) + " m off its line" + where); next(); }
            else if (surf - p.Position.y > 1.5f) { record(false, "under its surface by " + num(surf - p.Position.y) + " m" + where); next(); }
            else if (mPathAirRun > 2.5f) { record(false, "2.5 s in the air" + where); next(); }
            else if (mPathStill > 6.f) { record(false, "6 s with no headway" + where); next(); }
            else if (mPathClock > length / 2.5f + 60.f) { record(false, "too long: " + num(mPathClock) + " s" + where); next(); }
            else if (at >= n - 2 && std::hypot(p.Position.x - pt(n - 1).x, p.Position.z - pt(n - 1).z) < 1.5f) { mPathStep = 4; mPathStill = 0; }
            return;
        }
        case 4:   // at its end, on the ring: she stands there; then down it again, or the next path
            mPathStill += dt;
            if (mPathStill > 1.f && mPathStill - dt <= 1.f) shot(mPathUp ? "5_head" : "5_foot_again");
            if (mPathStill < 1.6f) return;
            if (!p.IsGrounded || std::abs(p.Position.y - pt(n - 1).y) > 1.2f)
            { record(false, "not standing on the ring at its end: " + num(p.Position.y - pt(n - 1).y) + " m from it"); next(); return; }
            record(true, "");
            if (mPathUp && mPathBoth) { mPathUp = false; measure(); mPathStep = 3; }
            else next();
            return;
        case 10:   // (once, over the first path) the mountain in 3D, at her
            if (mPathClock < .2f) return;
            if (!mView.Open) mView.Toggle(session, cam, mMap.Trail, mMap.Summit, mMap.Reach());
            mView.Explored = true; mViewHome = true;
            mPathStep = 11; mPathClock = 0;
            return;
        case 11:
            if (mPathClock > 2.5f && mPathClock - dt <= 2.5f) hudShot("map_3d");
            if (mPathClock > 2.6f && mPathClock - dt <= 2.6f)
            {   // then from out over the mountain's side, looking in toward the summit, the whole path in view
                float x0 = 1e30f, x1 = -1e30f, z0 = 1e30f, z1 = -1e30f;
                for (const auto& q : line) { x0 = (std::min)(x0, q.x); x1 = (std::max)(x1, q.x); z0 = (std::min)(z0, q.z); z1 = (std::max)(z1, q.z); }
                const float cx = (x0 + x1) * .5f, cz = (z0 + z1) * .5f;
                const XMFLOAT3 top = mMap.Trail.empty() ? XMFLOAT3{cx, 0, cz + 1} : mMap.Trail.back();
                mView.Focus.x = cx; mView.Focus.z = cz;
                mView.Yaw = std::atan2(top.x - cx, top.z - cz); mView.Pitch = -.6f;
                mView.Dist = (std::max)(x1 - x0, z1 - z0) * 1.5f + 250.f;
            }
            if (mPathClock > 5.f && mPathClock - dt <= 5.f) hudShot("map_3d_path");
            if (mPathClock < 5.5f) return;
            mView.Hide(session, cam);
            {   // the detailed map over the whole path
                float x0 = 1e30f, x1 = -1e30f, z0 = 1e30f, z1 = -1e30f;
                for (const auto& q : line) { x0 = (std::min)(x0, q.x); x1 = (std::max)(x1, q.x); z0 = (std::min)(z0, q.z); z1 = (std::max)(z1, q.z); }
                mPathMap[0] = (x0 + x1) * .5f; mPathMap[1] = (z0 + z1) * .5f; mPathMap[2] = (std::max)(x1 - x0, z1 - z0) * 1.15f + 120.f;
                mChart.ShowAt(mPathMap[0], mPathMap[1], mPathMap[2]);
            }
            mPathStep = 12; mPathClock = 0;
            return;
        case 12:
            if (mPathClock > .4f && mPathClock - dt <= .4f) mChart.ShowAt(mPathMap[0], mPathMap[1], mPathMap[2]);   // (its area known now)
            if (mPathClock > 1.4f && mPathClock - dt <= 1.4f) hudShot("map_path");
            if (mPathClock < 1.8f) return;
            mChart.ShowAt(0, 0, 0);
            mPathStep = 13; mPathClock = 0;
            return;
        case 13:   // the whole map
            if (mPathClock > .4f && mPathClock - dt <= .4f) mChart.ShowAt(0, 0, 0);
            if (mPathClock > 1.4f && mPathClock - dt <= 1.4f) hudShot("map_whole");
            if (mPathClock < 1.8f) return;
            mChart.Hide(); session.FreeCursor = false; mPathMapped = true;
            mPathStep = 3; mPathClock = 0;
            return;
        default: return;
        }
    }

    // The towers' test (CAUCASIAN_EAGLE_DEMO=18; EaglesAscentGame.h: TowerTest)
    void EaglesAscentGame::TowerTest(DoorwaysGameHost& host, float dt)
    {
        auto& world = host.World; auto& session = GameSession(); auto& p = world.MainPlayer; auto& cam = world.MainCamera;
        const auto& kit = GetNyxaraKit();
        session.ScriptedMove = 0; session.ScriptedFast = false; session.ScriptedAlongFacing = true; session.ScriptedSteer = 0;
        if (mClock < 3) return;
        host.Combat.RestorePlayerHealth(world, 10000);
        const auto table = std::filesystem::path(mLog).parent_path() / "tower.tsv";
        const auto row = [&](const std::string& line) { std::ofstream(table, std::ios::app) << line << '\n'; };
        const auto secs = [](float v) { char b[32]; std::snprintf(b, sizeof b, "%.1f", v); return std::string(b); };
        const auto& towers = mMap.TowerStairs;
        if (mTowerStep < 0)
        {
            std::ofstream(table, std::ios::trunc) << "what\tstyle\tresult\tin_s\tup_s\tclimbed_m\tout_s\tdown_s\tcamera_out\tcamera_cut\tcut_under_top_m\tlift_m\tfollow_m\tnote\n";
            mTowerList.clear();
            // (every frame in a tower, CAUCASIAN_EAGLE_TOWER_FRAMES=1: tower_frames.tsv, written as each tower ends; a picture every
            // CAUCASIAN_EAGLE_TOWER_FILM frames up, on and down the first tower of each style, and every frame whose near plane cuts the stair)
            mTowerFramesOn = !Env("CAUCASIAN_EAGLE_TOWER_FRAMES").empty(); mTowerFilm = std::atoi(Env("CAUCASIAN_EAGLE_TOWER_FILM").c_str());
            if (mTowerFramesOn)
                std::ofstream(std::filesystem::path(mLog).parent_path() / "tower_frames.tsv", std::ios::trunc)
                    << "clock\ttower\tstep\tframe\tframe_ms\tdt\tx\ty\tz\tr\tup_m\tyaw\tcam_x\tcam_y\tcam_z\tcam_yaw\tcam_pitch\tfollow\tcam_back\tpivot_lift\tside\tnear\tcut\ton_stair\tspeed\tvy\tgrounded\tclip\tdraw_x\tdraw_y\tdraw_z\tshown_x\tshown_y\tshown_z\tshown_yaw\tshown_pitch\n";
            const std::string pick = Env("CAUCASIAN_EAGLE_TOWERS");
            if (pick.empty() || pick == "all") for (size_t i = 0; i < towers.size(); ++i) mTowerList.push_back(static_cast<int>(i));
            else
            {
                std::istringstream in(pick); std::string w;
                while (std::getline(in, w, ','))
                    if (const int i = std::atoi(w.c_str()); !w.empty() && i >= 0 && i < static_cast<int>(towers.size())) mTowerList.push_back(i);
            }
            int counts[3] = {};
            for (const auto& t : towers) ++counts[t.Style == "fire" ? 1 : t.Style == "frost" ? 2 : 0];
            row("towers\t" + std::to_string(towers.size()) + "\tstone " + std::to_string(counts[0]) + ", fire " + std::to_string(counts[1]) +
                ", frost " + std::to_string(counts[2]) + "\t\t\t\t\t\t\t\ttested " + std::to_string(mTowerList.size()));
            if (towers.empty() || mTowerList.empty()) { row("NO_TOWERS"); ++mTowerBad; }
            mTowerPick = 0; mTowerStep = 0; mTowerClock = 0;
            return;
        }
        if (mTowerPick >= static_cast<int>(mTowerList.size()))
        {
            row(mTowerBad == 0 ? "TOWER_PASS" : "TOWER_FAIL\tbad=" + std::to_string(mTowerBad));
            Evidence(world, mTowerBad == 0 ? "TOWER_PASS" : "TOWER_FAIL");
            session.ScriptedAlongFacing = false;
            mTowerTest = false; PostQuitMessage(mTowerBad == 0 ? 0 : 2);
            return;
        }
        const int index = mTowerList[static_cast<size_t>(mTowerPick)];
        const auto& t = towers[static_cast<size_t>(index)];
        mTowerClock += dt;
        const std::string name = "tower_" + std::to_string(index) + "_" + t.Style;
        const float dx = p.Position.x - t.X, dz = p.Position.z - t.Z, r = std::hypot(dx, dz);
        const float line = t.Newel + TowerLine * (t.R - t.Newel);
        const float here = std::remainder(std::atan2(dx, dz) - t.Yaw, XM_2PI);   // (her angle round it from its front)
        const auto onArc = [&](float angle, float radius, float& x, float& z) { x = t.X + radius * std::sin(t.Yaw + angle); z = t.Z + radius * std::cos(t.Yaw + angle); };
        const auto toward = [&](float x, float z) { p.Yaw = std::atan2(x - p.Position.x, z - p.Position.z); };
        const auto view = [&](float yaw) { cam.Yaw = std::remainder(cam.Yaw + std::remainder(yaw - cam.Yaw, XM_2PI) * (std::min)(1.f, dt * 5), XM_2PI); };
        const auto shot = [&](const std::string& what) { if (!mTourShots.empty()) { const std::string n = name + "_" + what; mTourShot = std::wstring(n.begin(), n.end()); } };
        const auto next = [&](bool ok, const std::string& note)
        {
            if (!ok) ++mTowerBad;
            while (mTowerDone.size() < 5) mTowerDone.push_back("-");
            char cutWhere[64] = "-", lift[64] = "-", back[64] = "-";
            if (mTowerCamCut > 0) std::snprintf(cutWhere, sizeof cutWhere, "%.2f to %.2f", mTowerCutLeast, mTowerCutMost);
            if (mTowerUnderTurn > 0)
            {
                std::snprintf(lift, sizeof lift, "%.2f to %.2f (%.2f)", mTowerLiftLeast, mTowerLiftMost, mTowerLiftSum / static_cast<float>(mTowerUnderTurn));
                std::snprintf(back, sizeof back, "%.2f to %.2f", mTowerBackLeast, mTowerBackMost);
            }
            row(std::to_string(index) + "\t" + t.Style + "\t" + (ok ? "PASS" : "FAIL") + "\t" + mTowerDone[0] + "\t" + mTowerDone[1] + "\t" + mTowerDone[2] + "\t" +
                mTowerDone[3] + "\t" + mTowerDone[4] + "\t" + std::to_string(mTowerCamOut) + " of " + std::to_string(mTowerCamIn) + "\t" +
                std::to_string(mTowerCamCut) + " of " + std::to_string(mTowerCamIn) + "\t" + cutWhere + "\t" + lift + "\t" + back + "\t" + note);
            if (!ok) shot("fail");
            if (!mTowerFrames.empty())
            {
                std::ofstream f(std::filesystem::path(mLog).parent_path() / "tower_frames.tsv", std::ios::app);
                for (const auto& line : mTowerFrames) f << line << '\n';
                mTowerFrames.clear();
            }
            mTowerDone.clear(); ++mTowerPick; mTowerStep = 0; mTowerClock = 0;
        };
        const float inner = (std::max)(t.Newel + .55f, t.R - .8f);   // (inside its door, in the shaft)
        // (the camera's near plane cutting the stair: the camera within its near plane's corners' reach of the stair, at 16:9)
        const float nearTan = std::tan(cam.FieldOfViewY * .5f);
        const auto countCut = [&]()
        {   // (and how far under its top her feet were then)
            if (!NearTowerStair(t, cam.Position.x, cam.Position.y, cam.Position.z, cam.NearZ * std::sqrt(1 + nearTan * nearTan * (1 + 256.f / 81.f))))
                return;
            const float under = t.Top - p.Position.y;
            mTowerCutLeast = mTowerCamCut > 0 ? (std::min)(mTowerCutLeast, under) : under;
            mTowerCutMost = mTowerCamCut > 0 ? (std::max)(mTowerCutMost, under) : under;
            ++mTowerCamCut;
        };
        if ((mTowerFramesOn || mTowerFilm > 0) && mTowerStep >= 2 && mTowerStep <= 8)
        {   // (the stair's frames: each one's time, her and the camera, whether its near plane cut the stair; its picture)
            LARGE_INTEGER now{}, freq{}; QueryPerformanceCounter(&now); QueryPerformanceFrequency(&freq);
            const double ms = mTowerTick > 0 ? static_cast<double>(now.QuadPart - mTowerTick) * 1000.0 / static_cast<double>((std::max)(freq.QuadPart, 1LL)) : 0.0;
            mTowerTick = now.QuadPart;
            const bool cut = NearTowerStair(t, cam.Position.x, cam.Position.y, cam.Position.z, cam.NearZ * std::sqrt(1 + nearTan * nearTan * (1 + 256.f / 81.f)));
            ++mTowerFrameNo;
            if (mTowerFramesOn)
            {
                char rec[640];
                const XMFLOAT3 drawnAt = Doorways::DoorwaysPlayerDrawnPosition(p);
                std::snprintf(rec, sizeof rec, "%.3f\t%d\t%d\t%d\t%.2f\t%.4f\t%.3f\t%.3f\t%.3f\t%.3f\t%.3f\t%.4f\t%.3f\t%.3f\t%.3f\t%.4f\t%.4f\t%.3f\t%.3f\t%.3f\t%.3f\t%.3f\t%d\t%d\t%.2f\t%.2f\t%d\t%s\t%.3f\t%.3f\t%.3f\t%.3f\t%.3f\t%.3f\t%.4f\t%.4f",
                              mClock, index, mTowerStep, mTowerFrameNo, ms, dt, p.Position.x, p.Position.y, p.Position.z, r, p.Position.y - t.Floor, p.Yaw,
                              cam.Position.x, cam.Position.y, cam.Position.z, cam.Yaw, cam.Pitch, cam.FollowDistance,
                              std::hypot(cam.Position.x - p.Position.x, cam.Position.z - p.Position.z), mTowerPivot, mTowerSide, cam.NearZ, cut ? 1 : 0,
                              mTowerOnStair ? 1 : 0, std::hypot(p.ActualVelocity.x, p.ActualVelocity.z), p.ActualVelocity.y, p.IsGrounded ? 1 : 0, kit.ShownClip().c_str(),
                              drawnAt.x, drawnAt.y, drawnAt.z,   // (draw_*: where she is drawn, Player::DrawnOffset)
                              mTowerShown.x, mTowerShown.y, mTowerShown.z, mTowerShownYaw, mTowerShownPitch);   // (shown_*: the camera as the frame before was drawn, Draw)
                mTowerFrames.emplace_back(rec);
            }
            if (mTowerFilm > 0 && mTowerDown && (mTowerStep == 4 || mTowerStep == 5 || mTowerStep == 7) && (mTowerFrameNo % mTowerFilm == 0 || cut))
            {
                char n[48]; std::snprintf(n, sizeof n, "f%06d_s%d%s", mTowerFrameNo, mTowerStep, cut ? "_cut" : "");
                shot(n);
            }
        }
        else mTowerTick = 0;
        switch (mTowerStep)
        {
        case 0:   // before its door, looking at it (the first of each style is also walked down and out again)
            Put(host, t.Door, t.Yaw + XM_PI);
            mTowerDown = true;
            for (int k = 0; k < mTowerPick; ++k)
                if (towers[static_cast<size_t>(mTowerList[static_cast<size_t>(k)])].Style == t.Style) mTowerDown = false;
            mTowerCamOut = mTowerCamCut = mTowerCamIn = mTowerUnderTurn = 0; mTowerCutLeast = mTowerCutMost = 0;
            mTowerLiftLeast = mTowerLiftMost = mTowerLiftSum = mTowerBackLeast = mTowerBackMost = 0;
            mTowerDone.clear(); mTowerStep = 1; mTowerClock = 0;
            return;
        case 1:   // she stands
            if (mTowerDown && mTowerClock > 1.2f && mTowerClock - dt <= 1.2f) shot("1_door");
            if (mTowerClock < 1.6f) return;
            if (std::hypot(p.Position.x - t.Door.x, p.Position.z - t.Door.z) > 1.5f || std::abs(p.Position.y - t.Door.y) > 1.5f)
                next(false, "no ground before its door: she is " + secs(p.Position.y - t.Door.y) + " m from it");
            else { mTowerStep = 2; mTowerClock = 0; }
            return;
        case 2:   // in through its door
        {
            float x = 0, z = 0; onArc(0, inner, x, z);
            toward(x, z); view(p.Yaw); session.ScriptedMove = 'W';
            if (r < t.R - .45f && p.Position.y > t.Floor - .4f) { mTowerDone.push_back(secs(mTowerClock)); mTowerStep = 3; mTowerClock = 0; }
            else if (mTowerClock > 10) next(false, "not in through its door: " + secs(r - t.R) + " m outside its shaft");
            return;
        }
        case 3:   // to its stair's foot
        {
            float x = 0, z = 0; onArc(std::remainder(t.Start - t.Yaw, XM_2PI) + .3f, line, x, z);
            toward(x, z); view(p.Yaw); session.ScriptedMove = 'W';
            if (mTowerOnStair) { mTowerStep = 4; mTowerClock = 0; mTowerBest = p.Position.y; mTowerGain = 0; mTowerTook = 0; mTowerLongest = 0; }
            else if (mTowerClock > 8) next(false, "not onto its stair");
            return;
        }
        case 4:   // up it: W held as a player holds it (the stair turns her: TowerStairs)
        {
            session.ScriptedMove = 'W'; session.ScriptedFast = !mTowerDown;
            if (p.Position.y > mTowerBest + .3f) { mTowerBest = p.Position.y; mTowerGain = 0; } else mTowerGain += dt;
            mTowerLongest = (std::max)(mTowerLongest, dt);
            ++mTowerCamIn;
            if (std::hypot(cam.Position.x - t.X, cam.Position.z - t.Z) > t.R + .05f) ++mTowerCamOut;
            countCut();
            if (mTowerOnStair && p.Position.y > t.Floor + t.Turn && p.Position.y < t.Top - .5f)
            {   // (a turn over her: how far its pivot was raised and how far out the camera was let go)
                const bool first = mTowerUnderTurn++ == 0;
                mTowerLiftLeast = first ? mTowerPivot : (std::min)(mTowerLiftLeast, mTowerPivot);
                mTowerLiftMost = first ? mTowerPivot : (std::max)(mTowerLiftMost, mTowerPivot);
                mTowerLiftSum += mTowerPivot;
                mTowerBackLeast = first ? cam.FollowDistance : (std::min)(mTowerBackLeast, cam.FollowDistance);
                mTowerBackMost = first ? cam.FollowDistance : (std::max)(mTowerBackMost, cam.FollowDistance);
            }
            if (mTowerDown)
            {   // (pictures a quarter of the way up and over half way)
                const float f = (p.Position.y - t.Floor) / (std::max)(.1f, t.Top - t.Floor);
                if (mTowerTook == 0 && f > .25f) { mTowerTook = 1; shot("2_stair_low"); }
                else if (mTowerTook == 1 && f > .6f) { mTowerTook = 2; shot("2_stair_high"); }
            }
            if (r > t.R + .3f || p.Position.y < t.Floor - 1.f) next(false, "out of its shaft " + secs(p.Position.y - t.Floor) + " m up");
            else if (!mTowerOnStair && p.Position.y > t.Top - .25f)
            {
                mTowerDone.push_back(secs(mTowerClock)); mTowerDone.push_back(secs(p.Position.y - t.Floor));
                if (mTowerDown) shot("3_top_floor");
                mTowerStep = 5; mTowerClock = 0;
            }
            else if (mTowerGain > 4)
            {   // (what she was doing: her clip, on the ground or not, her pace, her facing against the stair's way up there, how
                // far off her line, whether the stair held her, whether she could go, the longest frame of her climb)
                char why[256];
                const float upWay = std::atan2(dx, dz) + XM_PIDIV2;
                std::snprintf(why, sizeof why, " (%s, %s, %.2f m/s, facing up %.2f, %.2f m off her line, %s, pace %.2f, frames up to %.3f s)",
                              kit.ShownClip().c_str(), p.IsGrounded ? "grounded" : "in the air", std::hypot(p.ActualVelocity.x, p.ActualVelocity.z),
                              std::cos(p.Yaw - upWay), r - line, mTowerOnStair ? "on its stair" : "off its stair", kit.SpeedScale(), mTowerLongest);
                next(false, "stalled " + secs(p.Position.y - t.Floor) + " m up of " + secs(t.Top - t.Floor) + why);
            }
            else if (mTowerClock > 90) next(false, "too long up its stair");
            return;
        }
        case 5:   // out to its top: round its top floor from the stair's head to its front, then out
        {
            float x = t.TopAt.x, z = t.TopAt.z;
            if (here < -.35f && r < t.R) onArc((std::min)(here + .6f, 0.f), line, x, z);
            toward(x, z); view(p.Yaw); session.ScriptedMove = 'W';
            const float off = std::hypot(p.Position.x - t.TopAt.x, p.Position.z - t.TopAt.z);
            if (off < .45f && p.Position.y > t.TopAt.y - .4f) { mTowerDone.push_back(secs(mTowerClock)); mTowerStep = 6; mTowerClock = 0; }
            else if (p.Position.y < t.Top - 1.5f) next(false, "fell from its top floor, " + secs(p.Position.y - t.Floor) + " m up");
            else if (mTowerClock > 20) next(false, "not out to its top: " + secs(off) + " m from it");
            return;
        }
        case 6:   // at its top, looking out (the picture from before her and aside: her, its top and the land beyond)
            p.Yaw = t.Yaw; view(t.Yaw + 2.2f); cam.Pitch += (-.12f - cam.Pitch) * (std::min)(1.f, dt * 4);
            if (mTowerClock > 1.f && mTowerClock - dt <= 1.f) shot("4_top");
            if (mTowerClock < 1.4f) return;
            if (!mTowerDown) { next(true, ""); return; }
            mTowerStep = 7; mTowerClock = 0; mTowerBest = p.Position.y; mTowerGain = 0;
            return;
        case 7:   // back in, round its top floor to the stair's head and down it (facing down, W: the stair turns her)
        {
            float x = 0, z = 0;
            if (r > t.R - .3f && p.Position.y > t.Top - .5f) onArc(0, line, x, z);
            else onArc(here - .6f, line, x, z);
            toward(x, z); view(p.Yaw); session.ScriptedMove = 'W';
            if (p.Position.y < mTowerBest - .3f) { mTowerBest = p.Position.y; mTowerGain = 0; } else mTowerGain += dt;
            ++mTowerCamIn;
            if (mTowerOnStair && std::hypot(cam.Position.x - t.X, cam.Position.z - t.Z) > t.R + .05f) ++mTowerCamOut;
            if (mTowerOnStair) countCut();
            if (!mTowerOnStair && p.Position.y < t.Floor + .3f && r < t.R) { mTowerTook = mTowerClock; mTowerStep = 8; mTowerClock = 0; }
            else if (r > t.R + .3f && p.Position.y < t.Top - 1.f) next(false, "out of its shaft going down, " + secs(p.Position.y - t.Floor) + " m up");
            else if (mTowerGain > 6) next(false, "stalled going down, " + secs(p.Position.y - t.Floor) + " m up");
            else if (mTowerClock > 90) next(false, "too long down its stair");
            return;
        }
        case 8:   // out of its door again
        {
            float x = t.Door.x, z = t.Door.z;
            if (r < t.R + .2f && std::abs(here) > .3f) onArc(0, inner, x, z);
            toward(x, z); view(p.Yaw); session.ScriptedMove = 'W';
            if (std::hypot(p.Position.x - t.Door.x, p.Position.z - t.Door.z) < .8f && std::abs(p.Position.y - t.Door.y) < .8f)
            {
                mTowerDone.push_back(secs(mTowerTook + mTowerClock)); shot("5_out"); next(true, "down and out again");
            }
            else if (mTowerClock > 15) next(false, "not out of its door again: " + secs(std::hypot(p.Position.x - t.Door.x, p.Position.z - t.Door.z)) + " m from it");
            return;
        }
        default: return;
        }
    }

    void EaglesAscentGame::StartCreatures()
    {
        constexpr float WayHalf = 3.5f;   // m to either side of the way's middle its creatures keep to (it is paved 8 m wide)
        constexpr float AroundHalf = 5.f; // m to either side of a group around the way's line (from the way out to it)
        std::vector<std::vector<Journey::MountainPoint>> lines(1);
        for (size_t i = 0; i < mMap.Trail.size(); ++i) lines[0].push_back({mMap.Trail[i], WayHalf, static_cast<float>(i) * EaglesAscent::TrailStep});
        std::vector<int> caveLine(mMap.Caves().size(), -1);
        mCreatureList.clear();
        int group = 0;
        for (const auto& p : mMap.Placements)
        {
            int line = 0;
            float half = WayHalf;
            if (p.Cave >= 0)
            {
                const auto& cave = mMap.Caves()[static_cast<size_t>(p.Cave)].Line;
                if (caveLine[static_cast<size_t>(p.Cave)] < 0)
                {
                    caveLine[static_cast<size_t>(p.Cave)] = static_cast<int>(lines.size());
                    lines.emplace_back();
                    float along = 0;
                    for (size_t i = 0; i < cave.size(); ++i)
                    {
                        if (i > 0) along += std::sqrt((cave[i].X - cave[i - 1].X) * (cave[i].X - cave[i - 1].X) + (cave[i].Y - cave[i - 1].Y) * (cave[i].Y - cave[i - 1].Y) +
                                                      (cave[i].Z - cave[i - 1].Z) * (cave[i].Z - cave[i - 1].Z));
                        lines.back().push_back({{cave[i].X, cave[i].Y, cave[i].Z}, std::max(.6f, cave[i].Half - .6f), along});
                    }
                }
                line = caveLine[static_cast<size_t>(p.Cave)];
                for (const auto& point : cave) half = std::min(half, std::max(.6f, point.Half - .6f));
            }
            float at = p.At, lo = p.Lo, hi = p.Hi;
            if (p.Around && p.Spur.size() >= 2)
            {   // a group around the way: its own line, from the way's middle out to its place and on past it (PlaceAround)
                line = static_cast<int>(lines.size());
                lines.emplace_back();
                float along = 0;
                for (size_t i = 0; i < p.Spur.size(); ++i)
                {
                    if (i > 0)
                    {
                        const XMFLOAT3 a = p.Spur[i - 1], b = p.Spur[i];
                        along += std::sqrt((b.x - a.x) * (b.x - a.x) + (b.y - a.y) * (b.y - a.y) + (b.z - a.z) * (b.z - a.z));
                    }
                    lines.back().push_back({p.Spur[i], AroundHalf, along});
                }
                half = AroundHalf; at = p.SpurAt; lo = 0; hi = along;
            }
            const XMFLOAT3 ahead{std::sin(p.Yaw), 0, std::cos(p.Yaw)}, right{std::cos(p.Yaw), 0, -std::sin(p.Yaw)};
            for (size_t k = 0; k < p.Kinds.size(); ++k)
            {
                Journey::MountainCreature c;
                c.Kind = Journey::KindByName(p.Kinds[k]);
                if (c.Kind < 0) continue;
                c.Id = p.Boss ? p.Id : p.Id + "." + std::to_string(k);
                c.Group = group; c.Line = line; c.Yaw = p.Yaw; c.At = at; c.Lo = lo; c.Hi = hi; c.Roam = p.Roam;
                const float side = k == 0 ? 0.f : (k == 1 ? -1.f : 1.f) * std::min(1.1f + .45f * Journey::KindHeight(c.Kind), half - .3f);
                const float back = k == 0 ? 0.f : -1.4f;
                c.Home = {p.P.x + right.x * side + ahead.x * back, p.P.y, p.P.z + right.z * side + ahead.z * back};
                mCreatureList.push_back(c);
            }
            ++group;
        }
        mCreatures.SetMountainLines(lines);
        mCreatures.SetMountainCreatures(mCreatureList, mSavedBeaten);
        mBeatenWritten = mCreatures.MountainBeaten().size();
    }

    std::wstring EaglesAscentGame::BackTitle() const
    {
        return mMap.Nests.empty() ? L"BACK AT THE CHECKPOINT" : mMap.Checkpoint == 0 ? L"BACK ON THE SHORE" : L"BACK AT THE EAGLE NEST";
    }

    // eagles-ascent.sav: "rules 4" (0.5.5: her souls), "nest <station>", "souls <n>" (of the element she gathers),
    // "potions <n>", "gear <g>", then "beaten <id>" for every creature she has beaten, "jar <id>" for every clay jar she
    // has broken and "soul <id>" for every soul standing about she has taken. A save of an older version is not read as
    // progress: the climb from the shore (the owner, 2026-11-29, of 0.5.3's and 0.5.4's "rules 3", her gears by quests and
    // crystals: "the people who has other versions and has prrogress that doesnt count"; 2026-11-22, of the nine levels'
    // before them). Its file stays as it is until she saves at a nest, or her souls make her a new gear.
    void EaglesAscentGame::LoadSave()
    {
        if (mSavePath.empty())
        {   // (the tour's own save, once set, stays: Tour reads it back)
            const std::string named = Env(AscentSaveEnvironmentVariable);
            mSaveTest = !named.empty();
            mSavePath = mSaveTest ? std::filesystem::path(named) : ResolveDoorwaysSettingsPaths().Player.parent_path() / AscentSaveFileName;
        }
        mSavedNest = 0; mSavedBeaten.clear(); mSavedGrowth = {}; mSavedJars.clear(); mSavedLeft.clear(); mSavedSouls.clear();
        if (mMap.Nests.empty()) return;
        std::ifstream in(mSavePath);
        if (!in) return;
        std::string word;
        int rules = 1; bool any = false;
        while (in >> word)
        {
            if (word[0] == '#') { std::getline(in, word); continue; }
            any = true;
            if (word == "rules") in >> rules;
            else if (word == "nest") in >> mSavedNest;
            else if (word == "beaten") { std::string id; if (in >> id) mSavedBeaten.push_back(id); }
            else if (word == "souls") in >> mSavedGrowth.Souls;
            else if (word == "potions") in >> mSavedGrowth.Potions;
            else if (word == "gear") in >> mSavedGrowth.Gear;
            else if (word == "jar") { std::string id; if (in >> id) mSavedJars.push_back(id); }
            else if (word == "left") { std::string id; if (in >> id) mSavedLeft.push_back(id); }   // (0.5.6: its potion stands there still)
            else if (word == "soul") { std::string id; if (in >> id) mSavedSouls.push_back(id); }
            // (0.5.3 and 0.5.4's "crystals" and "quest" lines, and a "place" line from before 2026-11-21: skipped)
            else std::getline(in, word);
        }
        if (mSavedNest < 0 || mSavedNest >= static_cast<int>(mMap.Stations.size()) || !mMap.Stations[static_cast<size_t>(mSavedNest)].Checkpoint) mSavedNest = 0;
        if (any && rules < 4)
        {   // a save from before her souls (0.5.3's and 0.5.4's gears by quests, 0.5.2's nine levels, or older): she starts
            // the climb again (the owner, 2026-11-29 and 2026-11-22)
            mSavedNest = 0; mSavedBeaten.clear(); mSavedGrowth = {}; mSavedJars.clear(); mSavedLeft.clear(); mSavedSouls.clear();
        }
        AscentGrowth::Clamp(mSavedGrowth);
    }

    void EaglesAscentGame::WriteSave() const
    {
        if (GameSession().Unattended && !mSaveTest) return;   // (an unattended run never touches a player's save)
        std::error_code ignored;
        std::filesystem::create_directories(mSavePath.parent_path(), ignored);
        std::ofstream out(mSavePath, std::ios::trunc);
        out << "# The Eagle's Ascent: the Eagle Nest she saved at (H there), her souls of the element she gathers (0.5.5), her potions,\n";
        out << "# her gear (0 her own .. 3), the creatures she has beaten, the clay jars she has broken (left: its potion stands there still, 0.5.6),\n";
        out << "# the souls she has taken, as they were when she saved\n";
        out << "rules 4\n";
        out << "nest " << mSavedNest << "\n";
        out << "souls " << mSavedGrowth.Souls << "\n";
        out << "potions " << mSavedGrowth.Potions << "\n";
        out << "gear " << mSavedGrowth.Gear << "\n";
        for (const auto& id : mSavedBeaten) out << "beaten " << id << "\n";
        for (const auto& id : mSavedJars) out << "jar " << id << "\n";
        for (const auto& id : mSavedLeft) out << "left " << id << "\n";
        for (const auto& id : mSavedSouls) out << "soul " << id << "\n";
    }

    void EaglesAscentGame::SaveHere(int station, bool quiet)
    {
        mSavedNest = station; mMap.Checkpoint = station;
        mSavedGrowth = mGrowth;
        if (mCreaturesOn) mSavedBeaten = mCreatures.MountainBeaten();
        if (mWayside.Laid()) { mSavedJars = mWayside.BrokenIds(); mSavedLeft = mWayside.LeftIds(); }
        if (mStanding.Laid()) mSavedSouls = mStanding.TakenIds();
        WriteSave();
        if (quiet) return;
        mSavedMark = 2.5f;
        Notify(L"SAVED", Words(mMap.Stations[static_cast<size_t>(station)].Name) + L". If she falls, she wakes here, as she is now.", 4);
        Sound::Play("world/bell", .7f, 0);
    }

    void EaglesAscentGame::RollBack()
    {
        mGrowth = mSavedGrowth;
        mFormShown = AscentGrowth::Form(mGrowth);
        if (mWayside.Laid()) mWayside.Restore(mSavedJars, mSavedLeft);
        // her souls as saved: those she took since wait where they were again, those on their way to her are gone
        mSoulsFx.ClearGoing(); mSoulsOnWay = 0; mSoulsFull = 0; mSoulsFromSet = false; mSoulsShown = -1;
        if (mStanding.Laid()) mStanding.Restore(mSavedSouls, mSoulsFx);
        if (mCreaturesOn) { mCreatures.SetMountainCreatures(mCreatureList, mSavedBeaten); mBeatenWritten = mCreatures.MountainBeaten().size(); }
        mMap.Checkpoint = mSavedNest;
    }

    void EaglesAscentGame::StudioIn(WorldState& world)
    {
        if (mStudio) return;
        auto& p = world.MainPlayer;
        mStudioFrom = p; mStudio = true;
        p.Position.y = StudioHeight;   // (over the summit: round her only sky, and the mountain far under her in the haze)
        p.GroundY = p.TargetGroundY = StudioHeight; p.IsGrounded = true; p.VerticalVelocity = 0;
    }

    void EaglesAscentGame::StudioKeep(WorldState& world)
    {
        if (!mStudio) return;
        const auto& p = world.MainPlayer;
        if (std::abs(p.Position.x - mStudioFrom.Position.x) < .001f && std::abs(p.Position.z - mStudioFrom.Position.z) < .001f && std::abs(p.Position.y - StudioHeight) < .001f) return;
        mStudio = false; StudioIn(world);
    }

    void EaglesAscentGame::StudioOut(WorldState& world)
    {
        if (!mStudio) return;
        world.MainPlayer = mStudioFrom; mStudio = false;
    }

    int EaglesAscentGame::NestAt(const XMFLOAT3& at) const
    {
        const XMFLOAT3& p = mStudio ? mStudioFrom.Position : at;   // (on her window's stage: where she really stands)
        for (const auto& n : mMap.Nests)
            if (std::hypot(p.x - n.P.x, p.z - n.P.z) < EaglesAscent::NestReach + 1.2f && std::abs(p.y - n.P.y) < 3) return n.Station;
        return -1;
    }

    // Her souls (0.5.5): see EaglesAscentGame.h. Those within her reach (0.5.6; her touch until then) are taken and go into her, counted at once (a save made
    // as they fly keeps them), her bar filling as each reaches her; full a moment, she becomes its element.
    void EaglesAscentGame::Souls(DoorwaysGameHost& host, float dt, bool alive)
    {
        auto& world = host.World; const auto& p = world.MainPlayer; auto& kit = GetNyxaraKit();
        if (!mStanding.Laid()) LaySouls(world);
        if (!mStanding.Laid()) return;
        const int element = SoulElement();
        if (mSoulsShown != element) { mSoulsFx.Restyle(element); mSoulsShown = element; }   // (those standing: of the element she gathers)
        const float tall = 1 + FormScale * static_cast<float>(AscentGrowth::Form(mGrowth));
        if (alive && mSoulsFromSet && !mStudio)
        {   // those near her (0.5.6: within SoulTakeReach, 2 m; until then her body's touch), her way swept
            const TakeReach take = ReachOf(kit.Riding(), p.TraversalMode == DoorwaysPlayerTraversalMode::Flight, tall);
            for (const int i : mStanding.Touch(mSoulsFrom, p.Position, take.Across, take.Below, take.Above))
            {
                const auto& pl = mStanding.Places()[static_cast<size_t>(i)];
                if (pl.Key >= 0) mSoulsFx.Take(pl.Key);
                else mSoulsFx.Release(pl.P, 1, element);   // (not standing yet: out from where it waited)
                mStanding.Forget(i);
                if (mGrowth.Gear < 3) { ++mGrowth.Souls; ++mSoulsOnWay; }   // (all three hers: they still come to her, for nothing)
                Sound::Play("world/charm", .5f, .15f);
                if (mTrace) Evidence(world, ("soul_taken_" + pl.Id).c_str());
            }
        }
        mSoulsFrom = p.Position; mSoulsFromSet = true;
        mStanding.Show(mSoulsFx, p.Position, world.MainCamera.Position, element);
        const XMFLOAT3 herDrawn = Doorways::DoorwaysPlayerDrawnPosition(p);   // (the souls fly into her as she is drawn: Player::DrawnOffset)
        const auto reached = mSoulsFx.Update(dt, {herDrawn.x, herDrawn.y + 1.1f * tall, herDrawn.z});
        if (reached.Total > 0)
        {
            mSoulsOnWay = (std::max)(0, mSoulsOnWay - reached.Total);
            Sound::Play("world/crystal", .45f, .12f);
        }
        // her bar full a moment: she becomes its element
        if (alive && mGrowth.Gear < 3 && mGrowth.Souls - mSoulsOnWay >= SoulsPerElement)
        {
            if ((mSoulsFull += dt) >= SoulsBecomeAfter) Become(host);
        }
        else mSoulsFull = 0;
    }

    void EaglesAscentGame::LaySouls(const WorldState& world)
    {
        if (!world.RuntimeScene || !world.RuntimeScene->Loaded) return;
        mStanding.Lay(*world.RuntimeScene, mMap);
        mStanding.Restore(mSavedSouls, mSoulsFx);
        mSoulsShown = -1; mSoulsFromSet = false;
        char line[192];
        std::snprintf(line, sizeof line, "[EAGLES ASCENT] %zu souls stand about the mountain (%d asked), %d of them taken.\n", mStanding.Places().size(), mStanding.Asked,
                      static_cast<int>(mStanding.Places().size()) - mStanding.Left());
        OutputDebugStringA(line);
        if (mTrace) Evidence(world, ("souls_standing_" + std::to_string(mStanding.Places().size())).c_str());
        LoadMark("the souls standing about laid");
    }

    void EaglesAscentGame::Become(DoorwaysGameHost& host)
    {   // her bar full: she becomes its element at once (its burst round her here; her gear's look, light and moment the next
        // frame: ShowGear and the gear's block in Update; SHE BECOMES on the HUD), saved with all she has (if she falls she
        // wakes at her last nest wearing it); the souls standing about are of the next element from now
        const int element = SoulElement();
        mSoulsFx.Become(element, host.World.MainPlayer.Position);
        mGrowth.Souls -= SoulsPerElement; ++mGrowth.Gear;
        AscentGrowth::Clamp(mGrowth);
        mSoulsFull = 0;
        SaveHere(mSavedNest, true);
        Sound::Play("world/bell", .8f, 0);
        const std::wstring line = mGrowth.Gear >= 3 ? std::wstring(L"Wings, swords and armour, all new; saved. All three are hers.")
                                                    : std::wstring(L"Wings, swords and armour, all new; saved. Now ") + (mGrowth.Gear == 1 ? L"fire" : L"ice") +
                                                          L" souls fill her bar.";
        GetNyxaraKit().Notice(line.c_str(), 6.f);
        if (mTrace) Evidence(host.World, ("souls_she_becomes_" + std::to_string(element)).c_str());
    }

    void EaglesAscentGame::SoulsHud()
    {   // (NyxaraHud: the kit writes the rest of her HUD; her bar shows the souls that have reached her)
        auto& hud = NyxaraHud();
        hud.VitalsStyle = SoulVitals;
        hud.SoulElement = std::clamp(mGrowth.Gear, 0, 3);
        hud.SoulFill = mGrowth.Gear >= 3 ? 1.f : std::clamp(static_cast<float>(mGrowth.Souls - mSoulsOnWay) / static_cast<float>(SoulsPerElement), 0.f, 1.f);
        for (int e = 0; e < Doorways::NyxaraSouls::Elements; ++e) Doorways::NyxaraSouls::Colours(e, SoulDesign, hud.SoulColours[e]);
        hud.Potions = mGrowth.Potions; hud.PotionsMost = MaxPotions; hud.PotionKey = PotionKey;
    }

    void EaglesAscentGame::Collect(const Wayside::Gain& gain)
    {   // what the jars she broke held (0.5.5): her souls, let out to fly into her (counted as they set out), and potions (she
        // carries MaxPotions: one more stands where its jar stood until she has room for it, 0.5.6; Wayside::Strike has
        // counted them so: gain.Left)
        auto& kit = GetNyxaraKit();
        if (gain.Jars > 0)
        {
            Sound::Play("combat/blow_2", .7f, .15f);
            Sound::Play("world/chest", .45f, .2f);
            kit.Effect(gain.At, {.75f, .45f, .28f, 1}, 22 * gain.Jars, 3.f, .2f);   // the clay's dust
        }
        if (gain.Souls > 0)
        {
            mSoulsFx.Release(gain.SoulsAt, gain.Souls, SoulElement());
            if (mGrowth.Gear < 3) { mGrowth.Souls += gain.Souls; mSoulsOnWay += gain.Souls; }
        }
        const int potions = std::clamp(MaxPotions - mGrowth.Potions, 0, gain.Potions);
        mGrowth.Potions += potions;
        if (potions > 0) { Sound::Play("world/gift", .7f, 0); kit.Effect(gain.At, {1.f, .35f, .4f, 1}, 24, 3.5f, .24f); }
        else if (gain.Left > 0) Sound::Play("world/gift", .35f, 0);
        std::wstring what;
        if (potions > 0) what = L"+" + std::to_wstring(potions) + (potions == 1 ? L" potion" : L" potions");
        if (gain.Left > 0) what += (what.empty() ? L"" : L"   ") + std::wstring(gain.Left == 1 ? L"a potion left here: she carries five" : L"potions left here: she carries five");
        if (!what.empty()) kit.Notice(what.c_str(), 2.f);
        else if (gain.Jars > 0 && gain.Souls == 0) kit.Notice(gain.Jars == 1 ? L"Empty." : L"Nothing in them.", 1.2f);
    }

    // A potion she had no room for stands where its jar stood (Wayside, 0.5.6; the owner, 2026-11-29: "leave it on the ground so
    // she can pick if she comes back"): hers as she comes near it with room for it, on foot, in flight or on her horse, as
    // near as for her souls (ReachOf: 2 m) and her way swept each frame.
    void EaglesAscentGame::LeftPotions(DoorwaysGameHost& host, bool alive)
    {
        const auto& p = host.World.MainPlayer; auto& kit = GetNyxaraKit();
        if (!mWayside.Laid()) return;
        const float gone = std::sqrt((p.Position.x - mPotionFrom.x) * (p.Position.x - mPotionFrom.x) + (p.Position.y - mPotionFrom.y) * (p.Position.y - mPotionFrom.y) +
                                     (p.Position.z - mPotionFrom.z) * (p.Position.z - mPotionFrom.z));
        if (alive && !mStudio && mPotionFromSet && gone <= AscentSouls::Jump && mGrowth.Potions < MaxPotions)   // (over Jump: she was put elsewhere)
        {
            const float tall = 1 + FormScale * static_cast<float>(AscentGrowth::Form(mGrowth));
            const TakeReach take = ReachOf(kit.Riding(), p.TraversalMode == DoorwaysPlayerTraversalMode::Flight, tall);
            XMFLOAT3 at{};
            if (const int took = mWayside.TakeLeft(mPotionFrom, p.Position, take.Across, take.Below, take.Above, MaxPotions - mGrowth.Potions, at); took > 0)
            {
                mGrowth.Potions += took;
                Sound::Play("world/gift", .7f, 0);
                kit.Effect(at, {1.f, .35f, .4f, 1}, 24, 3.5f, .24f);
                kit.Notice((L"+" + std::to_wstring(took) + (took == 1 ? L" potion" : L" potions")).c_str(), 2.f);
                if (mTrace) Evidence(host.World, ("potions_taken_up_" + std::to_string(took)).c_str());
            }
        }
        mPotionFrom = p.Position; mPotionFromSet = true;
    }

    void EaglesAscentGame::NewClimb(DoorwaysGameHost& host)
    {
        mSavedNest = 0; mSavedBeaten.clear(); mReached = 0;
        mSavedGrowth = {}; mGrowth = {}; mFormShown = 0; mSavedJars.clear(); mSavedLeft.clear(); mSavedSouls.clear();
        if (mWayside.Laid()) mWayside.Restore({});
        mSoulsFx.ClearGoing(); mSoulsOnWay = 0; mSoulsFull = 0; mSoulsFromSet = false; mSoulsShown = -1;
        if (mStanding.Laid()) mStanding.Restore({}, mSoulsFx);
        std::error_code ignored;
        if (!GameSession().Unattended || mSaveTest) std::filesystem::remove(mSavePath, ignored);
        if (mCreaturesOn) mCreatures.SetMountainCreatures(mCreatureList, {});
        mBeatenWritten = 0;
        mMap.Checkpoint = 0;
        mPinned = false; mPinReached = 0;   // (her pin with the rest)
        mMap.Visit(host, 0);
        Notify(L"A NEW CLIMB", L"From the shore. Her save is forgotten: her growth, the creatures she beat, the jars, the souls.", 4);
    }

    // An Eagle Nest (the owner, 2026-11-19: "place something like Eagle Nest that will be save spots for nyxara"): the
    // map's own model (EaglesAscent::NestModel, art/map/eagle_nest), or, when it has not been compiled, a ring of sticks
    // drawn here. Out of every nest but the one she rested in last a pale gold light rises, so she sees it from afar.
    void EaglesAscentGame::DrawNests(Renderer& renderer, const WorldState& world, const XMMATRIX& viewProjection)
    {
        if (mMap.Nests.empty()) return;
        renderer.ResetDefaultWorldRenderState(); renderer.BindDoorwaysSkinningDisabled();
        const XMFLOAT3 eye = world.MainCamera.Position;
        ID3D11ShaderResourceView* white = renderer.mWhiteTextureView.Get();
        const auto surface = [](ID3D11ShaderResourceView* texture, XMFLOAT4 tint, float emission, bool blend)
        {
            Material m{};
            m.Diffuse = tint; m.DiffuseMap = texture; m.TexTransform = {1, 1, 0, 0}; m.MetallicFactor = 0; m.RoughnessFactor = .9f;
            m.SpecularColor = {0, 0, 0, 0}; m.EmissiveStrength = emission; m.DoubleSided = true; m.ReceiveFog = true;
            if (blend) m.AlphaMode = DoorwaysMaterialAlphaMode::Blend;
            return m;
        };
        const Material wood[3] = {surface(white, {.30f, .22f, .14f, 1}, .03f, false), surface(white, {.21f, .15f, .10f, 1}, .03f, false),
                                  surface(white, {.40f, .35f, .29f, 1}, .03f, false)};
        const Material floor = surface(white, {.16f, .12f, .08f, 1}, .02f, false);
        const Material down = surface(white, {.86f, .84f, .80f, 1}, .10f, false), tip = surface(white, {.10f, .09f, .09f, 1}, .02f, false);
        std::vector<std::pair<XMFLOAT3, float>> lights;
        for (const auto& n : mMap.Nests)
        {
            const float dx = n.P.x - eye.x, dz = n.P.z - eye.z;
            if (dx * dx + dz * dz > 450.f * 450.f) continue;
            if (n.Station != mMap.Checkpoint) lights.push_back({n.P, std::sqrt(dx * dx + dz * dz)});
            if (mMap.NestModels) continue;   // the nest is the map's model (EaglesAscent::NestModel); else these sticks
            const XMMATRIX where = XMMatrixRotationY(n.Yaw) * XMMatrixTranslation(n.P.x, n.P.y, n.P.z);
            unsigned seed = 2654435761u * static_cast<unsigned>(n.Station + 1);
            const auto random = [&seed]() { seed = seed * 1664525u + 1013904223u; return static_cast<float>(seed >> 8) / 16777216.f; };
            // the rim: three rounds of sticks laid along the ring, each tipped and turned a little
            for (int layer = 0; layer < 3; ++layer)
            {
                const float r = 1.55f - .15f * static_cast<float>(layer), y = .13f + .17f * static_cast<float>(layer);
                const int count = 30 - 4 * layer;
                for (int i = 0; i < count; ++i)
                {
                    const float a = XM_2PI * (static_cast<float>(i) + .37f * static_cast<float>(layer) + .3f * random()) / static_cast<float>(count);
                    const float length = .85f + .55f * random(), thick = .055f + .045f * random();
                    const XMMATRIX stick = XMMatrixScaling(thick, thick, length) * XMMatrixRotationX((random() - .5f) * .55f) *
                                           XMMatrixRotationY(a + XM_PIDIV2 + (random() - .5f) * .75f) *
                                           XMMatrixTranslation(std::sin(a) * r, y + (random() - .5f) * .08f, std::cos(a) * r) * where;
                    renderer.DrawBox(stick, viewProjection, wood[(i + layer) % 3]);
                }
            }
            // its floor: short sticks matted across it, on a bed of dark twigs
            for (int k = 0; k < 4; ++k)
                renderer.DrawBox(XMMatrixScaling(2.35f, .06f, 2.35f) * XMMatrixRotationY(XM_PIDIV4 * .5f * static_cast<float>(k)) * XMMatrixTranslation(0, .05f, 0) * where,
                                 viewProjection, floor);
            for (int i = 0; i < 18; ++i)
            {
                const float a = XM_2PI * random(), r = 1.15f * std::sqrt(random());
                renderer.DrawBox(XMMatrixScaling(.05f, .05f, .6f + .5f * random()) * XMMatrixRotationY(XM_2PI * random()) *
                                 XMMatrixTranslation(std::sin(a) * r, .1f, std::cos(a) * r) * where, viewProjection, wood[i % 3]);
            }
            // three white feathers with dark tips, caught in the rim and lying in it
            for (int f = 0; f < 3; ++f)
            {
                const float a = XM_2PI * (static_cast<float>(f) + random() * .6f) / 3.f, r = f == 2 ? .5f : 1.3f;
                const XMMATRIX lie = XMMatrixRotationX(f == 2 ? .08f : -.5f) * XMMatrixRotationY(a + 1.2f * random()) *
                                     XMMatrixTranslation(std::sin(a) * r, f == 2 ? .14f : .55f, std::cos(a) * r) * where;
                renderer.DrawBox(XMMatrixScaling(.11f, .012f, .5f) * lie, viewProjection, down);
                renderer.DrawBox(XMMatrixScaling(.11f, .014f, .1f) * XMMatrixTranslation(0, 0, .28f) * lie, viewProjection, tip);
            }
        }
        // the light out of the nests she has not rested in: soft gold cards, one over another, facing the camera
        auto& kit = GetNyxaraKit();
        if (!lights.empty() && kit.GlowTexture())
        {
            renderer.SetAlphaBlendingEnabled(true);
            renderer.SetDepthWriteEnabled(false);
            for (const auto& [at, distance] : lights)
            {
                const float pulse = .75f + .25f * std::sin(mClock * 1.6f + at.x), fade = std::clamp((450.f - distance) / 120.f, 0.f, 1.f) * std::clamp((distance - 2.f) / 6.f, 0.f, 1.f);
                for (int k = 0; k < 4; ++k)
                {
                    const XMFLOAT3 c{at.x, at.y + .6f + 1.1f * static_cast<float>(k), at.z};
                    XMFLOAT3 to{eye.x - c.x, 0, eye.z - c.z};
                    const float len = std::max(1e-3f, std::sqrt(to.x * to.x + to.z * to.z)); to.x /= len; to.z /= len;
                    const float size = 1.6f - .3f * static_cast<float>(k);
                    XMMATRIX m = XMMatrixIdentity();
                    m.r[0] = XMVectorSet(to.z * size, 0, -to.x * size, 0); m.r[1] = XMVectorSet(0, size * 1.6f, 0, 0);
                    m.r[2] = XMVectorSet(to.x, 0, to.z, 0); m.r[3] = XMVectorSet(c.x, c.y, c.z, 1);
                    const Material glow = surface(kit.GlowTexture(), {1.f, .82f, .42f, (.34f - .06f * static_cast<float>(k)) * pulse * fade}, 1, true);
                    renderer.BindDoorwaysMaterialTexture(glow);
                    for (const auto& submesh : kit.QuadMesh().Submeshes)
                        renderer.DrawDoorwaysGpuSubmesh(kit.QuadMesh(), submesh, m, viewProjection, glow, false, true);
                }
            }
        }
        renderer.ResetDefaultWorldRenderState(); renderer.BindDoorwaysSkinningDisabled();
    }
}
