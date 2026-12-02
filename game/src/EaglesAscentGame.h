#pragma once

#include "AscentGrowth.h"
#include "AscentSouls.h"
#include "DoorwaysGame.h"
#include "EaglesAscent.h"
#include "Growth.h"
#include "Journey.h"
#include "Wayside.h"
#include "AscentGrass.h"
#include "AscentTrees.h"
#include "MountainView.h"
#include "HerShowcase.h"
#include "AscentMap.h"
#include "CityFolk.h"
#include "NyxaraSouls.h"

#include <array>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>

// The Eagle's Ascent: Map A on its own, another way into the game than the road (CaucasianEagle.exe --eagles-ascent).
// Nyxara climbs from the sea to Amiran's court at 4,200 m, on foot and in flight, with the road's controls, start screen,
// settings, sound and HUD. The map's rules are EaglesAscent (EaglesAscent.h), the same code Map Lab tests.
// Since 2026-11-20 (the owner's map plan) it has the road's creatures, in small groups along the way and in caves beside
// it, never more than three alive at once, and four bosses: the Gveleshapi, the Giant, the Devi Lord and the Eagle in
// Amiran's court (Journey::UpdateMountain; where they are: art/map/ascent_creatures.py). Nine Eagle Nests are the only
// places she is saved.
// 0.5 (the owner, 2026-11-20): her wings are her flight (10 s, then longer with each gear); nothing heals her but potions
// (Z), found in the clay jars beside every road (Wayside). H at any Eagle Nest saves her, as often as she likes: the nest,
// her growth, the creatures she has beaten, the jars she has broken, the souls she has taken.
// 0.5.5 (the owner, 2026-11-29): she grows by her souls (AscentSouls, NyxaraSouls; GameConstants: SoulsPerElement): 120
// wind souls make her THE HIGHLANDS, 120 fire AMIRANI'S FIRE, 120 ice MOONLIT. They stand on the towers' tops, on the
// rings and in the cliff cities (hers from two metres since 0.5.6: SoulTakeReach; by her touch before), and a few are in
// the jars (they fly into her). Her quests and their
// crystals, 0.5.3 to 0.5.4, are gone.
// When she falls she wakes at the nest she saved at, whole, and all since that save is undone: the creatures she beat
// since stand on the way again, the jars she broke since are whole, the souls she took since wait where they were.
namespace CaucasianEagle
{
    class Ui;
    // The switch or the environment variable asks for the Eagle's Ascent (main.cpp registers the module).
    bool EaglesAscentRequested();

    class EaglesAscentGame final : public Doorways::IDoorwaysGame
    {
    public:
        void Configure(Doorways::DoorwaysGameSession& session) override;
        bool Prepare(Doorways::DoorwaysGameHost& host, std::string& error) override;
        float ScaleFrameTime(float realDeltaTime, bool inputAllowed) override;
        void Update(Doorways::DoorwaysGameHost& host, float deltaTime, float realDeltaTime, bool inputAllowed) override;
        void Draw(Renderer& renderer, const WorldState& world, const DirectX::XMMATRIX& viewProjection) override;
        void DrawShadowCasters(Renderer& renderer, const WorldState& world, const DirectX::XMMATRIX& lightViewProjection) override;
        void AdjustEnvironment(EnvironmentSettings& environment) override;
        bool DrawHud(const DoorwaysHudRenderContext& context, HudTextRenderer& text) override;
        void DrawStartScreen(const DoorwaysHudRenderContext& context, HudTextRenderer& text, bool focused) override;
        // the loading screen while the program starts (0.5.6): StartScreen::DrawLoading
        void DrawLoadingScreen(const DoorwaysHudRenderContext& context, HudTextRenderer& text, float progress, const std::string& step) override;

    private:
        bool Press(int key, bool allowed);
        void Notify(const std::wstring& title, const std::wstring& line, float seconds);
        void Smoke(Doorways::DoorwaysGameHost& host, float realDeltaTime);
        void Climb(Doorways::DoorwaysGameHost& host, float dt);
        void Evidence(const WorldState& world, const char* event);
        void StartCreatures();                     // the placing model's creatures on their lines (Journey::SetMountainLines)
        // What used to be done in the climb's first frame, done as the program starts (2026-11-28, the owner: "make sure the
        // game loads when .exe file is starting and not when we start game"): the groups around the way placed on the
        // ground, the engine's steep walls and her flying body's solid found, the clay jars laid, the townspeople placed,
        // her gear's look put on. CAUCASIAN_EAGLE_LOAD_AT_PLAY=1: in the first frame, as before (a test's baseline).
        void ReadyAtStart(Doorways::DoorwaysGameHost& host);
        void ShowGear(Doorways::DoorwaysGameHost& host);   // her gear's look and light (NyxaraLooks, NyxaraKit), mGearShown
        void PlaceAroundNow(Doorways::DoorwaysGameHost& host);   // the groups around the way on the ground, the creatures on their lines
        int mFrames = 0;                           // frames of the climb so far (the load's log)
        bool mLoadTest = false; float mLoadClock = -1;   // (CAUCASIAN_EAGLE_LOAD_TEST=1: Play pressed for the load's log, and out)
        void LoadSave();                           // the last nest and the beaten (AscentSaveFileName)
        void WriteSave() const;
        void NewClimb(Doorways::DoorwaysGameHost& host);   // from the shore, the nests and the beaten forgotten
        void SaveHere(int station, bool quiet = false);   // H at a nest: all she is and has done, saved (WriteSave); quiet: a gear she became
        void RollBack();                           // back to the save: her growth, the creatures, the jars, the souls
        int NestAt(const DirectX::XMFLOAT3& p) const;   // the station of the nest she stands in; -1
        void Collect(const Wayside::Gain& gain);   // what a jar gave her (its souls let out, a potion; one she has no room for left there)
        // (0.5.6) A potion left where its jar stood: hers as she comes within SoulTakeReach of it with room for it, each frame once the kit has
        // moved her (on foot, in flight or on her horse, her way swept as for her souls).
        void LeftPotions(Doorways::DoorwaysGameHost& host, bool alive);
        // Her souls (0.5.5), each frame once the kit has moved her: those within SoulTakeReach of her way taken and sent into her, those near her
        // standing and the further ones glowing, those that reach her counted; her bar full, she becomes its element
        // (Become: her next gear, at once, and saved, as a set of her quests gave it until 0.5.4); her HUD's part of it.
        void Souls(Doorways::DoorwaysGameHost& host, float dt, bool alive);
        void LaySouls(const WorldState& world);    // their places found on the map's ground (once it is up), as her save has them
        void Become(Doorways::DoorwaysGameHost& host);
        void SoulsHud();                           // NyxaraHud's soul bar (RINGS), and her potions beside it
        int SoulElement() const { return (std::min)(mGrowth.Gear, 2); }   // the element of the souls she finds (all three hers: ice)
        // The souls' test (CAUCASIAN_EAGLE_DEMO=11, 2026-11-29; gather.tsv beside the evidence, pictures by its runner,
        // tools\gather-test.ps1): the souls laid (510: the towers', the rings', the cities', the jars'; the jars' 720 groups and
        // their 329 potions); she is put by souls on towers, rings and in cities and walks into each (taken, it reaches her,
        // her bar fills); a jar with souls broken (they fly into her); her bar full: THE HIGHLANDS at once, saved, the souls
        // standing about of fire now; a soul taken after the save given back when she falls (RollBack); the save read back.
        // GATHER_PASS or GATHER_FAIL.
        void GatherTest(Doorways::DoorwaysGameHost& host, float dt);
        void DrawNests(Renderer& renderer, const WorldState& world, const DirectX::XMMATRIX& viewProjection);
        std::wstring BackTitle() const;            // "BACK AT THE EAGLE NEST" (or the shore, or a checkpoint: no nests)
        // The creatures' tour (CAUCASIAN_EAGLE_DEMO=3, unattended): she is put on the way before every group and boss in
        // turn, up the mountain. Each must wake, stand on its ground, see her and come at her; then it falls and must be
        // beaten for good. Then every Eagle Nest is stood in and must save her there; then the save is read back and
        // nothing she beat may wake again. Writes tour.tsv beside the evidence file (and pictures into
        // CAUCASIAN_EAGLE_TOUR_SHOTS); ends CREATURES_PASS or CREATURES_FAIL.
        void Tour(Doorways::DoorwaysGameHost& host, float dt);
        // A boss filmed (CAUCASIAN_EAGLE_DEMO=12, unattended): she is put on the way before one boss
        // (CAUCASIAN_EAGLE_BOSS=<its id>, boss-eagle if none), kept whole, and it fights her for
        // CAUCASIAN_EAGLE_BOSS_SECONDS (40); CAUCASIAN_EAGLE_BOSS_FIGHT=1: she cuts back when it is close; =2 (a creature
        // of the way): she walks at it up the way, as a player goes, and cuts within reach, her left string and her
        // right in turn. Every 0.1 s
        // boss.tsv (beside the evidence) has its place, the ground it stands on, the highest walkable floor under it and
        // her place; a frame every CAUCASIAN_EAGLE_BOSS_EVERY s (0.5) into CAUCASIAN_EAGLE_TOUR_SHOTS. Ends BOSS_DONE.
        void BossFilm(Doorways::DoorwaysGameHost& host, float dt);
        bool mBossFilm = false, mBossFight = false, mBossWalk = false; std::string mBossId; float mBossFor = 40, mBossEvery = .5f, mBossClock = 0, mBossLog = 0, mBossShot = 0;
        int mBossPhase = 0, mBossShots = 0; Doorways::NyxaraKit::Keys mBossKeys;
        // CAUCASIAN_EAGLE_BOSS_KEYS="<seconds>:<key>,...": her keys by the film's clock, each down a tenth of a second (L, R
        // the mouse buttons, F, V, C, E, J for Space)
        std::vector<std::pair<float, char>> mBossTaps;
        // The camera swept (CAUCASIAN_EAGLE_DEMO=13, unattended): she stands on the way every CAUCASIAN_EAGLE_CAMERA_EVERY m
        // (600) facing up it, and the camera's pitch goes from its lowest to its highest in steps; at each, camera.tsv
        // (beside the evidence) has the pitch and the camera's distance and height from her, and a picture is taken.
        void CameraTest(Doorways::DoorwaysGameHost& host, float dt);
        bool mCameraTest = false; float mCamEvery = 600, mCamClock = 0, mCamAlong = 0; int mCamStep = -1;
        // CAUCASIAN_EAGLE_CAMERA_WALK="a:b,c:d": instead, she walks up the way from a to b m and back down, for each; every
        // frame camera-walk.tsv has her height and the camera's (its jumps on stairs, its distance from her) and where she
        // is in its view, a picture every 0.5 s
        std::vector<std::pair<float, float>> mCamWalks; int mCamWalk = 0, mCamWay = 0; float mCamShot = 0, mCamLastY = 0;
        // Off the way (CAUCASIAN_EAGLE_DEMO=14, unattended, 0.5.3; the owner: "i want whole mountain to be walkable beside
        // the paths we have"): every CAUCASIAN_EAGLE_SIDE_EVERY m (40) of the way, from CAUCASIAN_EAGLE_SIDE_FROM to _TO, she
        // is stood on it and runs straight off it, to its left and then to its right (going up), until she is 30 m off it, is
        // stopped, falls under the land, or 8 s pass. side.tsv (beside the evidence) has each run: how far she got, how far
        // she dropped, and why she stopped: free (30 m off), steep (ground too steep to stand on ahead), tree, water,
        // step (ground ahead more than a step over her), BLOCKED (stopped where the ground ahead is walkable: something
        // unseen holds her), FELL_THROUGH (under the land); a picture of each BLOCKED, FELL_THROUGH and timeout.
        void SideWalk(Doorways::DoorwaysGameHost& host, float dt);
        bool mSideWalk = false; int mSideSide = 0, mSideBad = 0; float mSideEvery = 40, mSideFrom = 20, mSideTo = 1e9f, mSideAlong = -1;
        float mSideClock = -1, mSideStill = 0, mSideUnder = 0, mSideLow = 0, mSideYaw = 0; DirectX::XMFLOAT3 mSideStart{}, mSideLast{};
        std::map<std::string, int> mSideCount;
        // CAUCASIAN_EAGLE_SIDE_FILM=1: every frame of each run in side-trace.tsv (where she is, grounded, the land's height
        // and its lowest, the walkable ground under her and over her), and a picture every 0.25 s
        bool mSideFilm = false; float mSideShot = 0; int mSideInto = 0, mSideWall = 0;
        // CAUCASIAN_EAGLE_SIDE_TRACE=1: the trace of every frame without the film's pictures;
        // CAUCASIAN_EAGLE_SIDE_FILM_EVERY=<s>: a picture so often (0.25)
        bool mSideTrace = false; float mSideShotEvery = .25f;
        bool mSideAhead = false;   // CAUCASIAN_EAGLE_SIDE_AHEAD=1: one run a place, up the way itself ("ahead"), not off it
        bool mSideJog = false;     // CAUCASIAN_EAGLE_SIDE_JOG=1: at her easy pace (3.2 m/s), not her run's (5.4); 14 s a run
        // CAUCASIAN_EAGLE_SIDE_DASH=1: she slides (F) off the way and runs on from where it leaves her: her slide against
        // the mountain's walls, at every place the test stands her
        bool mSideDash = false; Doorways::NyxaraKit::Keys mSideKeys;
        // The soul test (CAUCASIAN_EAGLE_DEMO=15, 2026-11-26): her soul, Q (THREAD STEP), at places along the way, every
        // CAUCASIAN_EAGLE_SOUL_EVERY m (400) from CAUCASIAN_EAGLE_SOUL_FROM m (60), but where she must fly: stood on the
        // way facing up it, a cut, and 0.15 s into it Q leaves it, out of the cut, and throws her on; W held as it throws her,
        // she runs on as soon as the throw is over (held under 0.35 s), 3 s on; Q takes her back to it. soul.tsv (beside the
        // evidence) has each place: how far her leaving carried her (short: walls stopped her before 4.5 m, counted, not
        // failed), how far she ran from it, how long her way back took (0.6 to 1.3 s), how far from it she ended (under
        // 0.15 m), how much of it was drawn, and whether she stood on the ground after. At the first place also: Q again
        // 0.8 s after she is in it does nothing (it rests 15 s from her return; "resting" in soul.tsv); Q in
        // flight does nothing; her window (I) opened and closed with her soul away keeps it, and her place; put at a nest
        // more than 30 m off, she lets it go. At the second: she takes wing away from it, and Q takes her back from the
        // air, onto her feet. SOUL_PASS or SOUL_FAIL; with CAUCASIAN_EAGLE_TOUR_SHOTS, pictures of the first three places
        // (and of her window, with her soul away).
        void SoulTest(Doorways::DoorwaysGameHost& host, float dt);
        // CAUCASIAN_EAGLE_DEMO=16: her horses on their rings: taken at a ring's first stable (G), ridden, every gap
        // leapt, one ridden at without a leap (over its brink it falls), the end of the ring held, given back at its last stable (G); jars broken by
        // its hooves (RideTest). ride.tsv beside the evidence.
        void RideTest(Doorways::DoorwaysGameHost& host, float dt);
        // her horses by ring (NyxaraHorses' kinds): the Karabakh, called the Caucasian horse here, on the first; the fire
        // horse on the second; the frost horse on the third (the owner, 2026-11-27)
        static constexpr int RingHorseCount = 3;
        static constexpr int RingHorse[RingHorseCount] = {2, 4, 5};
        bool mRideTest = false; int mRideBad = 0, mRideRing = 0, mRideStep = -1, mRideGap = 0, mRideJars = 0, mRideRingJars = 0, mRideLeapt = 0, mRideOnce = 0, mRideHomeDown = -1;
        bool mRideRefused = false, mRideJumped = false; float mRideClock = 0, mRideAside = 0, mRideStill = 0, mRideFrom = 0, mRideBest = 0, mRideLeapFrom = 0, mRideLeapAt = 0, mRideLand = 0, mRideAskFrom = 0;
        float mRideSide = 0, mRideOff = 0, mRideOffAt = 50, mRideOffFor = 48; DirectX::XMFLOAT3 mRideLeftAt{};   // (its ride off its way; where she left it)
        bool mRideJoined = false;   // (its horse on its way since it was taken: how far it strays counted from then)
        std::string mRideWhy;
        std::filesystem::path mRideShots; std::string mRideShotName; float mRideShotWait = 0;   // (ride-test.ps1 -Shots: pictures with the HUD, taken by its runner)
        // CAUCASIAN_EAGLE_DEMO=17: the cliff cities' townspeople (FolkTest). In each city she stands by the foot of its first
        // stairway, looking up at it, and then on a terrace of it (pictures, with CAUCASIAN_EAGLE_TOUR_SHOTS); for 14 s every one
        // of its people is watched: on the map's walkable ground (within 0.35 m, nine checks in ten), never in a house, its moves
        // changing, the carriers and the head walking (3 m at least). Then she stands 2.4 m before one at its place, and it
        // must turn to her (within 30 degrees) in 3 s; and three of them at their places, of kinds not pictured yet, are
        // pictured near (she 4.3 m off: not met). folk.tsv beside the evidence; FOLK_PASS or FOLK_FAIL.
        void FolkTest(Doorways::DoorwaysGameHost& host, float dt);
        bool mFolkTest = false; int mFolkBad = 0, mFolkCity = 0, mFolkStep = -1, mFolkGreet = -1, mFolkShot = 0; float mFolkClock = 0, mFolkCheck = 0;
        std::vector<int> mFolkShown;   // (its portraits: whom, by the city)
        std::vector<int> mFolkChecks, mFolkOff, mFolkInHouse, mFolkClips0; std::vector<float> mFolkWalked0;
        bool mSoulTest = false; int mSoulBad = 0, mSoulPlace = 0, mSoulStep = -1, mSoulOnce = 0, mSoulShort = 0, mSoulQuads = 0;
        float mSoulEvery = 400, mSoulFrom = 60, mSoulAlong = -1, mSoulClock = 0, mSoulYaw = 0, mSoulWay = 0, mSoulApart = 0, mSoulBack = 0, mSoulMiss = 0;
        DirectX::XMFLOAT3 mSoulStart{}, mSoulAt{}, mSoulWas{}; std::string mSoulWhy, mSoulOutOf; float mSoulHeld = 0, mSoulRest = 0;
        Doorways::NyxaraKit::Keys mSoulKeys;
        // CAUCASIAN_EAGLE_SLOW_MS=<n> (the unattended tests): every frame waits n thousandths of a second more, a slow
        // computer's frames. Measured where a test runs at 200 frames a second and more: 16, about 31 a second (the
        // engine makes two of its steps in each); 33, about 21 (three); 60, about 12 (five); 100 and more, 10 (six):
        // the engine's frame is a tenth of a second at the longest (App.cpp), and slower than that the game plays slowly
        int mSlowMs = 0;
        unsigned long long mSideSteep = 0, mSideSteepLast = 0;   // (the engine's steep walls' held moves, at the run's start and last frame)
        void Put(Doorways::DoorwaysGameHost& host, const DirectX::XMFLOAT3& at, float yaw);
        // The jars' test (CAUCASIAN_EAGLE_DEMO=4, unattended, 0.5): the jars laid; she is stood before groups
        // of jars up the mountain and cuts (her own blows: the kit's test pilot keys), and they must break; then saved at a
        // nest, more broken and souls and potions gained, and rolled back (as when she falls): all must be as saved; then the save
        // read back. Writes ways.tsv beside the evidence file (pictures into CAUCASIAN_EAGLE_TOUR_SHOTS); WAYS_PASS or WAYS_FAIL.
        void Ways(Doorways::DoorwaysGameHost& host, float dt);
        bool mWays = false; int mWaysPhase = 0, mWaysPick = 0, mWaysBad = 0; float mWaysClock = 0;
        int mWaysHad = 0, mWaysPotions = 0, mWaysWhole[3] = {};   // (her souls and potions as a cut began; the souls and potions in whole jars, the souls left standing)
        int mWaysLeft = 0, mWaysStep = 0; size_t mWaysLeftJar = 0;   // (the potions left on the ground as a cut began; the jars' test's last part: its step and its jar)
        // CAUCASIAN_EAGLE_WAYS_DASH=1: at each group she stands on the way beside it, facing it, and slides (F) through it
        // once in place of her three cuts (2026-11-25: her slide is a dash, and breaks the jars beside her way)
        bool mWaysDash = false; float mWaysFrom = 0;
        // her souls (0.5.5): those standing about (their places), all of them drawn (those standing, on their way, the far
        // glows); those on their way to her already counted in mGrowth.Souls (so a save made as they fly keeps them); where
        // her feet were last frame (her way, swept for touches); her bar held full a moment before she becomes it
        AscentSouls mStanding; Doorways::NyxaraSouls mSoulsFx; bool mSoulsOn = false;
        std::vector<std::string> mSavedSouls;      // the souls standing about she had taken, as saved
        int mSoulsOnWay = 0, mSoulsShown = -1;     // (counted, not yet reached her; the element those standing show)
        DirectX::XMFLOAT3 mSoulsFrom{}; bool mSoulsFromSet = false; float mSoulsFull = 0;
        // the souls' test (GatherTest)
        bool mGather = false; int mGatherStep = 0, mGatherBad = 0, mGatherPick = 0, mGatherHad = 0, mGatherTaken = 0, mGatherJar = -1, mGatherWhole = 0;
        float mGatherClock = 0, mGatherAt = -1, mGatherFrom = 0, mGatherNear = 0; int mGatherSaved = 0;
        std::vector<int> mGatherPicks; std::string mGatherWhat; Doorways::NyxaraKit::Keys mGatherKeys;
        std::vector<DirectX::XMFLOAT3> mGatherStarts; int mGatherTry = 0;   // (where she may walk to a soul from: tried in turn)
        bool mGatherWithin = false;   // (put within its reach: a tower's top too small to stand out of it; it must be hers at once)
        // The nature test (CAUCASIAN_EAGLE_DEMO=5, 2026-11-20): the grass fields seen at spots up the mountain (pictures,
        // tufts drawn, frame time), then she runs at trunks beside the way and must not go into or through any.
        // nature.tsv beside the evidence; NATURE_PASS or NATURE_FAIL.
        void Nature(Doorways::DoorwaysGameHost& host, float dt);
        // The ground probe (CAUCASIAN_EAGLE_DEMO=6, 2026-11-21, the owner: "whole mountain's grounds or walls should have
        // collisions"): every 16 m over the near and the outer land, where the land is above the sea, the engine's
        // collision is asked for ground she can stand on within 8 m of the land drawn there; where there is none, the
        // land too steep there (by the land's heights, or by the collision's steep faces holding a body as hers: the
        // carved rock, since 2026-11-29 its own collision away from the route too) is a wall. ground.tsv; GROUND_PASS
        // when there is no hole.
        void GroundProbe(Doorways::DoorwaysGameHost& host);
        bool mGround = false; int mGroundWait = 0;
        void NatureMenu(Doorways::DoorwaysGameHost& host);
        bool mNature = false; int mNatPhase = 0, mNatPick = 0, mNatBad = 0, mNatFrames = 0, mNatThrough = 0, mNatReached = 0;
        float mNatClock = 0, mNatMs = 0, mNatClosest = 0;
        int mNatFilm = -1;   // the nature test's wind station: the last of its frames taken
        std::vector<DirectX::XMFLOAT3> mNatSpots; std::vector<EaglesAscent::Trunk> mNatTrunks; DirectX::XMFLOAT3 mNatFrom{};
        std::vector<size_t> mWaysPicks; Doorways::NyxaraKit::Keys mWaysKeys;   // stands her there (no checkpoint, no heal)
        // How a nest would sit at (x, z), about nearY: its worst step of ground under it (m), or -1 where there is no
        // ground, it is not level, the ground drops away right beside it, or something stands there (a pillar, rock)
        static float NestFooting(const DoorwaysRuntimeScene& scene, float x, float z, float nearY, float& groundY);
        // She can stand there (the tour): walkable ground within 1.5 m of p, and all round it 1.2 m out (1.6 m up or down: stairs)
        static bool Standable(const DoorwaysRuntimeScene& scene, const DirectX::XMFLOAT3& p, float& groundY);

        EaglesAscent mMap;
        Journey mCreatures;                        // the road's creatures on the mountain (Journey::InitializeMountain)
        bool mCreaturesOn = false;                 // CAUCASIAN_EAGLE_CREATURES=0 and the map's own tests: none
        std::vector<Journey::MountainCreature> mCreatureList;
        int mSavedNest = 0;                        // the station of the last Eagle Nest she rested at (0: the shore)
        std::vector<std::string> mSavedBeaten;
        size_t mBeatenWritten = 0;                 // the beaten told (the trace); since 0.5.5 they leave her nothing
        Growth::State mGrowth, mSavedGrowth;       // her growth now, and as saved (0.5.2: AscentGrowth's rules)
        // her looks (NyxaraLooks, from her bundle's Looks.txt): the levels worn now, as last put on (-1: not yet)
        bool mLooksOn = false; int mGearShown = -1;   // (the gear whose look and light she has on)
        bool mFlairOn = false;                        // her gear's flair is asked for (not in the tests that measure her own cuts)
        bool mFlairBlue = false;                      // (a comparison's: before her first gear her flair in her own blue, not plain)
        bool mFlairThird = false;                     // (a comparison's: each gear's third, flowing, as from 2026-11-25 to 2026-11-27)
        bool mAroundPlaced = false;                // the groups around the way found their places (EaglesAscent::PlaceAround)
        std::vector<std::string> mAroundReport;    // where each was placed, or why not (the ledger writes it)
        std::vector<std::string> mSavedJars;
        std::vector<std::string> mSavedLeft;       // the broken jars whose potions stand there still (0.5.6: she had no room for them)
        DirectX::XMFLOAT3 mPotionFrom{}; bool mPotionFromSet = false;   // where she stood the frame before (LeftPotions)
        Wayside mWayside; bool mWaysideOn = false;
        AscentGrass mGrass;   // the grass fields (2026-11-20)
        AscentTrees mTrees;   // the trees near the path as 3D models (0.5.2)
        CityFolk mFolk; bool mFolkOn = false;   // the cliff cities' townspeople (2026-11-28; CAUCASIAN_EAGLE_FOLK=0: none)
        // The towers' stairs (2026-11-28, the owner: "the towers i want to be enterable and make circle stairs in each to
        // walk up and we should be able to reach top"; the map's TowerStairs). In a tower's shaft, on foot: on its stair,
        // going (W, or S stepping back), she is turned along it, up it or down it as she faces (her own A and D could not
        // turn her round a stair 1.8 to 3.3 m across at her pace), and the view goes round with her; she goes at most
        // TowerTurnRate round its axis a second, on its floors at most TowerRoomSpeed; the camera close behind her inside
        // the shaft (its pivot toward the newel, as far from the lining as it can be), the ground under it not raising it,
        // out of the stair as drawn (TowerCameraClear from it), its near plane TowerNearZ. Out of it, the camera's way out
        // still held short of its stair and its near plane kept while the camera is in its shaft, until she is well away
        // (mTowerLeft: the tower she has left); then all is as it was. Near a tower, on foot, the camera is brought in
        // smoothly before anything can stand between it and her (GameConstants.h: TowerGlideReach; the engine's camera
        // comes in at once).
        void TowerStairs(Doorways::DoorwaysGameHost& host, float dt, bool allowed);
        int mTowerIn = -1; bool mTowerOnStair = false; float mTowerAngle = 0, mTowerFollowWas = -1, mTowerLiftWas = 0, mTowerSide = 0, mTowerPivot = 0;
        float mTowerNearWas = -1, mTowerPivotY = 0; bool mTowerPivotSet = false;   // (the camera's near plane outside; her height as the engine's camera follows it)
        int mTowerLeft = -1;
        // (at a tower: the camera's distance as the glide brings it in, -1 not; what was wanted of it and what the glide set
        // it to for the engine's camera, put back first thing next frame, Update; the view's yaw and pitch at the last frame)
        float mTowerGlide = -1, mTowerGlideWas = -1, mTowerGlideSet = -1, mTowerGlideYaw = 0, mTowerGlidePitch = 0; bool mTowerGlideYawSet = false;
        float mViewYawPlaced = 0;   // (the view's yaw the engine placed the camera by this frame: Update's start; TowerStairs)
        // (the tower it glides at, where she stood at the last frame, whether TowerStairs ran: if not, anew)
        int mTowerGlideAt = -1; float mTowerGlideX = 0, mTowerGlideZ = 0; bool mTowerGlideRan = false;
        // CAUCASIAN_EAGLE_DEMO=18: the towers' test (TowerTest). Each tower (CAUCASIAN_EAGLE_TOWERS: "all", or their numbers):
        // she is put before its door, walks in, to its stair's foot and up it as a player does (W held: the stair turns
        // her), out to its top (its top doorway's balcony or deck; the fire tower's top room); the first of each style she
        // also walks back down and out of its door. A stall (no 0.3 m won in 4 s), the shaft left or a step taking too
        // long fails it. tower.tsv beside the evidence (each tower's times; how often the camera was out of the shaft, and how
        // often its near plane cut the stair); TOWER_PASS or TOWER_FAIL; pictures at the door,
        // on the stair, at the top floor and at the top (CAUCASIAN_EAGLE_TOUR_SHOTS).
        void TowerTest(Doorways::DoorwaysGameHost& host, float dt);
        bool mTowerTest = false; int mTowerBad = 0, mTowerPick = 0, mTowerStep = -1; float mTowerClock = 0, mTowerBest = 0, mTowerGain = 0, mTowerTook = 0, mTowerLongest = 0;
        std::vector<int> mTowerList; std::vector<std::string> mTowerDone; bool mTowerDown = false; int mTowerCamOut = 0, mTowerCamCut = 0, mTowerCamIn = 0;
        float mTowerCutLeast = 0, mTowerCutMost = 0;   // (how far under its top her feet were where the camera cut the stair)
        int mTowerUnderTurn = 0; float mTowerLiftLeast = 0, mTowerLiftMost = 0, mTowerLiftSum = 0, mTowerBackLeast = 0, mTowerBackMost = 0;   // (a turn over her)
        std::vector<std::string> mTowerTrace; size_t mTowerTraceAt = 0; bool mTowerWasUp = true;   // (the tower test: her last frames in a shaft)
        DirectX::XMFLOAT3 mTowerShown{}; float mTowerShownYaw = 0, mTowerShownPitch = 0;   // (the tower test's record: the camera as the last frame was drawn)
        std::vector<std::string> mTowerFrames; bool mTowerFramesOn = false; int mTowerFilm = 0, mTowerFrameNo = 0; long long mTowerTick = 0;   // (the tower test: every frame in a tower, CAUCASIAN_EAGLE_TOWER_FRAMES; a picture every so many, CAUCASIAN_EAGLE_TOWER_FILM)
        int mTowerWay = 0, mTowerKey = 0; float mTowerOff = 0;   // (her way on a stair, 1 up it, -1 down it, as she set off, and the key she set off with; how long she has been off it)
        bool mGrowthOpen = false; float mGrowthFade = 0, mGrowthFlash = 0; int mGrowthRow = 0, mGrowthFlashRow = -1, mFormShown = 0;
        float mSavedMark = 0;                      // the "SAVED" mark's seconds left
        std::wstring mRidePrompt; float mRidePromptFade = 0;   // what G does by her horse (NyxaraKit::RidePrompt): its words kept while it fades
        std::filesystem::path mSavePath; bool mSaveTest = false;
        bool mTrace = false;                       // CAUCASIAN_EAGLE_MAP_LOG set: the creatures' and nests' events go to the evidence file too
        // the creatures' tour (Tour)
        struct TourStop { int Placement = 0; float Along = 0; };
        bool mTour = false; std::vector<TourStop> mTourStops; int mTourAt = -1, mTourPhase = 0, mTourBad = 0, mTourWoke = 0, mTourCalm = 0, mTourAgain = 0;
        float mTourClock = 0, mTourDamage = 0, mTourOff = 0, mTourFirst = 0; DirectX::XMFLOAT3 mTourStand{};
        int mTourHad = 0;   // her souls as a stop began (since 0.5.5 the creatures leave her none)
        std::string mTourNote, mTourRow; std::filesystem::path mTourShots; std::wstring mTourShot;
        std::wstring mHudShot;   // a test's picture of the frame with her HUD in it (the engine's FrameCapture), into mTourShots
        // The camera's lock's test (CAUCASIAN_EAGLE_DEMO=19; tools/lock-test.ps1): on the way near its start, played as
        // a player plays, the mouse too (the session's LookTurnedYaw and the view's turn, as the engine makes them of
        // a mouse's move). Free, as ever: D turns her a quarter round and the view stays; the mouse turns the view
        // and she stays. Locked (NyxaraKit::SetCameraLock): the view comes round behind her, its height left alone;
        // the mouse turns her and the view together; A turns her half round and the view goes with her, never far
        // off her back; W and the mouse, she goes where it turns her; the mouse during a move of hers (a click): she
        // faces where the view looks as it ends; in flight the mouse and D turn her, the view with her; on her horse
        // at its first stable the mouse turns it, and D, the view with it. Free again: as at first. lock.tsv beside
        // the evidence (what she and the view turned by in each step, rad; how far off her back the view was);
        // LOCK_PASS or LOCK_FAIL; two pictures with her HUD, free (the view where the mouse left it, off her back)
        // and locked (on her back), into CAUCASIAN_EAGLE_TOUR_SHOTS.
        void LockTest(Doorways::DoorwaysGameHost& host, float dt);
        bool mLockTest = false, mLockBusy = false; int mLockStep = -1, mLockBad = 0, mLockOnce = 0;
        float mLockClock = 0, mLockMost = 0, mLockTook = -1, mLockHer = 0, mLockView = 0, mLockHerWas = 0, mLockViewWas = 0, mLockPitch = 0;
        DirectX::XMFLOAT3 mLockFrom{}, mLockHome{}; Doorways::NyxaraKit::Keys mLockKeys;
        // CAUCASIAN_EAGLE_DEMO=20: the walk paths between the rings (PathTest, 2026-12-01). Each path (CAUCASIAN_EAGLE_PATHS:
        // "all", or their numbers), its line taken from its lower ring's way to its upper ring's: first its collision under
        // every point of it (walkable ground within a metre of its surface); then she is put on its lower ring beside its foot,
        // steps onto it and walks up it and onto the upper ring as a player does (W held,
        // Shift where it runs on straight, her facing 4.5 m ahead on its line), and down it again to where she began
        // (CAUCASIAN_EAGLE_PATHS_DOWN=0: up only). A way fails where she leaves it (3 m off its line), drops 1.5 m under its
        // surface, is 2.5 s in the air, stands 6 s with no headway or takes too long. path.tsv beside the evidence: each way's
        // seconds, metres, climb, the most she was off its line and under its surface, her seconds in the air; PATH_PASS or
        // PATH_FAIL. Pictures (CAUCASIAN_EAGLE_TOUR_SHOTS): at each foot and head, on the first of each pair of rings low, at a
        // bend and high; with the HUD, the mountain in 3D and the detailed map over the first path, and the whole map.
        void PathTest(Doorways::DoorwaysGameHost& host, float dt);
        bool mPathTest = false, mPathBoth = true, mPathUp = true, mPathMapped = false;
        int mPathBad = 0, mPathPick = 0, mPathStep = -1, mPathAt = 0, mPathPics = 0;
        float mPathClock = 0, mPathStill = 0, mPathOff = 0, mPathUnder = 0, mPathBest = 0, mPathAir = 0, mPathAirRun = 0;
        std::vector<int> mPathList; std::vector<float> mPathS; std::string mPathGround; float mPathMap[3]{};
        std::vector<DirectX::XMFLOAT3> mPathLine;   // (its line as walked: from its lower ring's way to its upper ring's)
        // the finishers' tour (CAUCASIAN_EAGLE_TOUR_FINISH=1 with the creatures' tour): her finishing kill of every creature
        // of the road where it stands; the one she finishes, which finisher, how many of each, none with room, nowhere
        // to stand, she off her ground
        bool mTourFinish = false, mTourFinShot = false; int mTourVictim = -1, mTourVictimKind = 0, mTourKind = 0;
        int mTourFinPlayed[11]{}, mTourFinNoRoom = 0, mTourFinNoPlace = 0, mTourFinFell = 0, mTourFinOut = 0;
        float mTourFinClock = 0, mTourFinStart = 0, mTourFinAir = 0, mTourVictimY = 0; std::string mTourVictimId;
        Renderer* mRenderer = nullptr;
        std::array<bool, 256> mKeys{};
        bool mPaused = false, mFlying = false, mWasDead = false;
        // Her menu (Esc, 2026-11-20, the owner: Esc gave "the testing lab options"): the road's panel, gold and ink, its rows
        // chosen with W / S or the mouse; Settings opens the game's own settings window (Settings.h), as on the road.
        static constexpr int MenuRows = 8;   // continue, Nyxara, the mountain, settings, last nest, new climb, start screen, leave
        int mMenuRow = 0; float mMenuFade = 0; bool mFocused = true;
        void DrawMenu(Ui& ui) const;
        // The pointer, for her menu and her window (I; 2026-11-21, the owner: "lets user use mouse cursor when he/she
        // opens I- inventory"): where it is in the game's window, its button held, whether that button went down this
        // frame. Read once a frame (ReadMouse), so that a button already held when a window opens is not a click.
        struct Mouse { float X = -1, Y = -1; bool Down = false, Click = false, Moved = false, Right = false; float Wheel = 0; };   // (Wheel: notches this frame, forward +)
        Mouse ReadMouse(bool inputAllowed) const;
        Mouse mMouse;
        bool mHoldBlade = false;   // a window closed (a click may have closed it): no sword blow until the button is let go
        // The pointer test (CAUCASIAN_EAGLE_DEMO=7, unattended): her window opened; a click where there is nothing of the
        // window's (it turns her, and changes nothing of hers); CLOSE clicked (the window closes, the pointer is caught
        // again, her swords wait for the button); then her menu: rows chosen by the pointer, Continue clicked, Nyxara
        // taken (her window opens, the pointer still free), Esc. pointer.tsv beside the evidence; POINTER_PASS or
        // POINTER_FAIL. At "picture" it holds 3 s with a card chosen (its runner takes a picture of the window).
        void PointerTest(Doorways::DoorwaysGameHost& host, float dt);
        // The showcase test (CAUCASIAN_EAGLE_DEMO=9, unattended): in the first Eagle Nest, every level and three looks, her
        // window open; the view of her turned round, tilted, closer and further, a few seconds each (its runner pictures the
        // window). showcase.tsv beside the evidence: each view and where the camera stood; SHOWCASE_PASS or SHOWCASE_FAIL.
        // The map test (CAUCASIAN_EAGLE_DEMO=10, unattended): M opens the detailed map at her; the wheel takes it out to the
        // whole mountain; the pointer over a nest; a drag moves the map; the wheel in; Space back to her; Tab to the 3D view
        // and back; Esc closes it. maptest.tsv beside the evidence; MAP_PASS or MAP_FAIL. Pictures are taken by its runner.
        bool mMapTest = false; int mMapStep = -1, mMapBad = 0; float mMapClock = 0, mPtWheel = 0, mMapWas[3] = {};
        void MapTest(Doorways::DoorwaysGameHost& host, float realDt);
        DirectX::XMFLOAT3 mShowWas{}; bool mShowClosed = false;   // (the showcase test: where she stood, and her window closed again)
        bool mShowTest = false; int mShowStep = -1, mShowBad = 0; float mShowClock = 0;
        void ShowTest(Doorways::DoorwaysGameHost& host, float realDt);
        bool mPointerTest = false; int mPtStep = 0, mPtWait = 0, mPtBad = 0, mPtSouls = 0;
        // The souls' ledger (CAUCASIAN_EAGLE_DEMO=8, unattended; the crystals' ledger of 0.5.2 to 0.5.4 until the souls): once
        // the map's ground is up, the jars laid, the souls standing about placed and the groups around the way placed: the
        // souls counted where they are (every tower's 5, each ring's 45, 30 and 15, each city's 30, the jars' 165, 510 in
        // all), the jars' groups (720), their potions (329) and how far apart the groups with souls are (5 to 7); each soul
        // standing about where she can stand under it; every group around the way placed, and apart as it must be.
        // ledger.tsv; LEDGER_PASS or LEDGER_FAIL.
        void Ledger(Doorways::DoorwaysGameHost& host);
        bool mLedger = false;
        float mPtX = -1, mPtY = -1, mPtHold = 0, mHudW = 0, mHudH = 0, mHudS = 1; bool mPtDown = false, mPtRight = false, mViewHome = false;
        AscentMap mChart;                          // M: the detailed map, to move over and zoom with the mouse (AscentMap.h)
        // The radar (0.5.6; the owner, 2026-12-02: "on the left top side i want to have precise radar for nyxara to
        // orient in map"): the map round her in a round glass at the HUD's top left while she plays
        // (AscentMap::DrawRadar), with the map's lines and signs as the detailed map has them (MapData: without their
        // words, read anew every RadarSignsEvery s), the creatures awake where they are, the next Eagle Nest up the way
        // on its rim while it is out of the glass, and her pin. It shows RadarReachOnFoot m round her, RadarReachFast on
        // her horse and on her wings (mRadarReach, eased). The settings' Radar row: it turns with the view, keeps the
        // north up, or is not shown (the engine's RadarMode); CAUCASIAN_EAGLE_RADAR=0/1/2: a test's, whatever the
        // settings say (mRadarForced).
        void MapData(AscentMap::Data& d, bool words) const;
        std::vector<std::vector<DirectX::XMFLOAT3>> mCaveLines;   // (each cave's middle line: once, DrawHud)
        AscentMap::Data mRadarData; float mRadarSigns = 1e9f, mRadarReach = 0; int mRadarForced = -1;
        // Her pin (0.5.6; the owner, 2026-12-02: "twice click on any point in M map gonna give nyxara the direction
        // toward that point"): a double click on either map (M: the mountain in 3D; Tab from it: the detailed map) puts
        // it on the land there; a double click on it takes it off, and so does her coming to it (PinReach,
        // PinReachHeight). While she has one: the radar shows it, or an arrowhead on its rim the way it lies; under the
        // radar, how far it is and how much higher or lower; in the world, a gold diamond over its place while that is
        // in view. Kept while the game runs (not in her save); a new climb takes it off.
        bool mPinned = false; DirectX::XMFLOAT3 mPin{}; float mPinReached = 0;   // (mPinReached: s the HUD still says she is there)
        float mSinceClick = 1e9f, mClickX = 0, mClickY = 0;   // the pointer's last press: s ago, and where
        bool DoubleClicked(float realDt);
        void PutPin(float x, float z, bool onPin);
        // The radar's and her pin's test (CAUCASIAN_EAGLE_DEMO=21, unattended; tools\radar-test.ps1): on the way near its
        // start. The radar as she plays (the picture's rows, the way's line, turned with the view, 100 m round her). M:
        // a double click on the land puts her pin under the pointer, on the land; on her pin, takes it off. Tab: on
        // the detailed map the same, to the metre; two presses too far apart in time or in place, or off the picture:
        // no pin. Then as she plays: the view toward her pin, it is straight up the glass; the view a quarter turn to
        // the right, it is at the left; with the north up, where the north and the east put it, whatever the view; far
        // off, an arrowhead on the rim toward it; on her wings the radar shows 200 m; put at her pin, it is taken off; in
        // an Eagle Nest, its sign. radar.tsv beside the evidence; RADAR_PASS or RADAR_FAIL. Pictures (the game's own
        // frames, the HUD in them) with CAUCASIAN_EAGLE_TOUR_SHOTS.
        void RadarTest(Doorways::DoorwaysGameHost& host, float realDt);
        bool mRadarTest = false; int mRadarStep = -1, mRadarBad = 0, mRadarOnce = 0; float mRadarClock = 0, mRadarYaw = 0, mRadarScale = 0;
        DirectX::XMFLOAT3 mRadarHome{};
        bool mRadarPinOn = false; float mRadarPinX = 0, mRadarPinY = 0;   // (her pin on the screen in the mountain in 3D, by that view's own camera)
        HerShowcase mShow;
        // Her window's stage (owner, 2026-11-21: "when I happens just let nyxara stay where she stands and just bring her
        // swords in hands pose in front view in front of player to rotate her and choose look"; and behind her a clean
        // backdrop, nothing of the world): while it is open she is up in the open sky over where she stood (StudioHeight),
        // and when it closes she is put back as she was, to the last value. Where she really is (a nest) is mStudioFrom.
        static constexpr float StudioHeight = 5600.f;
        bool mStudio = false; Player mStudioFrom{};
        void StudioIn(WorldState& world);
        void StudioOut(WorldState& world);
        void StudioKeep(WorldState& world);   // moved while it is open (sent to a nest): that is where she stands now                         // her window open: the camera before her, turned by the mouse (HerShowcase.h)
        MountainView mView;                        // M: the whole mountain from outside (MountainView.h)
        float mDeadFor = 0, mRespawnAsk = 0, mClock = 0;
        double mWindClock = 0;   // the world's time for the trees' wind (AscentTrees::SetWindTime): it pauses and slows as the world does
        std::wstring mNoticeTitle, mNoticeLine; float mNotice = 0;
        int mReached = 0;                          // the highest station she has stood at
        // the smoke test (CAUCASIAN_EAGLE_DEMO=1): every station stood on, then a take-off
        bool mSmoke = false; int mSmokeStation = -1, mSmokeBad = 0; float mSmokeClock = 0, mSmokeY = 0;
        // the whole climb (CAUCASIAN_EAGLE_DEMO=2): on foot up the trail, every stretch only wings cross flown with the keys
        bool mClimb = false; size_t mClimbFly = 0; int mClimbPhase = 0, mClimbNext = 1; float mClimbBest = 0, mClimbStuck = 0, mClimbPhaseClock = 0, mClimbLastY = 0; bool mClimbFell = false;
        std::string mLog;
    };
}
