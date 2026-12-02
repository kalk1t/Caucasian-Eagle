#define NOMINMAX
#include "Journey.h"

#include "AmiraniMountain.h"
#include "Nature.h"
#include "CombatSystem.h"
#include "DoorwaysAsset/DoorwaysDMeshLoader.h"
#include "DoorwaysGame.h"
#include "DoorwaysGamepad.h"
#include "DoorwaysMaterialRuntime.h"
#include "DoorwaysRenderContexts.h"
#include "DoorwaysRuntimePathResolver.h"
#include "DoorwaysSettingsPaths.h"
#include "DoorwaysWalkableSurfaceQuery.h"
#include "EnvironmentSettings.h"
#include "GameConstants.h"
#include "GameUi.h"
#include "Guide.h"
#include "Settings.h"
#include "Sound.h"
#include "Story.h"
#include "Renderer.h"
#include "WorldMap.h"
#include "WorldState.h"

#include <Windows.h>

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <filesystem>
#include <cstdlib>
#include <cwchar>
#include <cwctype>
#include <fstream>
#include <sstream>

using namespace DirectX;

namespace CaucasianEagle
{
    using namespace Doorways;

    Journey& GetJourney()
    {
        static Journey journey;
        return journey;
    }

    namespace
    {
        constexpr float Pi = 3.14159265f;

        // ------------------------------------------------------------ monsters of the road
        enum Kind { Chinka, Ali, Kudiani, Ochokochi, Almasty, Kaji, Uaig, Devi, Rokapi, Gveleshapi, DeviLord, Giant, Eagle, ChestKind, ChainKind, LinkKind, KindCount };
        struct KindDef
        {
            const wchar_t* Name; const char* Model;
            float Height; int Health; float Speed;
            float Reach; int Damage; float Cooldown, Windup;       // melee
            float Range; int OrbDamage; float OrbEvery; int Volley; // ranged (Range 0 = none)
            float Keep;                                             // > 0: keeps this distance and shoots
            float Radius, PushScale; int Cost;
            XMFLOAT4 Color; bool Boss; float Hover;
        };
        // Sources for the creatures: techplan/04-components.md (journey) and story/STORY.md.
        const KindDef Kinds[KindCount] = {
            {L"CHINKA", "Monsters/Chinka", 1.15f, 70, 5.4f, 1.5f, 4, 1.3f, .40f, 0, 0, 0, 0, 0, .40f, 1.f, 1, {.5f, 1.f, .4f, 1}, false, 0},
            {L"ALI", "Monsters/Ali", 2.0f, 120, 3.0f, 1.6f, 6, 2.0f, .50f, 14, 6, 3.0f, 1, 8.f, .50f, 1.f, 2, {.5f, .9f, 1.f, 1}, false, .15f},
            {L"KUDIANI", "Monsters/Kudiani", 1.75f, 140, 2.6f, 1.6f, 6, 2.2f, .50f, 16, 7, 2.6f, 1, 9.5f, .50f, 1.f, 2, {.4f, 1.f, .3f, 1}, false, 0},
            {L"OCHOKOCHI", "Monsters/Ochokochi", 2.7f, 260, 4.4f, 2.3f, 9, 1.8f, .55f, 0, 0, 0, 0, 0, .80f, .7f, 3, {1.f, .5f, .3f, 1}, false, 0},
            {L"ALMASTY", "Monsters/Almasty", 2.9f, 320, 3.5f, 2.5f, 11, 2.1f, .60f, 15, 10, 6.0f, 1, 0, .90f, .6f, 4, {.8f, .8f, .75f, 1}, false, 0},
            {L"KAJI", "Monsters/Kaji", 2.6f, 380, 3.1f, 2.8f, 13, 2.3f, .65f, 13, 9, 5.0f, 1, 0, .85f, .6f, 5, {1.f, .45f, .1f, 1}, false, 0},
            {L"UAIG", "Monsters/Uaig", 4.6f, 700, 2.7f, 3.7f, 16, 2.8f, .80f, 0, 0, 0, 0, 0, 1.4f, .3f, 8, {.9f, .85f, .6f, 1}, false, 0},
            {L"DEVI", "Monsters/Devi", 5.2f, 900, 2.5f, 4.0f, 18, 2.6f, .85f, 0, 0, 0, 0, 0, 1.6f, .25f, 10, {.8f, .7f, .2f, 1}, false, 0},
            {L"ROKAPI, QUEEN OF WITCHES", "Monsters/Rokapi", 3.4f, 3400, 3.0f, 2.0f, 10, 2.5f, .60f, 22, 9, 2.4f, 3, 11.f, 1.0f, 0, 0, {.7f, .3f, 1.f, 1}, true, .6f},
            {L"THE GVELESHAPI", "Monsters/Gveleshapi", 9.0f, 4200, 1.6f, 6.0f, 20, 3.0f, 1.0f, 26, 8, 3.2f, 5, 0, 2.6f, 0, 0, {.3f, .8f, 1.f, 1}, true, 0},
            {L"THE DEVI LORD", "Monsters/Devi", 8.5f, 4600, 2.6f, 5.5f, 24, 2.8f, 1.0f, 0, 0, 0, 0, 0, 2.4f, 0, 0, {1.f, .8f, .25f, 1}, true, 0},
            // the Eagle's Ascent's second boss (the owner, 2026-11-19: a Uaig of a boss's size); it strikes the ground
            // where she stands from afar as the giants do, and stamps a ring of stones round itself (UpdateBoss)
            {L"THE GIANT", "Monsters/Uaig", 8.0f, 4400, 2.4f, 5.6f, 22, 2.8f, .95f, 0, 0, 0, 0, 0, 2.4f, 0, 0, {.9f, .85f, .6f, 1}, true, 0},
            {L"THE EAGLE, YOUR FATHER", "Landmarks/AmiraniMountain/Eagle", 8.0f, 7000, 4.2f, 4.5f, 16, 2.4f, .80f, 30, 9, 2.8f, 5, 9.f, 2.4f, 0, 0, {.8f, .95f, 1.f, 1}, true, 2.0f},
            {L"OLD GOLD CHEST", "Monsters/Chest", 1.0f, 30, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, .80f, 0, 0, {1.f, .8f, .3f, 1}, false, 0},
            {L"CHAIN ANCHOR", "", 3.0f, 500, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 1.7f, 0, 0, {.7f, .85f, 1.f, 1}, false, 0},
            {L"LINK OF THE KAJI PRESS", "", 3.4f, 520, 0, 0, 0, 1, 1, 0, 0, 0, 0, 0, 1.7f, 0, 0, {1.f, .55f, .2f, 1}, false, 0},
        };
        // Who lives where: the roster of each stage (fights pick from it by cost).
        const std::vector<int> Rosters[12] = {
            {Chinka}, {Chinka, Kudiani}, {Ali, Chinka}, {Ochokochi, Chinka}, {Kudiani, Ochokochi, Almasty}, {Almasty, Chinka, Ali},
            {Kaji, Kudiani}, {Uaig, Almasty, Ochokochi}, {Ali, Chinka, Kudiani}, {Devi, Kaji, Chinka}, {Kudiani, Ali, Ochokochi}, {Kaji, Devi, Uaig}};
        const int StageBoss[12] = {-1, -1, -1, -1, -1, -1, -1, -1, Gveleshapi, DeviLord, Rokapi, -1};

        // ------------------------------------------------------------ how each kind fights and goes
        // (2026-11-20, the owner: "update each monster combat skills and movements animations, attacking skills and
        // dodging skills for those twelve monsters"). In reach, one of its blows is chosen by weight at every wind-up
        // (some only with her close in under it); farther off, each of its moves comes on a clock of its own; its shots
        // have a pose; as she begins a blow before it, near, now and then it dodges, its own way; and it goes its own way
        // (CreatureGait). The poses: CreatureRig.cpp.
        enum Move { MoveNone, MoveSwing, MoveHeavy, MoveQuick, MoveSweep, MovePound, MoveStamp, MoveCharge, MovePounce,
                    MoveCurse, MoveRear, MoveLeapSlam, MoveShriek, MoveBreath, MoveNova, MoveSpray, MoveGust, MoveSwoop, MoveCount };
        const char* const MoveNames[MoveCount] = {"none", "swing", "heavy", "quick", "sweep", "pound", "stamp", "charge", "pounce",
                                                  "curse", "rear", "leapslam", "shriek", "breath", "nova", "spray", "gust", "swoop"};
        enum ShowCode { ShowShot = 100, ShowDodge, ShowDodgeBack, ShowWalk, ShowRun, ShowStrafe, ShowBack };   // the lab's show, beside the moves
        using Pose = CreatureRig::Attack;
        using Dodge = CreatureRig::Dodge;
        // A move: its look (-1: as its kind gives it, ChooseBlow); its wind-up (s; 0: Windup times its kind's); its damage
        // (times its kind's blow); how far it lands (m beyond its reach and radius; Round: beyond its radius, all round
        // it; a mark: the marked circle's radius; a rush: how near it passes her); the arc before it that it lands in
        // (degrees); how long its blow is seen (s).
        struct MoveDef { int Look; float Seconds, Windup, Damage, Reach, Arc, After; bool Round; };
        constexpr int Looks(Pose look) { return static_cast<int>(look); }
        const MoveDef Moves[MoveCount] = {
            {-1, 0, 1, 1, .9f, 360, .28f, false},                                        // (none)
            {-1, 0, 1, 1, .9f, 240, .28f, false},                                        // swing: a light blow, as before
            {-1, 0, HeavyBlowWindup, HeavyBlowDamage, HeavyBlowReach, 240, .34f, false}, // heavy: slower, wider, harder, as before
            {-1, 0, FollowUpWindup, 1, .9f, 240, .24f, false},                           // quick: the second blow, with the other arm
            {-1, 0, 1.25f, 1.2f, 1.5f, 220, .40f, false},                                // sweep: a wide flat arc before it
            {-1, 0, 1.5f, 1.4f, 2.4f, 360, .50f, true},                                  // pound: both fists into the ground, all round it
            {-1, 0, .9f, 1.f, 1.9f, 360, .32f, true},                                    // stamp: a foot stamped down, all round it
            {Looks(Pose::Charge), .8f, 1, 1.5f, 1.1f, 360, .40f, false},                 // charge: a rush through where she is
            {Looks(Pose::Pounce), .45f, 1, 1.3f, 0, 360, .32f, false},                   // pounce: a leap at her, claws first
            {Looks(Pose::Curse), 1.3f, 1, 1.5f, 2.4f, 360, .40f, false},                 // curse: the ground under her bursts
            {Looks(Pose::Rear), 1.5f, 1, 1.5f, 3.6f, 360, .50f, false},                  // rear: the serpent crashes down on her mark
            {Looks(Pose::Pounce), 1.1f, 1, 1.6f, 4.5f, 360, .50f, false},                // leap-slam: the giant leaps onto her mark
            {Looks(Pose::Shriek), .55f, 1, 1, 0, 360, .65f, false},                      // shriek: a ring of cold round it
            {Looks(Pose::Breath), .6f, 1, 1, 0, 360, .60f, false},                       // breath: a short fan of fire at her
            {Looks(Pose::Roar), .75f, 1, 1, 0, 360, .65f, false},                        // nova: a ring of fire round it
            {Looks(Pose::Spray), .6f, 1, 1, 0, 360, .35f, false},                        // spray: water swept from side to side
            {Looks(Pose::Gust), .7f, 1, 1, 0, 360, .45f, false},                         // gust: a wide fan of feathers
            {Looks(Pose::Swoop), .8f, 1, 1.4f, 2.f, 360, .45f, false},                   // swoop: low through where she is
        };
        constexpr float PounceSeconds = .55f, LeapSlamSeconds = 1.f, CloseIn = 1.6f;
        constexpr int SprayOrbs = 7;
        // A boss's own blow (UpdateBoss: its ring, the Eagle's dive), and how long before it the boss gathers itself
        // for it (its wind-up, when it is doing nothing else): the serpent rears up and crashes down, the Devi Lord
        // roars, the Giant stamps, the Eagle throws its wings forward, or folds them to dive.
        constexpr float BossBrace = .6f, BossBlowSeconds = .5f;
        constexpr float DiveRise = 6.f;   // m the Eagle rises over its hover before it comes down on its mark
        Pose BossPose(int kind, int stage)
        {
            switch (kind)
            {
            case Gveleshapi: return Pose::Rear;
            case DeviLord: return Pose::Roar;
            case Giant: return Pose::Stamp;
            case Eagle: return stage % 2 == 0 ? Pose::Swoop : Pose::Gust;
            default: return Pose::Cast;
            }
        }
        // m from its middle within which a blow of it lands
        float Lands(int kind, int move)
        {
            return Moves[move].Round ? Kinds[kind].Radius + Moves[move].Reach : Kinds[kind].Reach + Kinds[kind].Radius + Moves[move].Reach;
        }
        // Its blows in reach (Close: only with her within CloseIn of it); its moves from farther off (s between, about; from
        // and to: m from her beyond its radius); its dodge (how; the chance as she begins a blow before it within Reach m;
        // s before it may again, about; how far and how long; the moment it waits; Back: back more often than aside;
        // Counter: it strikes again as soon as it is done); its gait.
        struct BlowDef { int Move = MoveNone; Pose Look = Pose::Swing; float Weight = 0; bool Close = false; };
        struct FarDef { int Move = MoveNone; float Every = 0, From = 0, To = 0; };
        struct DodgeDef { Dodge How = Dodge::None; float Chance = 0, Every = 3, Reach = 0, Metres = 0, Seconds = .4f, React = .1f; bool Back = false, Counter = false; };
        struct StyleDef { BlowDef Blows[4]; FarDef Far[2]; Pose Shot = Pose::Cast; DodgeDef Evade; CreatureGait Gait; };
        // gait: hunch, arm swing, arms low, arms out, knee lift, sway, limp, prowl, slither
        const StyleDef Styles[KindCount] = {
            // Chinka: claws, quick and twice; from a few metres it pounces; it hops aside and is straight back at her; it
            // scuttles low on bent legs, its arms out
            {{{MoveSwing, Pose::Swing, 3.f}, {MoveHeavy, Pose::Swing, 1.f}},
             {{MovePounce, 4.f, 2.5f, 7.f}}, Pose::Swing,
             {Dodge::SideHop, .55f, 2.2f, 3.5f, 2.6f, .34f, .06f, false, true},
             {.35f, .7f, .2f, .2f, 1.3f, .02f, 0, .45f, 0}},
            // Ali: a claw rake; with her close it shrieks a ring of cold round itself and glides back; it glides aside
            {{{MoveSwing, Pose::Cast, 1.f}},
             {{MoveShriek, 6.f, 0, 3.5f}}, Pose::Cast,
             {Dodge::Glide, .5f, 2.5f, 4.f, 3.2f, .40f, .1f, false, false},
             {.10f, .4f, 0, .25f, 1, 0, 0, 0, 0}},
            // Kudiani: a blow of her staff; from afar she curses the ground under her; she hops back; she hobbles, bent
            {{{MoveSwing, Pose::Swing, 1.f}},
             {{MoveCurse, 7.f, 4.f, 15.f}}, Pose::Cast,
             {Dodge::BackHop, .5f, 2.8f, 4.f, 2.6f, .36f, .1f, true, false},
             {.30f, .5f, 0, .05f, .8f, .02f, .6f, .2f, 0}},
            // Ochokochi: a swing, a two-handed blow, a sweep; it charges, the blade of its chest first; a lunge aside and
            // back at her; it lopes on long legs, arms swinging
            {{{MoveSwing, Pose::Swing, 2.f}, {MoveHeavy, Pose::Slam, 1.f}, {MoveSweep, Pose::Sweep, 1.f}},
             {{MoveCharge, 6.f, 4.5f, 11.f}}, Pose::Swing,
             {Dodge::SideStep, .35f, 3.f, 4.f, 2.4f, .40f, .12f, false, true},
             {.20f, 1.3f, 0, .05f, 1.2f, .03f, 0, 0, 0}},
            // Almasty: an overhand blow, a two-handed one, both fists into the ground with her close in; it throws stones
            // (its shots); it ducks back; it goes like an ape, long arms low
            {{{MoveSwing, Pose::Swing, 2.f}, {MoveHeavy, Pose::Slam, 1.f}, {MovePound, Pose::Pound, 2.f, true}},
             {}, Pose::Throw,
             {Dodge::SideStep, .30f, 3.5f, 4.5f, 2.2f, .45f, .15f, true, false},
             {.35f, 1.1f, .8f, .1f, .9f, .06f, 0, 0, 0}},
            // Kaji: claws; it breathes fire at her from close by and roars a ring of fire round itself; it steps into fire
            // and out of it a few metres off, and strikes; it prowls low, claws out
            {{{MoveSwing, Pose::Swing, 2.f}, {MoveHeavy, Pose::Swing, 1.f}},
             {{MoveBreath, 5.f, 1.5f, 7.f}, {MoveNova, 9.f, 0, 9.f}}, Pose::Cast,
             {Dodge::FlameStep, .35f, 4.f, 4.5f, 3.5f, .55f, .1f, false, true},
             {.15f, .6f, 0, .35f, 1, .04f, 0, .45f, 0}},
            // Uaig: two-handed blows, a sweep, a stamp with her close in; it strikes the ground from afar and throws stones
            // (below); a heavy step back; it rolls from foot to foot
            {{{MoveSwing, Pose::Slam, 2.f}, {MoveSweep, Pose::Sweep, 2.f}, {MoveStamp, Pose::Stamp, 2.f, true}, {MoveHeavy, Pose::Slam, 1.f}},
             {}, Pose::Throw,
             {Dodge::HeavyStep, .22f, 5.f, 5.f, 1.8f, .60f, .2f, true, false},
             {.10f, .8f, 0, .15f, .7f, .09f, 0, 0, 0}},
            // Devi: two-handed blows, a sweep, a stamp; it charges from afar; a heavy step back
            {{{MoveSwing, Pose::Slam, 2.f}, {MoveSweep, Pose::Sweep, 2.f}, {MoveHeavy, Pose::Slam, 1.f}, {MoveStamp, Pose::Stamp, 1.f, true}},
             {{MoveCharge, 8.f, 6.f, 12.f}}, Pose::Throw,
             {Dodge::HeavyStep, .22f, 5.f, 5.f, 1.8f, .60f, .2f, true, false},
             {.15f, .9f, 0, .2f, .7f, .08f, 0, 0, 0}},
            // Rokapi (not on the mountain): as before
            {{{MoveSwing, Pose::Cast, 1.f}}, {}, Pose::Cast, {}, {}},
            // the Gveleshapi: its bite; it sprays the water of its lake in a sweep, and rears up and crashes down on her; it
            // pulls its neck back out of her reach; it winds as it goes
            {{{MoveSwing, Pose::Bite, 1.f}},
             {{MoveSpray, 7.f, 5.f, 24.f}, {MoveRear, 10.f, 3.f, 14.f}}, Pose::Bite,
             {Dodge::Sway, .30f, 4.f, 6.f, 2.5f, .60f, .15f, true, false},
             {0, 1, 0, 0, 1, 0, 0, 0, .8f}},
            // the Devi Lord: as a Devi, larger
            {{{MoveSwing, Pose::Slam, 2.f}, {MoveSweep, Pose::Sweep, 2.f}, {MoveHeavy, Pose::Slam, 1.f}, {MoveStamp, Pose::Stamp, 1.f, true}},
             {{MoveCharge, 8.f, 6.f, 14.f}}, Pose::Throw,
             {Dodge::HeavyStep, .20f, 6.f, 6.f, 2.2f, .65f, .2f, true, false},
             {.15f, .9f, 0, .2f, .7f, .08f, 0, 0, 0}},
            // the Giant: as a Uaig, larger; and it leaps at her from afar and lands with a blow that shakes the ground
            {{{MoveSwing, Pose::Slam, 2.f}, {MoveSweep, Pose::Sweep, 2.f}, {MoveStamp, Pose::Stamp, 2.f, true}, {MoveHeavy, Pose::Slam, 1.f}},
             {{MoveLeapSlam, 12.f, 8.f, 22.f}}, Pose::Throw,
             {Dodge::HeavyStep, .20f, 6.f, 6.f, 2.2f, .65f, .2f, true, false},
             {.10f, .8f, 0, .15f, .7f, .09f, 0, 0, 0}},
            // the Eagle: its talons; it throws a gust of feathers at her and swoops low through where she stands (its dive
            // and its rings: UpdateBoss); a hard beat of its wings takes it aside
            {{{MoveSwing, Pose::Swing, 1.f}},
             {{MoveGust, 7.f, 5.f, 22.f}, {MoveSwoop, 11.f, 9.f, 26.f}}, Pose::Gust,
             {Dodge::AirStrafe, .30f, 4.f, 7.f, 5.f, .50f, .1f, false, false},
             {}},
            {}, {}, {}   // the chest, the chain and its links
        };

        // ------------------------------------------------------------ traps of the road
        // Where each stands (m along the road) and the place model it is built of. Most stand in the open clearings
        // that were fights in older versions. Sources: techplan/04-components.md (traps).
        enum TrapKind { TrapGate, TrapWind, TrapRunes, TrapWatch, TrapSeal, TrapPress, TrapKindCount };
        struct TrapDef { int Kind; float S; const char* Model; };
        const TrapDef TrapTable[] = {
            {TrapGate, 630, "Archway"}, {TrapWatch, 1775, "Golem"}, {TrapRunes, 2320, "Runestone"}, {TrapWind, 2870, "Crag"},
            {TrapRunes, 3446, "Runestone"}, {TrapPress, 3590, ""}, {TrapSeal, 4008, "CobbleCircle"}, {TrapSeal, 5125, "CobbleCircle"},
            {TrapWatch, 5676, "Priestess"}};
        const float TrapLength[TrapKindCount] = {GateRunLength, WindLength, LauncherLength, WatchLength, SealLength, PressLength};
        const wchar_t* TrapName[TrapKindCount] = {L"THE GATE RUN", L"THE WIND TEETH", L"THE RUNE STONES", L"THE WATCHERS", L"THE CRACKED SEAL", L"THE KAJI PRESS"};

        // The Kaji press: 1 = the hammer hangs at the top of its frame, 0 = it lies on the road. 'phase': s into its cycle.
        float PressHammerAt(float phase)
        {
            const float lands = PressWarn + PressFall, lifts = lands + PressOpen;
            if (phase < PressWarn) return 1;
            if (phase < lands) { const float t = (phase - PressWarn) / PressFall; return 1 - t * t; }
            if (phase < lifts) return 0;
            const float t = std::clamp((phase - lifts) / (PressEvery - lifts), 0.f, 1.f);
            return t * t * (3 - 2 * t);
        }
        // The gate run: m over the road of bar 'which' of fire.
        float GateBarAt(float clock, int which)
        { return GateBarLow + (GateBarHigh - GateBarLow) * (.5f + .5f * std::sin(clock * 1.3f + static_cast<float>(which) * 1.9f)); }

        const char* PropModels[] = {"Props/DeadTree", "Props/Fir", "Props/Tower", "Props/Rocks"};
        const char* PropNames[] = {"deadtree", "fir", "tower", "rocks"};

        // ------------------------------------------------------------ atmosphere of each stage
        struct StageAir { XMFLOAT3 Fog; float FogEnd, FogStrength; XMFLOAT3 Ambient, Light; };
        const StageAir Air[12] = {
            {{.014f, .040f, .046f}, 900, .62f, {.060f, .100f, .115f}, {.50f, .68f, .74f}},
            {{.020f, .045f, .030f}, 260, .80f, {.050f, .085f, .060f}, {.40f, .60f, .50f}},
            {{.030f, .060f, .050f}, 180, .88f, {.055f, .095f, .080f}, {.38f, .58f, .52f}},
            {{.022f, .040f, .022f}, 300, .78f, {.055f, .080f, .050f}, {.45f, .60f, .45f}},
            {{.035f, .040f, .045f}, 600, .65f, {.075f, .085f, .095f}, {.60f, .66f, .70f}},
            {{.100f, .130f, .170f}, 380, .80f, {.120f, .150f, .190f}, {.62f, .74f, .90f}},
            {{.070f, .025f, .012f}, 320, .82f, {.110f, .055f, .040f}, {.70f, .45f, .32f}},
            {{.045f, .040f, .032f}, 520, .68f, {.085f, .080f, .070f}, {.66f, .62f, .55f}},
            {{.020f, .050f, .070f}, 300, .80f, {.050f, .090f, .120f}, {.45f, .65f, .85f}},
            {{.050f, .036f, .014f}, 280, .80f, {.095f, .075f, .040f}, {.70f, .58f, .36f}},
            {{.040f, .020f, .060f}, 300, .80f, {.080f, .050f, .110f}, {.55f, .42f, .75f}},
            {{.016f, .036f, .050f}, 1100, .55f, {.070f, .100f, .125f}, {.60f, .75f, .85f}}};

        // ------------------------------------------------------------ small maths
        XMFLOAT3 Add(XMFLOAT3 a, XMFLOAT3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
        XMFLOAT3 Sub(XMFLOAT3 a, XMFLOAT3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
        XMFLOAT3 Mul(XMFLOAT3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
        float LenXZ(XMFLOAT3 a) { return std::sqrt(a.x * a.x + a.z * a.z); }
        float Len(XMFLOAT3 a) { return std::sqrt(a.x * a.x + a.y * a.y + a.z * a.z); }
        XMFLOAT3 Norm(XMFLOAT3 a) { const float l = Len(a); return l > 1e-5f ? Mul(a, 1 / l) : XMFLOAT3{0, 0, 1}; }
        float Smooth(float x, float a, float b) { const float t = std::clamp((x - a) / (b - a), 0.f, 1.f); return t * t * (3 - 2 * t); }
        float AngleTo(float from, float to, float maxStep)
        {
            float d = std::fmod(to - from + Pi, 2 * Pi); if (d < 0) d += 2 * Pi; d -= Pi;
            return from + std::clamp(d, -maxStep, maxStep);
        }

        Material Surface(ID3D11ShaderResourceView* texture, XMFLOAT4 tint, float emission, bool blend = false, ID3D11ShaderResourceView* normal = nullptr)
        {
            Material m{};
            m.Diffuse = tint; m.DiffuseMap = texture; m.NormalMap = normal;
            m.TexTransform = {1, 1, 0, 0}; m.MetallicFactor = 0; m.RoughnessFactor = .85f;
            m.SpecularColor = {0, 0, 0, 0}; m.EmissiveStrength = emission;
            m.DoubleSided = true;
            if (blend) m.AlphaMode = DoorwaysMaterialAlphaMode::Blend;
            return m;
        }

        XMMATRIX Place(XMFLOAT3 min, XMFLOAT3 max, float height, float yaw, XMFLOAT3 feet, float pitch = 0, float roll = 0)
        {
            const float scale = height / std::max(max.y - min.y, 1e-4f);
            return XMMatrixTranslation(-(min.x + max.x) * .5f, -min.y, -(min.z + max.z) * .5f) * XMMatrixScaling(scale, scale, scale) *
                   XMMatrixRotationZ(roll) * XMMatrixRotationX(pitch) * XMMatrixRotationY(yaw) * XMMatrixTranslation(feet.x, feet.y, feet.z);
        }

        // Where a creature's neck is as it stands: metres from the middle of its feet, before it is turned.
        XMFLOAT3 NeckLocal(const XMFLOAT3& min, const XMFLOAT3& max, const CreatureRig& rig, float height)
        {
            if (rig.Kind != CreatureRig::Type::Biped && rig.Kind != CreatureRig::Type::Robed) return {0, height * .84f, 0};
            const float scale = height / std::max(max.y - min.y, 1e-4f);
            const auto& p = rig.Pivot[CreatureRig::Head];
            return {(p.x - (min.x + max.x) * .5f) * scale, (p.y - min.y) * scale, (p.z - (min.z + max.z) * .5f) * scale};
        }

        // A creature held by the neck or pushed over (Nyxara's throw, her thrown swords): a stick from the middle of its
        // feet to its neck, turned from upright (held 0) to where the two are held (held 1); as it comes to lie it is
        // raised by a part of its depth, to lie on the ground and not in it.
        // A creature's knees, metres over its feet (her finishing kills kneel it: NyxaraKit::Wraith::Knee)
        float KneeHeight(const XMFLOAT3& min, const XMFLOAT3& max, const CreatureRig& rig, float height)
        {
            if (rig.Kind != CreatureRig::Type::Biped && rig.Kind != CreatureRig::Type::Robed) return height * .28f;
            const float scale = height / std::max(max.y - min.y, 1e-4f);
            const float knee = (rig.Pivot[CreatureRig::ShinL].y - min.y) * scale;
            return knee > .05f * height && knee < .6f * height ? knee : height * .28f;
        }
        // A creature's half-width at its shoulders, its arms on them (metres from its middle: her finishing kills keep
        // her outside it, NyxaraKit::Wraith::Width)
        float ShoulderWidth(const XMFLOAT3& min, const XMFLOAT3& max, const CreatureRig& rig, float height, float radius)
        {
            if (rig.Kind != CreatureRig::Type::Biped && rig.Kind != CreatureRig::Type::Robed) return radius;
            const float scale = height / std::max(max.y - min.y, 1e-4f), mid = (min.x + max.x) * .5f;
            const float arm = std::max(std::abs(rig.Pivot[CreatureRig::ArmL].x - mid), std::abs(rig.Pivot[CreatureRig::ArmR].x - mid)) * scale;
            return arm > .05f * height && arm < .5f * height ? arm + .07f * height : radius;
        }

        XMMATRIX HeldPlace(const XMFLOAT3& min, const XMFLOAT3& max, const CreatureRig& rig, float height, float yaw, const XMFLOAT3& standing,
                           float held, const XMFLOAT3& heldNeck, const XMFLOAT3& heldFeet)
        {
            const float scale = height / std::max(max.y - min.y, 1e-4f);
            const XMFLOAT3 local = NeckLocal(min, max, rig, height);
            const XMVECTOR upright = XMVector3Normalize(XMVector3TransformNormal(XMLoadFloat3(&local), XMMatrixRotationY(yaw)));
            XMVECTOR at = XMLoadFloat3(&heldFeet);
            XMVECTOR along = XMVector3Normalize(XMLoadFloat3(&heldNeck) - at);
            at = XMVectorLerp(XMLoadFloat3(&standing), at, held);
            along = XMVector3Normalize(XMVectorLerp(upright, along, held));
            const XMVECTOR axis = XMVector3Cross(upright, along);
            const float sine = XMVectorGetX(XMVector3Length(axis)), cosine = XMVectorGetX(XMVector3Dot(upright, along));
            const XMMATRIX tilt = sine > 1e-5f ? XMMatrixRotationAxis(axis, std::atan2(sine, cosine)) : XMMatrixIdentity();
            const float lying = 1 - std::clamp(XMVectorGetY(along), 0.f, 1.f);
            at += XMVectorSet(0, held * lying * (max.z - min.z) * scale * .3f, 0, 0);
            return XMMatrixTranslation(-(min.x + max.x) * .5f, -min.y, -(min.z + max.z) * .5f) * XMMatrixScaling(scale, scale, scale) *
                   XMMatrixRotationY(yaw) * tilt * XMMatrixTranslationFromVector(at);
        }

        std::wstring Wide(const std::string& s)
        {
            std::wstring w(s.begin(), s.end());
            for (auto& c : w) c = c == L'_' ? L' ' : static_cast<wchar_t>(std::towupper(c));
            return w;
        }

        float EnvFloat(const char* name, float fallback)
        {
            char buffer[32] = {};
            if (!GetEnvironmentVariableA(name, buffer, sizeof(buffer)) || !buffer[0]) return fallback;
            return static_cast<float>(std::atof(buffer));
        }
        // The save file: journey.sav in the user data folder, or the file a test names.
        std::filesystem::path SavePath(bool& test)
        {
            char named[512] = {};
            test = GetEnvironmentVariableA(SaveEnvironmentVariable, named, sizeof(named)) > 0 && named[0];
            return test ? std::filesystem::path(named) : ResolveDoorwaysSettingsPaths().Player.parent_path() / SaveFileName;
        }

        void Log(const char* format, ...)
        {
            char buffer[512];
            va_list args; va_start(args, format); std::vsnprintf(buffer, sizeof(buffer), format, args); va_end(args);
            OutputDebugStringA(buffer);
        }
        // which way it goes from where it faces, smoothed: its legs step that way (CreaturePose::Heading); standing
        // (under .3 m/s), as it was
        void Head(float& heading, const XMFLOAT3& went, float yaw, float dt)
        {
            if (LenXZ(went) < .3f * dt) return;
            const float way = std::remainder(std::atan2(went.x, went.z) - yaw, 2 * Pi);
            heading = std::remainder(heading + std::remainder(way - heading, 2 * Pi) * std::min(1.f, dt * 8), 2 * Pi);
        }
        // its legs' phase goes quicker stepping aside, where its steps are shorter (CreatureRig: they open .30 rad a leg
        // where they swing .55 ahead or back)
        float Shorter(float heading)
        {
            const float ahead = std::cos(heading), aside = std::sin(heading) * .30f / .55f;
            return std::min(1.8f, 1 / std::max(.3f, std::sqrt(ahead * ahead + aside * aside)));
        }
    }

    float Journey::Random()
    {
        mSeed = mSeed * 1664525u + 1013904223u;
        return static_cast<float>((mSeed >> 8) & 0xFFFFFF) / 16777216.f;
    }

    // ================================================================ loading
    bool Journey::LoadModel(Renderer& renderer, const std::string& base, Model& out, std::string& error, ID3D11ShaderResourceView* sharedTexture, const std::string& textureBase)
    {
        const auto root = ResolveDoorwaysRuntimePath("assets/Compiled");
        DoorwaysLoadedDMesh mesh;
        if (!LoadDoorwaysDMesh(root / (base + ".dmesh"), mesh, &error)) return false;
        if (mesh.Vertices.empty()) { error = base + ".dmesh has no vertices"; return false; }
        out.Min = {1e9f, 1e9f, 1e9f}; out.Max = {-1e9f, -1e9f, -1e9f};
        for (const auto& v : mesh.Vertices)
        {
            out.Min.x = std::min(out.Min.x, v.Position.X); out.Max.x = std::max(out.Max.x, v.Position.X);
            out.Min.y = std::min(out.Min.y, v.Position.Y); out.Max.y = std::max(out.Max.y, v.Position.Y);
            out.Min.z = std::min(out.Min.z, v.Position.Z); out.Max.z = std::max(out.Max.z, v.Position.Z);
        }
        if (!renderer.CreateDoorwaysGpuMeshFromLoadedDMesh(mesh, out.Mesh, &error)) return false;
        if ((base.rfind("Cities/", 0) == 0 || base.rfind("Places/", 0) == 0) && mesh.Indices.size() >= 3)
        {   // a building, or something that stands at a place beside the road: where its roofs, walls and towers are highest, so she can come down on them (TopAt)
            const int n = RoofGrid;
            out.Top.assign(static_cast<size_t>(n) * n, -1.0e9f);
            const float cx = (std::max)(out.Max.x - out.Min.x, 1e-4f) / n, cz = (std::max)(out.Max.z - out.Min.z, 1e-4f) / n;
            for (size_t i = 0; i + 2 < mesh.Indices.size(); i += 3)
            {
                const auto& a = mesh.Vertices[mesh.Indices[i]].Position; const auto& b = mesh.Vertices[mesh.Indices[i + 1]].Position;
                const auto& c = mesh.Vertices[mesh.Indices[i + 2]].Position;
                const float det = (b.Z - c.Z) * (a.X - c.X) + (c.X - b.X) * (a.Z - c.Z);
                const int x0 = std::clamp(static_cast<int>(((std::min)({a.X, b.X, c.X}) - out.Min.x) / cx), 0, n - 1);
                const int x1 = std::clamp(static_cast<int>(((std::max)({a.X, b.X, c.X}) - out.Min.x) / cx), 0, n - 1);
                const int z0 = std::clamp(static_cast<int>(((std::min)({a.Z, b.Z, c.Z}) - out.Min.z) / cz), 0, n - 1);
                const int z1 = std::clamp(static_cast<int>(((std::max)({a.Z, b.Z, c.Z}) - out.Min.z) / cz), 0, n - 1);
                for (int gz = z0; gz <= z1; ++gz)
                    for (int gx = x0; gx <= x1; ++gx)
                    {
                        float& top = out.Top[static_cast<size_t>(gz) * n + gx];
                        if (std::abs(det) < 1e-9f) { top = (std::max)(top, (std::max)({a.Y, b.Y, c.Y})); continue; }   // a wall, seen from above
                        const float px = out.Min.x + (gx + .5f) * cx, pz = out.Min.z + (gz + .5f) * cz;
                        const float u = ((b.Z - c.Z) * (px - c.X) + (c.X - b.X) * (pz - c.Z)) / det;
                        const float v = ((c.Z - a.Z) * (px - c.X) + (a.X - c.X) * (pz - c.Z)) / det, w = 1 - u - v;
                        if (u < -.02f || v < -.02f || w < -.02f) continue;
                        top = (std::max)(top, u * a.Y + v * b.Y + w * c.Y);
                    }
            }
        }
        // the far version, when the model has one (it shares the textures: it is the near one reduced, its UVs kept)
        const auto farPath = root / (base + "Far.dmesh");
        if (std::filesystem::exists(farPath))
        {
            DoorwaysLoadedDMesh farMesh;
            if (!LoadDoorwaysDMesh(farPath, farMesh, &error) || !renderer.CreateDoorwaysGpuMeshFromLoadedDMesh(farMesh, out.Far, &error)) return false;
            out.HasFar = true;
        }
        if (sharedTexture) { out.Texture = sharedTexture; return true; }
        DoorwaysTextureLoadDesc desc;
        desc.Path = root / ((textureBase.empty() ? base : textureBase) + "BaseColor.png");
        desc.Semantic = DoorwaysMaterialTextureSemantic::BaseColor;
        desc.GenerateMips = true;
        DoorwaysTextureLoadResult result;
        if (!renderer.LoadDoorwaysTexture(desc, result, &error)) return false;
        out.Texture = result.SRV;
        const auto normalPath = root / ((textureBase.empty() ? base : textureBase) + "Normal.png");
        if (std::filesystem::exists(normalPath))
        {
            DoorwaysTextureLoadDesc normalDesc;
            normalDesc.Path = normalPath; normalDesc.Semantic = DoorwaysMaterialTextureSemantic::Normal; normalDesc.GenerateMips = true;
            DoorwaysTextureLoadResult normalResult;
            if (!renderer.LoadDoorwaysTexture(normalDesc, normalResult, &error)) return false;
            out.Normal = normalResult.SRV;
        }
        return true;
    }

    bool Journey::LoadRoad(std::string& error)
    {
        const auto path = ResolveDoorwaysRuntimePath(RoadFile);
        std::ifstream file(path);
        if (!file) { error = std::string("cannot open ") + RoadFile; return false; }
        std::string line;
        while (std::getline(file, line))
        {
            if (line.empty() || line[0] == '#') continue;
            std::istringstream in(line);
            std::string tag; in >> tag;
            if (tag == "STEP") in >> mStep;
            else if (tag == "S") { int index; std::string name; in >> index >> name; mStageNames.push_back(Wide(name)); }
            else if (tag == "P") { Sample s; in >> s.P.x >> s.P.y >> s.P.z >> s.W >> s.Stage; mSamples.push_back(s); }
            else if (tag == "A")
            {   // kind 0 a fight, 1 a guardian's, 2 the Eagle's ledge, 3 an open clearing: a fight in older versions, now free road (a trap may stand there)
                Arena a; in >> a.Stage >> a.S >> a.Kind >> a.R >> a.P.x >> a.P.y >> a.P.z;
                mArenaRows.push_back(a.Kind);
                if (a.Kind != 3) mArenas.push_back(a);
            }
            else if (tag == "C") { Chest c; in >> c.P.x >> c.P.y >> c.P.z >> c.Yaw >> c.Tier; mChests.push_back(c); }
            else if (tag == "T")
            {
                Prop p; std::string type; in >> type >> p.P.x >> p.P.y >> p.P.z >> p.Yaw >> p.Height;
                p.Type = -1;
                for (int i = 0; i < 4; ++i) if (type == PropNames[i]) p.Type = i;
                if (p.Type >= 0) mProps.push_back(p);
            }
            else if (tag == "L") { Light l; in >> l.P.x >> l.P.y >> l.P.z >> l.Color.x >> l.Color.y >> l.Color.z >> l.Size; l.Color.w = 1; mLights.push_back(l); }
            else if (tag == "O") { float x = 0, z = 0, r = 0; in >> x >> z >> r; AddObstacle(x, z, r); }
        }
        if (mSamples.size() < 16 || mArenas.empty() || mStageNames.size() != 12) { error = "Road.txt is incomplete"; return false; }
        const int n = static_cast<int>(mSamples.size());
        for (int i = 0; i < n; ++i)
        {
            const auto& a = mSamples[std::max(0, i - 1)].P; const auto& b = mSamples[std::min(n - 1, i + 1)].P;
            const float dx = b.x - a.x, dz = b.z - a.z, l = std::max(1e-4f, std::sqrt(dx * dx + dz * dz));
            mSamples[i].Tx = dx / l; mSamples[i].Tz = dz / l; mSamples[i].Nx = dz / l; mSamples[i].Nz = -dx / l;
        }
        // arena chests (tier 1 and 2) follow the "A" rows in file order; the chest of an open clearing is free to take
        size_t row = 0; int arena = 0;
        for (auto& c : mChests)
            if (c.Tier > 0)
            {
                while (row < mArenaRows.size() && mArenaRows[row] == 2) { ++row; ++arena; }   // the Eagle's ledge has none
                if (row >= mArenaRows.size()) break;
                if (mArenaRows[row] == 3) c.Arena = -1; else c.Arena = arena++;
                ++row;
            }
        return true;
    }

    // The seven cities: models (one texture sheet per city), buildings and street lights. Scenery that
    // the world builder put where a city now stands is removed.
    bool Journey::LoadCities(Renderer& renderer, std::string& error)
    {
        std::ifstream file(ResolveDoorwaysRuntimePath(CitiesFile));
        if (!file) { error = std::string("cannot open ") + CitiesFile; return false; }
        std::vector<std::pair<std::string, Microsoft::WRL::ComPtr<ID3D11ShaderResourceView>>> sheets;   // loaded once per city
        std::string line;
        while (std::getline(file, line))
        {
            if (line.empty() || line[0] == '#') continue;
            std::istringstream in(line);
            std::string tag; in >> tag;
            if (tag == "O") { float x = 0, z = 0, r = 0; in >> x >> z >> r; AddObstacle(x, z, r, true); }   // a house: she walks round it, or stands on it
            else if (tag == "CITY") { City c; int index; std::string key, name; in >> index >> key >> name >> c.S0 >> c.S1 >> c.P.x >> c.P.y >> c.P.z; mCities.push_back(c); }
            else if (tag == "M")
            {
                int index; std::string model, sheet; in >> index >> model >> sheet;
                ID3D11ShaderResourceView* shared = nullptr;
                for (const auto& known : sheets) if (known.first == sheet) shared = known.second.Get();
                mCityModels.emplace_back();
                if (!LoadModel(renderer, model, mCityModels.back(), error, shared, sheet)) return false;
                if (!shared) sheets.emplace_back(sheet, mCityModels.back().Texture);
            }
            else if (tag == "B")
            {
                Building b; in >> b.Model >> b.P.x >> b.P.y >> b.P.z >> b.Yaw >> b.Height;
                if (b.Model >= 0 && b.Model < static_cast<int>(mCityModels.size())) mBuildings.push_back(b);
            }
            else if (tag == "L") { Light l; in >> l.P.x >> l.P.y >> l.P.z >> l.Color.x >> l.Color.y >> l.Color.z >> l.Size; l.Color.w = 1; mLights.push_back(l); }
        }
        if (static_cast<int>(mCities.size()) != Story::CityCount) { error = "Cities.txt is incomplete"; return false; }
        const auto inCity = [&](float s) { for (const auto& c : mCities) if (s > c.S0 - 6 && s < c.S1 + 6) return true; return false; };
        std::erase_if(mProps, [&](const Prop& prop) { return inCity(static_cast<float>(Nearest(prop.P.x, prop.P.z, -1, 0)) * mStep); });
        BuildTroubles();
        return true;
    }

    // The places beside the road: an inn, a witch's house, a rock of carved faces, arches over the road, and the small
    // things people left (art/places: prepare_places.py makes the models from the Meshy library, build_places.py says
    // where they stand). What stands there is drawn, walked round and landed on exactly as a city's buildings are, so
    // the models join mCityModels and the things join mBuildings. A place with a name is a Site: she finds it by
    // coming near, once (UpdatePlaces); its words are Story::Places.
    bool Journey::LoadPlaces(Renderer& renderer, std::string& error)
    {
        std::ifstream file(ResolveDoorwaysRuntimePath(PlacesFile));
        if (!file) { error = std::string("cannot open ") + PlacesFile; return false; }
        const int firstModel = static_cast<int>(mCityModels.size());
        const size_t worldObstacles = mObstacles.size();
        std::string line;
        while (std::getline(file, line))
        {
            if (line.empty() || line[0] == '#') continue;
            std::istringstream in(line);
            std::string tag; in >> tag;
            if (tag == "M")
            {   // M index model roofs: roofs = 1 when she can come down on it
                int index = 0, roofs = 1; std::string model; in >> index >> model >> roofs;
                mCityModels.emplace_back();
                if (!LoadModel(renderer, model, mCityModels.back(), error)) return false;
                if (!roofs) mCityModels.back().Top.clear();
                mPlaceModel[model.substr(model.find('/') + 1)] = static_cast<int>(mCityModels.size()) - 1;
            }
            else if (tag == "B")
            {
                Building b; in >> b.Model >> b.P.x >> b.P.y >> b.P.z >> b.Yaw >> b.Height >> b.Far;
                b.Model += firstModel;
                if (b.Model >= firstModel && b.Model < static_cast<int>(mCityModels.size())) mBuildings.push_back(b);
            }
            else if (tag == "O" || tag == "o") { float x = 0, z = 0, r = 0; in >> x >> z >> r; AddObstacle(x, z, r, tag == "O"); }   // O: she may stand on it; o: only round it
            else if (tag == "C") { Glade g; in >> g.X >> g.Z >> g.R; mGlades.push_back(g); }
            else if (tag == "L") { Light l; in >> l.P.x >> l.P.y >> l.P.z >> l.Color.x >> l.Color.y >> l.Color.z >> l.Size; l.Color.w = 1; mLights.push_back(l); }
            else if (tag == "SITE") { Site s; int index = 0; in >> index >> s.S >> s.P.x >> s.P.y >> s.P.z >> s.R; mSites.push_back(s); }
        }
        if (static_cast<int>(mSites.size()) != Story::PlaceCount) { error = "Places.txt does not agree with Story::Places (run art/places/build_places.py)"; return false; }
        // the trees and rocks the world builder put where a place now stands go, and so does what she walked round there
        const auto inGlade = [&](float x, float z) { for (const auto& g : mGlades) if ((x - g.X) * (x - g.X) + (z - g.Z) * (z - g.Z) < g.R * g.R) return true; return false; };
        std::erase_if(mProps, [&](const Prop& prop) { return inGlade(prop.P.x, prop.P.z); });
        std::vector<Obstacle> kept;
        for (size_t i = 0; i < mObstacles.size(); ++i)
            if (i >= worldObstacles || mObstacles[i].House || !inGlade(mObstacles[i].X, mObstacles[i].Z)) kept.push_back(mObstacles[i]);
        mObstacles.clear(); mObstacleGrid.clear();
        for (const auto& o : kept) AddObstacle(o.X, o.Z, o.R, o.House);
        BuildTraps();
        Log("[JOURNEY] places: %d models, %d named places, %d clearings.\n", static_cast<int>(mCityModels.size()) - firstModel, static_cast<int>(mSites.size()), static_cast<int>(mGlades.size()));
        return true;
    }

    unsigned long long Journey::PlaceBits() const
    {
        unsigned long long bits = 0;
        for (size_t i = 0; i < mSites.size() && i < 64; ++i) if (mSites[i].Found) bits |= 1ull << i;
        return bits;
    }

    // She finds a place by coming near it, on foot or on the wing: its name and a line of its story are shown once,
    // it is written into the journal (F1, PLACES) and it pays a few crystals.
    void Journey::UpdatePlaces(WorldState& world)
    {
        if (mFighting || mFinale != Finale::None) return;
        const XMFLOAT3 p = world.MainPlayer.Position;
        int found = 0;
        for (const auto& s : mSites) found += s.Found ? 1 : 0;
        for (int i = 0; i < static_cast<int>(mSites.size()); ++i)
        {
            Site& s = mSites[i];
            if (s.Found || LenXZ(Sub(p, s.P)) > s.R || std::abs(p.y - s.P.y) > PlaceFindHeight) continue;
            s.Found = true; ++found;
            const Story::Place& words = Story::Places[i];
            Announce(L"A PLACE ON THE ROAD  -  " + std::to_wstring(found) + L" OF " + std::to_wstring(mSites.size()), Ui::Upper(words.Name), words.Text, 7.f);
            Sound::Play("world/bell", .6f, 0); Sound::Play("world/crystal", .6f, .05f);
            mGrowth.Crystals += PlaceCrystals;
            mJournal.Unread |= 1u << Story::PlacesPage;
            Notify(HudArt::IconBook, Palette::GoldLight, L"PLACE FOUND", std::to_wstring(PlaceCrystals) + L" crystals. F1 keeps what you have seen of the road.", 6);
            Log("[JOURNEY] place %d found at %.0f m: %ls.\n", i + 1, mS, words.Name);
            Save();
            break;   // one at a time
        }
    }

    // A journey that begins past a city (an old save, a test start) has been through it and holds its gift.
    void Journey::MarkCitiesBehind()
    {
        const float checkpoint = mArenasCleared > 0 ? mArenas[std::min(mArenasCleared, static_cast<int>(mArenas.size())) - 1].S : 0;
        for (auto& c : mCities) if (c.S1 < checkpoint) c.Visited = true;
    }

    float Journey::DamageTaken() const { return Collection::DamageTaken(mCollection, CitiesVisited()) * MonsterDamageScale * (Gift(3) ? StoneDamageScale : 1.f) * Growth::DamageTaken(mGrowth) * mMountainTaken; }
    int Journey::PotionHealth() const { return PotionHeal + (Gift(0) ? WinePotionHeal : 0) + (Gift(2) ? BlessingPotionHeal : 0); }
    unsigned Journey::CityBits() const
    {
        unsigned bits = 0;
        for (size_t i = 0; i < mCities.size(); ++i) if (mCities[i].Visited) bits |= 1u << i;
        return bits;
    }
    int Journey::CitiesVisited() const
    {
        int count = 0;
        for (const auto& city : mCities) count += city.Visited ? 1 : 0;
        return count;
    }
    // One feather of her father in each region: a third of the way through it, at the very edge of the road,
    // away from arenas and cities, on alternating sides.
    void Journey::PlaceFatherFeathers()
    {
        mFatherFeathers.assign(Collection::FeatherCount, XMFLOAT3{0, -1000, 0});
        for (int stage = 0; stage < Collection::FeatherCount; ++stage)
        {
            int first = -1, last = -1;
            for (int i = 0; i < static_cast<int>(mSamples.size()); ++i)
                if (mSamples[i].Stage == stage) { if (first < 0) first = i; last = i; }
            if (first < 0) continue;
            const auto taken = [&](int i)
            {
                const float s = static_cast<float>(i) * mStep;
                if (s < 60) return true;                                    // not in sight of where the road begins
                for (const auto& a : mArenas) if (std::abs(s - a.S) < a.R + ArenaCageMargin + 10) return true;
                for (const auto& c : mCities) if (s > c.S0 - 15 && s < c.S1 + 15) return true;
                return false;
            };
            int index = first + (last - first) / 3;
            while (index < last && taken(index)) index += 5;
            if (taken(index)) continue;
            const Sample& s = mSamples[index];
            const float side = stage % 2 ? -1.f : 1.f, lateral = std::max(0.f, s.W - 1.3f) * side;
            mFatherFeathers[stage] = {s.P.x + s.Nx * lateral, s.P.y + 1.1f, s.P.z + s.Nz * lateral};
        }
    }
    void Journey::UpdateFatherFeathers(WorldState& world)
    {
        for (int i = 0; i < static_cast<int>(mFatherFeathers.size()); ++i)
        {
            if (mCollection.Feathers >> i & 1u) continue;
            XMFLOAT3 to = Sub(mFatherFeathers[i], world.MainPlayer.Position);
            if (LenXZ(to) > FatherFeatherReach || std::abs(to.y) > 4) continue;
            mCollection.Feathers |= 1u << i;
            auto& kit = GetNyxaraKit();
            kit.Effect(mFatherFeathers[i], {.75f, .9f, 1.f, 1}, 40, 5.f, .26f);
            Sound::Play("world/gift", .8f, 0);
            Notify(HudArt::IconFeather, Palette::Moon, L"A FEATHER OF YOUR FATHER",
                   std::to_wstring(Collection::FeathersFound(mCollection)) + L" of " + std::to_wstring(Collection::FeatherCount) + L". Your wings carry you faster.", 6);
            Log("[JOURNEY] father's feather %d found at %.0f m.\n", i + 1, mS);
            Save();
        }
    }
    float Journey::CageEnd(const Arena& a, float end) const
    {
        return std::clamp(a.S + end * (a.R + ArenaCageMargin), 0.f, static_cast<float>(mSamples.size() - 1) * mStep);
    }

    bool Journey::Initialize(Renderer& renderer, WorldState& world, std::string& error)
    {
        mCreatureStations = false;
        mReady = false;
        if (!LoadRoad(error)) return false;
        if (!LoadCities(renderer, error) || !LoadPlaces(renderer, error) || !WorldMap::Load(renderer, error)) return false;
        PlaceFatherFeathers();
        {   // nothing grows inside a city
            std::vector<Nature::Clearing> clearings;
            for (const auto& c : mCities) clearings.push_back({c.P.x, c.P.z, (c.S1 - c.S0) * .5f + 30.f});
            for (const auto& g : mGlades) clearings.push_back({g.X, g.Z, g.R});   // nor where a place stands
            GetNature().SetClearings(std::move(clearings));
            if (!mSamples.empty()) GetNature().SetRoadStart(mSamples[0].P.x, mSamples[0].P.z);   // grass behind the first stone too
        }
        for (const auto& sample : mSamples) mRoadPoints.push_back({sample.P.x, sample.P.z});
        mPatrols.clear(); mPatrolNext = 0;
        {   // roaming packs: one every PatrolEvery metres of the road between two arenas
            float previous = 60;
            for (const auto& a : mArenas)
            {
                const float lo = previous + 30, hi = a.S - a.R - 30;
                const int n = hi > lo ? std::clamp(static_cast<int>((hi - lo) / PatrolEvery) + 1, 1, 6) : 0;
                for (int k = 0; k < n; ++k) mPatrols.push_back(lo + (hi - lo) * (static_cast<float>(k) + .5f) / static_cast<float>(n));
                previous = a.S + a.R;
            }
            // no pack waits inside a city
            std::erase_if(mPatrols, [&](float s) { for (const auto& c : mCities) if (s > c.S0 - 12 && s < c.S1 + 12) return true; return false; });
            // nor in a trap (on the course of the gate run they stay: only its switch and its gate are kept clear)
            std::erase_if(mPatrols, [&](float s)
            {
                for (const auto& t : mTraps)
                    if (t.Kind == TrapGate ? (std::abs(s - t.S) < 25 || std::abs(s - t.S - t.Length) < 25) : std::abs(s - t.S) < t.Length * .5f + 20) return true;
                return false;
            });
        }
        mModels.resize(KindCount);
        for (int k = 0; k < KindCount; ++k)
        {
            if (!Kinds[k].Model[0]) continue;
            if (!LoadModel(renderer, Kinds[k].Model, mModels[k], error)) return false;
            if (!mModels[k].Rig.Load(ResolveDoorwaysRuntimePath("assets/Compiled") / (std::string(Kinds[k].Model) + ".rig"), error)) return false;
            mModels[k].Rig.Sole = mModels[k].Min.y;
            if (k != ChestKind && mModels[k].Rig.Kind == CreatureRig::Type::None) Log("[CaucasianEagle] %s has no .rig: it is drawn rigid\n", Kinds[k].Model);
        }
        mPropModels.resize(4);
        for (int i = 0; i < 4; ++i)
            if (!LoadModel(renderer, PropModels[i], mPropModels[i], error)) return false;

        auto& kit = GetNyxaraKit();
        kit.SetExternalEnemies(true);
        mMonsters.clear();
        mEnv[0] = 1;

        mTimeScale = 1;
        const bool unattended = GameSession().Unattended;
        mPilot = unattended && EnvFloat(PilotEnvironmentVariable, 0) > 0;
        mShowcase = unattended && !mPilot;
        if (mPilot)
        {
            mTimeScale = std::clamp(EnvFloat(SpeedEnvironmentVariable, 1), 1.f, 12.f);
            kit.SetAutoKeys(&mPilotKeys);
        }
        const float startArena = EnvFloat(StartEnvironmentVariable, -1);
        {   // unattended runs never touch the player's save (a test may name a save of its own)
            bool test = false; SavePath(test);
            if ((!unattended || test) && startArena < 0) Load();
        }
        if (startArena >= 0) { mArenasCleared = std::clamp(static_cast<int>(startArena), 0, static_cast<int>(mArenas.size())); mFeathers = mArenasCleared; }
        if (!mCitiesInSave) MarkCitiesBehind();
        mMapForced = unattended && EnvFloat(MapEnvironmentVariable, 0) > 0;
        mPauseForced = unattended && EnvFloat(PauseEnvironmentVariable, 0) > 0;
        mGuideForced = unattended ? static_cast<int>(EnvFloat(GuideEnvironmentVariable, 0)) : 0;
        mGrowthForced = unattended && EnvFloat(GrowthEnvironmentVariable, 0) > 0;
        if (unattended && EnvFloat(GrowthEnvironmentVariable, 0) > 1)       // =2: the second page, with things to show
        {
            mGrowthPage = 1; mCollection.Links = 2; mCollection.Feathers = 0x2D; mCollection.Runes[0] = 1; mCollection.Runes[2] = 2; mCollection.Set = 2;
            for (int i = 0; i < Collection::CharmKinds; ++i) mCollection.Charms[i] = (i * 2 + 1) % (CharmSet + 1);
        }
        if (mGrowthForced) { mGrowth.Crystals = 150; mGrowth.Potions = 2; mGrowth.Level[Growth::Wings] = 2; mGrowth.Level[Growth::Swords] = 1; mGrowth.Level[Growth::Armour] = 1; mGrowth.Level[Growth::Power] = 3; }
        mFormShown = Growth::Form(mGrowth);
        if (mArenasCleared >= static_cast<int>(mArenas.size()) && !mCompleted)
        {   // the Eagle has fallen but the chain still holds (a save made between the two, or a test start)
            mFinale = Finale::Chains;
            GetAmiraniMountain().SetEagleAway(true);
            for (const float side : {-1.f, 1.f})
                Spawn(ChainKind, {MountainX + side * LedgeHalfWidth * .62f, LedgeHeight, LedgeWalkBackZ - 2.5f}, false, 1);
        }
        if (mHasSavePoint) mPendingTeleport = true;   // she begins where the game was last saved
        if (mArenasCleared > 0)
        {
            mPendingTeleport = true;
            mJournal.ChaptersReached = mArenasCleared >= static_cast<int>(mArenas.size()) ? 12 : mArenas[mArenasCleared - 1].Stage + 1;
        }
        if (mCompleted) { mJournal.ChaptersReached = 12; mJournal.EndReached = 3; }
        else if (mFinale == Finale::Chains) mJournal.EndReached = 2;
        mJournalForced = static_cast<int>(EnvFloat(JournalEnvironmentVariable, 0));
        mRestartTest = EnvFloat(RestartEnvironmentVariable, 0);
        if (mJournalForced > 10)
        {
            mJournalForced -= 10; mJournal.ChaptersReached = 12; mJournal.EndReached = 3; mLore = 12;
            for (auto& site : mSites) site.Found = true;
        }
        if (!unattended)
        {   // every launch: where the story is read; on a new road the legend is marked as new
            Notify(HudArt::IconBook, Palette::GoldLight, L"THE STORY", L"Press F1 at any time to read it.", 10);
            if (mArenasCleared == 0) mJournal.Unread |= 1u << Story::Legend;
        }
        if (mShowcase)
        {   // scripted showcase: a mixed pack around the arrival point
            const XMFLOAT3 o = world.MainPlayer.Position;
            const int pack[6] = {Chinka, Kudiani, Ochokochi, Ali, Chinka, Almasty};
            for (int i = 0; i < 6; ++i)
            {
                const float a = (static_cast<float>(i) + .5f) * Pi / 3, r = 8.5f + 2.5f * static_cast<float>(i % 2);
                Spawn(pack[i], {o.x + std::sin(a) * r, o.y, o.z + std::cos(a) * r}, false, 1);
            }
        }
        mReady = true;
        Log("[PASS] Journey: road %.0f m, %d arenas, %d chests, %d props, %d lights, %d cities with %d buildings; cleared %d.\n",
            static_cast<float>(mSamples.size()) * mStep, static_cast<int>(mArenas.size()), static_cast<int>(mChests.size()),
            static_cast<int>(mProps.size()), static_cast<int>(mLights.size()), static_cast<int>(mCities.size()),
            static_cast<int>(mBuildings.size()), mArenasCleared);
        return true;
    }

    // ================================================================ save file
    bool Journey::CanMark() const
    {
        return mPlaced && mAlive && !mFighting && !mShowcase && (mFinale == Finale::None || mFinale == Finale::Done);
    }

    // After a death, and when a session begins: she stands where the game was last saved. On the road she stands on
    // the road; out on the land she stands on the land (or the roof) at that place, whatever height she saved at.
    void Journey::WakeAtSavePoint(WorldState& world)
    {
        const float fallback = mArenasCleared > 0 ? mArenas[std::min(mArenasCleared, static_cast<int>(mArenas.size())) - 1].S : StartS;
        if (!mHasSavePoint || mSavePoint.z > LedgeWalkFrontZ - 30.f) { Teleport(world, fallback); return; }   // (none in an older save; the ledge has its own ground)
        const int i = Nearest(mSavePoint.x, mSavePoint.z, -1, 0);
        const Sample& s = mSamples[i];
        const float lateral = (mSavePoint.x - s.P.x) * s.Nx + (mSavePoint.z - s.P.z) * s.Nz;
        Teleport(world, static_cast<float>(i) * mStep);
        auto& p = world.MainPlayer;
        p.Position.x = mSavePoint.x; p.Position.z = mSavePoint.z;
        if (std::abs(lateral) > s.W - .5f) p.Position.y = std::max(GetNature().Height(p.Position.x, p.Position.z), TopAt(p.Position.x, p.Position.z)) + .4f;
        p.GroundY = p.Position.y;
        mHere = p.Position;
    }

    void Journey::Save() const
    {
        bool test = false;
        const auto path = SavePath(test);
        if (GameSession().Unattended && !test) return;
        if (CanMark()) { mSavePoint = mHere; mHasSavePoint = true; }
        std::error_code ignored;
        std::filesystem::create_directories(path.parent_path(), ignored);
        std::ofstream file(path, std::ios::trunc);
        if (!file) return;
        file << "CaucasianEagleJourney 2\n" << mArenasCleared << ' ' << mGold << ' ' << mFeathers << ' ' << mLore << ' ' << mDeaths << ' '
             << (mCompleted ? 1 : 0) << ' ' << static_cast<int>(mPlaySeconds) << '\n';
        for (const auto& c : mChests) file << (c.Opened ? '1' : '0');
        file << '\n';
        unsigned cities = 0;                                    // bit per city she has entered (absent in older saves)
        for (size_t i = 0; i < mCities.size(); ++i) if (mCities[i].Visited) cities |= 1u << i;
        file << cities << '\n';
        file << mGrowth.Crystals << ' ' << mGrowth.Potions;      // absent in saves from before crystals
        for (const int level : mGrowth.Level) file << ' ' << level;
        file << '\n';
        for (const int charms : mCollection.Charms) file << charms << ' ';      // absent in saves from before the collection
        file << mCollection.Links << ' ' << mCollection.Feathers;
        for (const int runes : mCollection.Runes) file << ' ' << runes;
        file << ' ' << mCollection.Set << '\n';
        file << PlaceBits() << '\n';                           // the places she has found (absent in saves from before them)
        file << TrapBits() << '\n';                            // the traps she has beaten (absent in saves from before them)
        if (mHasSavePoint) file << mSavePoint.x << ' ' << mSavePoint.y << ' ' << mSavePoint.z << '\n';   // where she wakes (absent in saves from before it: the last arena won)
    }

    void Journey::Load()
    {
        bool test = false;
        const auto path = SavePath(test);
        std::ifstream file(path);
        std::string magic; int version = 0;
        if (!(file >> magic >> version) || magic != "CaucasianEagleJourney" || (version != 1 && version != 2)) return;
        int completed = 0, seconds = 0;
        if (!(file >> mArenasCleared >> mGold >> mFeathers >> mLore >> mDeaths >> completed >> seconds)) { mArenasCleared = 0; return; }
        if (version == 1)
        {   // version 1 counted the open clearings as fights: the fights she had won, counted as they are now
            int rows = 0, fights = 0;
            for (const int kind : mArenaRows) { if (rows >= mArenasCleared) break; ++rows; if (kind != 3) ++fights; }
            mArenasCleared = fights;
        }
        mArenasCleared = std::clamp(mArenasCleared, 0, static_cast<int>(mArenas.size()));
        mLore = std::clamp(mLore, 0, 12);
        mCompleted = completed != 0; mPlaySeconds = static_cast<float>(seconds);
        std::string opened; file >> opened;
        for (size_t i = 0; i < mChests.size() && i < opened.size(); ++i) mChests[i].Opened = opened[i] == '1';
        unsigned cities = 0;
        if (file >> cities)
        {
            mCitiesInSave = true;
            for (size_t i = 0; i < mCities.size(); ++i) mCities[i].Visited = (cities >> i & 1u) != 0;
        }
        Growth::State growth;
        bool read = static_cast<bool>(file >> growth.Crystals >> growth.Potions);
        for (int& level : growth.Level) read = read && static_cast<bool>(file >> level);
        if (read)
        {
            growth.Crystals = std::max(0, growth.Crystals); growth.Potions = std::clamp(growth.Potions, 0, MaxPotions);
            for (int row = 0; row < Growth::RowCount; ++row) growth.Level[row] = std::clamp(growth.Level[row], 0, Growth::Max(row));
            mGrowth = growth;
        }
        else mGrowth.Crystals = SaveCrystalsPerArena * mArenasCleared;   // an older journey: she is paid for the fights already won
        Collection::State kept;
        read = true;
        for (int& charms : kept.Charms) read = read && static_cast<bool>(file >> charms);
        read = read && static_cast<bool>(file >> kept.Links >> kept.Feathers);
        for (int& runes : kept.Runes) read = read && static_cast<bool>(file >> runes);
        read = read && static_cast<bool>(file >> kept.Set);
        if (read)
        {
            for (int& charms : kept.Charms) charms = std::clamp(charms, 0, CharmSet);
            kept.Links = std::clamp(kept.Links, 0, Collection::LinkCount);
            kept.Feathers &= (1u << Collection::FeatherCount) - 1;
            for (int& runes : kept.Runes) runes = std::clamp(runes, 0, MaxRunes);
            if (kept.Set < -1 || kept.Set >= Collection::RuneCount || (kept.Set >= 0 && kept.Runes[kept.Set] == 0)) kept.Set = -1;
            mCollection = kept;
        }
        unsigned long long places = 0;
        read = read && static_cast<bool>(file >> places);
        if (read)
            for (size_t i = 0; i < mSites.size() && i < 64; ++i) mSites[i].Found = (places >> i & 1ull) != 0;
        unsigned traps = 0;
        if (read && (file >> traps))
            for (size_t i = 0; i < mTraps.size() && i < 32; ++i) mTraps[i].Won = (traps >> i & 1u) != 0;
        XMFLOAT3 point{};
        if (file >> point.x >> point.y >> point.z) { mSavePoint = point; mHasSavePoint = true; }
        if (mCompleted) { mFinale = Finale::Done; GetAmiraniMountain().SetFreed(true); }
    }

    // ================================================================ the road
    int Journey::Nearest(float x, float z, int hint, int window) const
    {
        const int n = static_cast<int>(mSamples.size());
        const int a = hint < 0 ? 0 : std::max(0, hint - window), b = hint < 0 ? n - 1 : std::min(n - 1, hint + window);
        int best = a; float bestD = 1e30f;
        for (int i = a; i <= b; ++i)
        {
            const float dx = mSamples[i].P.x - x, dz = mSamples[i].P.z - z, d = dx * dx + dz * dz;
            if (d < bestD) { bestD = d; best = i; }
        }
        return best;
    }

    float Journey::GroundAt(float x, float z, int& index) const
    {
        if (z > LedgeWalkFrontZ && std::abs(x) < LedgeWalkHalfWidth + 2) return LedgeHeight;
        index = Nearest(x, z, index, 40);
        return mSamples[index].P.y;
    }

    XMFLOAT3 Journey::StartPoint() const
    {
        if (mSamples.empty()) return {0, 0, 95};
        return mSamples[std::clamp(static_cast<int>(StartS / mStep), 0, static_cast<int>(mSamples.size()) - 1)].P;
    }

    void Journey::Teleport(WorldState& world, float s)
    {
        const int i = std::clamp(static_cast<int>(s / mStep), 0, static_cast<int>(mSamples.size()) - 1);
        auto& p = world.MainPlayer;
        p.Position = mSamples[i].P; p.GroundY = p.Position.y; p.VerticalVelocity = 0; p.IsGrounded = true;
        p.Yaw = std::atan2(mSamples[i].Tx, mSamples[i].Tz);
        world.MainCamera.Yaw = p.Yaw;
        mIndex = i; mS = s;
    }

    // Trouble on the road. Fights are not all that stands between her and the mountain: between the arenas
    // (never near one, never in a city) the road itself is against her. The places are the same in every journey.
    //   cursed ground  lies over one half of the road; it bites while she stands in it: walk round it
    //   falling stones a stretch where stones come down on where she is; a ring shows first: keep moving
    //   wisps          three lights swing across the road; a touch burns: slip between them
    void Journey::BuildTroubles()
    {
        mTroubles.clear(); mStrikes.clear();
        if (mSamples.size() < 2) return;
        const int last = static_cast<int>(mSamples.size()) - 1;
        const float total = static_cast<float>(last) * mStep;
        unsigned seed = 0x7A3D11u;
        const auto next = [&] { seed = seed * 1664525u + 1013904223u; return static_cast<float>((seed >> 8) & 0xFFFFFF) / 16777216.f; };
        for (float s = TroubleFirst; s < total - TroubleLastBefore; s += TroubleEvery * (.75f + .5f * next()))
        {
            const float side = next() < .5f ? -1.f : 1.f, phase = next() * 6;
            bool clear = true;
            for (const auto& a : mArenas) if (std::abs(s - a.S) < a.R + TroubleClear) clear = false;
            for (const auto& c : mCities) if (s > c.S0 - TroubleClear && s < c.S1 + TroubleClear) clear = false;
            if (!clear) continue;
            const Sample& at = mSamples[std::clamp(static_cast<int>(s / mStep), 0, last)];
            Trouble t; t.Kind = static_cast<int>(mTroubles.size()) % 3 /* the three kinds in turn */; t.P = at.P; t.Phase = phase; t.S = s;
            t.Tx = at.Tx; t.Tz = at.Tz; t.Nx = at.Nx; t.Nz = at.Nz;
            if (t.Kind == 0)
            {   // over one side of the road, the other half stays free
                t.R = std::clamp(at.W * .55f, 2.2f, 4.f);
                const float lateral = side * (at.W - t.R + 1.2f);
                t.P.x += at.Nx * lateral; t.P.z += at.Nz * lateral;
            }
            else if (t.Kind == 1) t.R = RockfallReach;
            else t.R = at.W + 1.5f;   // how far the wisps swing to each side
            mTroubles.push_back(t);
        }
        Log("[JOURNEY] trouble on the road: %d places.\n", static_cast<int>(mTroubles.size()));
    }

    XMFLOAT3 Journey::WispAt(const Trouble& t, int which) const
    {
        const float lateral = std::sin(t.Clock * WispSpeed + t.Phase + static_cast<float>(which) * 2.1f) * t.R;
        const float along = (static_cast<float>(which) - static_cast<float>(WispCount - 1) * .5f) * WispGap;
        return {t.P.x + t.Nx * lateral + t.Tx * along, t.P.y + 1.f, t.P.z + t.Nz * lateral + t.Tz * along};
    }

    void Journey::UpdateTroubles(WorldState& world, CombatSystem& combat, float dt)
    {
        auto& kit = GetNyxaraKit();
        const XMFLOAT3 p = world.MainPlayer.Position;
        const bool live = !mFighting && !mCompleted && combat.PlayerActionsAllowed();
        const auto harm = [&](float base) { return std::max(1, static_cast<int>(base * DamageTaken())); };
        mTroubleNear = -1;
        for (int i = 0; i < static_cast<int>(mTroubles.size()); ++i)
        {
            Trouble& t = mTroubles[i];
            const float d = LenXZ(Sub(p, t.P));
            if (d > 80 || std::abs(p.y - t.P.y) > 8) continue;
            t.Clock += dt;
            if (!live) continue;
            if (mTroubleNear < 0 && d < t.R + TroubleWarn) mTroubleNear = i;
            if (t.Kind == 0)
            {
                if (d < t.R && kit.Hurt(world, combat, harm(MireDamage))) kit.Effect({p.x, p.y + .6f, p.z}, {.62f, .3f, .95f, 1}, 10, 2.f, .14f);
            }
            else if (t.Kind == 1)
            {
                if (d >= t.R) { t.Next = .6f; continue; }
                t.Next -= dt;
                if (t.Next > 0) continue;
                t.Next = RockfallEvery * (.8f + .4f * Random());
                const float angle = Random() * 2 * Pi, r = Random() * RockfallSpread;
                Strike strike; strike.P = {p.x + std::sin(angle) * r, p.y, p.z + std::cos(angle) * r}; strike.T = RockfallWarn;
                mStrikes.push_back(strike);
                kit.RingEffect({strike.P.x, strike.P.y + .05f, strike.P.z}, RockfallRadius + .6f, {1.f, .55f, .25f, 1}, RockfallWarn);
            }
            else
                for (int k = 0; k < WispCount; ++k)
                {
                    const XMFLOAT3 wisp = WispAt(t, k);
                    if (LenXZ(Sub(p, wisp)) < WispTouch && !kit.Blocks(world, wisp) && kit.Hurt(world, combat, harm(WispDamage)))
                        kit.Effect({p.x, p.y + 1.f, p.z}, {.55f, .85f, 1.f, 1}, 14, 3.f, .16f);
                }
        }
        for (auto& strike : mStrikes)
        {
            strike.T -= dt;
            if (strike.T > 0) continue;
            kit.Effect({strike.P.x, strike.P.y + .3f, strike.P.z}, {.8f, .7f, .6f, 1}, 24, 6.f, .22f);
            if (LenXZ(Sub(p, strike.P)) < 14) { kit.Shake(.16f); Sound::Play("combat/blow", .55f); }
            if (live && LenXZ(Sub(p, strike.P)) < RockfallRadius && !kit.Blocks(world, {strike.P.x, std::max(strike.P.y, p.y) + 3, strike.P.z}))
                kit.Hurt(world, combat, harm(RockfallDamage));
            if (strike.Trap >= 0 && strike.Trap < static_cast<int>(mTraps.size()))
            {   // a stone that comes down on the seal cracks it
                Trap& t = mTraps[strike.Trap];
                if (!t.Won && LenXZ(Sub(strike.P, t.P)) < SealRadius)
                {
                    ++t.Count;
                    kit.Effect(Add(t.P, {0, .5f, 0}), {1.f, .6f, .2f, 1}, 70, 9.f, .3f); kit.Shake(.3f); Sound::Play("combat/chain", .9f, .05f);
                    if (t.Count >= SealCracks) WinTrap(t, TrapName[TrapSeal], L"The seal is broken. Nothing falls here any more.");
                    else kit.Notice(L"THE SEAL CRACKS", 1.6f);
                }
            }
        }
        std::erase_if(mStrikes, [](const Strike& strike) { return strike.T <= 0; });
    }

    // ================================================================ traps
    // Traps of the road. Nyxara flies most of the way, so a trap that lies on the ground is no trap: each of these
    // reaches from the road to past her ceiling, and a little way out over the land at both sides. Far out over the
    // land she goes round one, as she goes round a fight. Each is beaten once, pays crystals and then stands quiet.
    //   the gate run     a light over the road opens a gate of fire far ahead, for as long as a fast flight there
    //                    takes; bars of fire rise and fall across the course and creatures wake on it. Shut, the gate
    //                    stops her in its arch (she can go over or round it, without the prize).
    //   the wind teeth   gusts throw her across a way between two walls of ice wind: steer against them
    //   the rune stones  three stones throw fire at her in turn: weave, or raise the guard
    //   the watchers     two statues turn a sheet of light each: its touch burns and wakes their guards
    //   the cracked seal stones fall on her wherever she is; one that lands on the seal cracks it: hover over it,
    //                    then get away. Three cracks break it.
    //   the Kaji press   a hammer falls across the road and throws fire out and upward; the link that hangs over it
    //                    can be broken only just after each blow (the bow reaches it)
    // Through the wind, the stones and the watchers she wins by coming in at one end and out at the other.
    int Journey::Stand(const char* model, XMFLOAT3 at, float yaw, float height, float seenFrom)
    {
        const auto found = mPlaceModel.find(model);
        if (found == mPlaceModel.end()) return -1;
        Building b; b.Model = found->second; b.P = at; b.Yaw = yaw; b.Height = height; b.Far = seenFrom;
        mBuildings.push_back(b);
        return b.Model;
    }

    unsigned Journey::TrapBits() const
    {
        unsigned bits = 0;
        for (size_t i = 0; i < mTraps.size() && i < 32; ++i) if (mTraps[i].Won) bits |= 1u << i;
        return bits;
    }

    void Journey::BuildTraps()
    {
        mTraps.clear();
        if (mSamples.size() < 2) return;
        const int last = static_cast<int>(mSamples.size()) - 1;
        const auto sample = [&](float s) -> const Sample& { return mSamples[std::clamp(static_cast<int>(s / mStep), 0, last)]; };
        for (const TrapDef& def : TrapTable)
        {
            const Sample& at = sample(def.S);
            Trap t; t.Kind = def.Kind; t.S = def.S; t.Length = TrapLength[def.Kind]; t.P = at.P;
            t.Tx = at.Tx; t.Tz = at.Tz; t.Nx = at.Nx; t.Nz = at.Nz; t.W = std::min(at.W, TrapHalf);
            const float yaw = std::atan2(at.Tx, at.Tz);
            // a spot beside the way: on the road's own stones inside its width, on the land beyond it
            const auto beside = [&](float along, float lateral, float sink)
            {
                XMFLOAT3 p{at.P.x + at.Tx * along + at.Nx * lateral, at.P.y, at.P.z + at.Tz * along + at.Nz * lateral};
                if (std::abs(lateral) > at.W - 1) p.y = std::min(p.y, GetNature().Height(p.x, p.z));
                p.y -= sink;
                return p;
            };
            switch (def.Kind)
            {
            case TrapGate:
            {
                const Sample& g = sample(def.S + t.Length);
                t.End = g.P; t.Ex = g.Tx; t.Ez = g.Tz;
                Stand(def.Model, {g.P.x, g.P.y - .7f, g.P.z}, std::atan2(g.Tx, g.Tz), GateArchTall, 520);
                for (const float side : {-1.f, 1.f})   // its piers
                    AddObstacle(g.P.x + g.Nx * side * (GateHalf + 2.6f), g.P.z + g.Nz * side * (GateHalf + 2.6f), 2.4f);
                break;
            }
            case TrapRunes:
                for (int k = 0; k < 3; ++k)
                {   // left, right, left along the way
                    const float side = k % 2 ? 1.f : -1.f;
                    t.Post[k] = beside(static_cast<float>(k - 1) * 18.f, side * (t.W + 3.f), .2f);
                    Stand(def.Model, t.Post[k], yaw + (side > 0 ? -Pi * .5f : Pi * .5f), LauncherTall, 320);
                    AddObstacle(t.Post[k].x, t.Post[k].z, 1.2f);
                    t.Fire[k] = 1.f + .85f * static_cast<float>(k);
                }
                break;
            case TrapWatch:
                t.Look = std::string(def.Model) == "Priestess" ? 1 : 0;
                for (int k = 0; k < 2; ++k)
                {   // one at each side, a little apart along the way, facing it
                    const float side = k ? 1.f : -1.f;
                    t.Post[k] = beside(side * 9.f, side * (t.W + 6.f), .2f);
                    Stand(def.Model, t.Post[k], yaw + (side > 0 ? -Pi * .5f : Pi * .5f), WatchTall, 420);
                    AddObstacle(t.Post[k].x, t.Post[k].z, t.Look ? 1.8f : 3.2f);
                    t.Fire[k] = static_cast<float>(k) * Pi;
                }
                break;
            case TrapSeal:
                if (const auto model = mPlaceModel.find(def.Model); model != mPlaceModel.end())
                {   // a round floor of old stones, SealRadius across the half
                    const Model& m = mCityModels[model->second];
                    const float tall = 2 * SealRadius * (m.Max.y - m.Min.y) / std::max(m.Max.x - m.Min.x, 1e-3f);
                    Stand(def.Model, {t.P.x, t.P.y + .03f, t.P.z}, yaw, tall, 260);
                }
                break;
            case TrapPress:
                for (const float side : {-1.f, 1.f})
                    AddObstacle(t.P.x + t.Nx * side * (t.W + PressPillarOut), t.P.z + t.Nz * side * (t.W + PressPillarOut), 1.5f);
                break;
            default: break;
            }
            mTraps.push_back(t);
        }
        // the small troubles keep out of them
        std::erase_if(mTroubles, [&](const Trouble& trouble)
        {
            for (const auto& t : mTraps)
            {
                if (t.Kind == TrapGate) { if (std::abs(trouble.S - t.S) < 30 || std::abs(trouble.S - t.S - t.Length) < 30) return true; }
                else if (std::abs(trouble.S - t.S) < t.Length * .5f + 25) return true;
            }
            return false;
        });
        Log("[JOURNEY] traps: %d; small troubles left: %d.\n", static_cast<int>(mTraps.size()), static_cast<int>(mTroubles.size()));
    }

    void Journey::WinTrap(Trap& t, const wchar_t* name, const wchar_t* line)
    {
        t.Won = true; t.In = false; t.Entered = false; t.State = 0;
        int won = 0;
        for (const auto& other : mTraps) won += other.Won ? 1 : 0;
        mGrowth.Crystals += TrapCrystals;
        Announce(L"A TRAP OF THE ROAD BEATEN  -  " + std::to_wstring(won) + L" OF " + std::to_wstring(mTraps.size()), name, line, 6.f);
        Sound::Play("combat/victory", .7f, 0); Sound::Play("world/crystal", .7f, .05f);
        Notify(HudArt::IconCrystal, Palette::Violet, L"TRAP BEATEN", std::to_wstring(TrapCrystals) + L" crystals. It will not wake again.", 6);
        Log("[JOURNEY] trap beaten: %ls at %.0f m (%d of %d), %.0f s played.\n", name, t.S, won, static_cast<int>(mTraps.size()), mPlaySeconds);
        Save();
    }

    void Journey::UpdateTraps(WorldState& world, CombatSystem& combat, float dt)
    {
        auto& kit = GetNyxaraKit();
        auto& pl = world.MainPlayer;
        const bool live = !mFighting && !mCompleted && mFinale == Finale::None && combat.PlayerActionsAllowed();
        const auto harm = [&](float base) { return std::max(1, static_cast<int>(base * DamageTaken())); };
        const int last = static_cast<int>(mSamples.size()) - 1;
        const auto sample = [&](float s) -> const Sample& { return mSamples[std::clamp(static_cast<int>(s / mStep), 0, last)]; };
        const float cruise = std::max(mWingSpeed, 4.f);
        // creatures a trap wakes: of that stretch of road, standing on it (no giants)
        const auto wake = [&](float s, int count)
        {
            const Sample& at = sample(s);
            const auto& roster = Rosters[at.Stage];
            int cheapest = roster[0];
            for (const int k : roster) if (Kinds[k].Cost < Kinds[cheapest].Cost) cheapest = k;
            const float scale = MonsterHealthScale * (1 + StageHealthGrowth * static_cast<float>(at.Stage));
            for (int k = 0; k < count; ++k)
            {
                int kind = roster[static_cast<size_t>(k) % roster.size()];
                if (Kinds[kind].Cost > 5) kind = cheapest;
                const Sample& here = sample(s + (Random() * 2 - 1) * 8);
                const float lateral = (Random() * 2 - 1) * std::max(.5f, here.W - 2.f);
                Spawn(kind, {here.P.x + here.Nx * lateral, here.P.y, here.P.z + here.Nz * lateral}, false, scale);
            }
        };
        mTrapNear = -1;
        for (int i = 0; i < static_cast<int>(mTraps.size()); ++i)
        {
            Trap& t = mTraps[i];
            const XMFLOAT3 p = pl.Position, chest = Add(p, {0, 1.2f, 0});
            const XMFLOAT3 rel = Sub(p, t.P);
            const float along = rel.x * t.Tx + rel.z * t.Tz, lateral = rel.x * t.Nx + rel.z * t.Nz, up = rel.y, away = LenXZ(rel);
            const auto at = [&](float a, float l, float u) { return XMFLOAT3{t.P.x + t.Tx * a + t.Nx * l, t.P.y + u, t.P.z + t.Tz * a + t.Nz * l}; };
            const float half = t.Length * .5f;

            if (t.Kind == TrapGate)
            {
                const XMFLOAT3 toGate = Sub(p, t.End);
                float gateAlong = toGate.x * t.Ex + toGate.z * t.Ez;
                const float gateAcross = toGate.x * t.Ez - toGate.z * t.Ex, gateUp = toGate.y;
                const bool inArch = std::abs(gateAcross) < GateHalf && gateUp > -4 && gateUp < GateTall;
                if (away > 500 && LenXZ(toGate) > 500) { t.Side = gateAlong; continue; }
                t.Clock += dt; t.Next = std::max(0.f, t.Next - dt);
                if (!t.Won && live)
                {
                    const XMFLOAT3 light = at(0, 0, GateSwitchHeight);
                    if (t.State == 0)
                    {
                        if (mTrapNear < 0 && (away < 34 || (std::abs(gateAlong) < 30 && std::abs(gateAcross) < GateHalf + 20))) mTrapNear = i;
                        // (the pilot of the tests walks: for it the light is touched from the road under it)
                        if (t.Next <= 0 && (mPilot ? LenXZ(Sub(p, light)) : Len(Sub(chest, light))) < GateSwitchTouch)
                        {
                            t.State = 1; t.Full = t.Timer = t.Length / (cruise * GateRunPace) + GateRunGrace;
                            kit.Notice(L"THE GATE OPENS. FLY!", 2.2f); kit.Effect(light, {.5f, 1.f, .75f, 1}, 50, 7.f, .3f); kit.Shake(.2f);
                            Sound::Play("world/bell", .9f, 0); Sound::Play("combat/walls", .7f, 0);
                            for (int k = 0; k < GateGuards; ++k) wake(t.S + t.Length * (.3f + .14f * static_cast<float>(k)), 1);
                            Log("[JOURNEY] gate run begins: %.1f s for %.0f m.\n", t.Timer, t.Length);
                        }
                    }
                    else
                    {
                        mTrapNear = i;
                        t.Timer -= dt;
                        for (int k = 0; k < GateBars; ++k)
                        {   // bars of fire across the course
                            const Sample& bar = sample(t.S + t.Length * static_cast<float>(k + 1) / static_cast<float>(GateBars + 1));
                            const XMFLOAT3 d = Sub(chest, bar.P);
                            if (std::abs(d.x * bar.Tx + d.z * bar.Tz) < 1.3f && std::abs(d.x * bar.Nx + d.z * bar.Nz) < bar.W + GateBarOut &&
                                std::abs(d.y - GateBarAt(t.Clock, k)) < 1.6f && kit.Hurt(world, combat, harm(GateBarDamage)))
                            { kit.Effect(chest, {1.f, .4f, .2f, 1}, 18, 4.f, .2f); kit.Shake(.14f); }
                        }
                        if (t.Side <= 0 && gateAlong > 0 && inArch)
                            WinTrap(t, TrapName[TrapGate], L"Through, before the fire came down. The gate stands open now.");
                        else if (t.Timer <= 0)
                        {
                            t.State = 0; t.Next = GateRetry;
                            kit.Notice(L"THE GATE IS SHUT", 2.f); kit.Shake(.25f); Sound::Play("combat/walls", 1, 0);
                            Log("[JOURNEY] gate run failed at %.0f m.\n", mS);
                        }
                    }
                }
                if (!t.Won && t.State == 0 && !mPilot && inArch && std::abs(gateAlong) < GateDoor)
                {   // the shut door: she is held at the side of it she came from
                    const float to = t.Side < 0 ? -GateDoor : GateDoor;
                    pl.Position.x += t.Ex * (to - gateAlong); pl.Position.z += t.Ez * (to - gateAlong);
                    gateAlong = to;
                }
                t.Side = gateAlong;
                continue;
            }

            if (t.Kind == TrapPress)
            {   // the link over it is one of her enemies while she is near
                if (!t.Won && t.Slot < 0 && away < 110 && live)
                    t.Slot = Spawn(LinkKind, at(0, 0, PressTall + PressLinkUp - 1.3f), false, 1 + StageHealthGrowth * static_cast<float>(sample(t.S).Stage));
                else if (t.Slot >= 0 && (away > 170 || t.Won)) { Release(t.Slot); t.Slot = -1; }
            }
            if (away > 170) { t.In = false; t.Entered = false; continue; }
            t.Clock += dt;
            const bool high = up > -8 && up < TrapHeight;
            const bool inside = std::abs(along) < half && std::abs(lateral) < t.W + TrapSide && high;
            if (!t.Won && live && mTrapNear < 0 && std::abs(along) < half + TrapWarn && std::abs(lateral) < t.W + TrapSide && high) mTrapNear = i;

            if (t.Kind == TrapPress && !t.Won)
            {   // the hammer goes on whether she is near or not
                const float phase = std::fmod(t.Clock, PressEvery);
                const bool down = phase >= PressWarn + PressFall, open = down && phase < PressWarn + PressFall + PressOpen;
                if (down && t.State == 0)
                {   // the blow
                    const XMFLOAT3 foot = at(0, 0, 1.f);
                    if (away < 45) { kit.Shake(.3f * (1 - away / 45)); Sound::Play("combat/blow", .9f, .05f); }
                    kit.RingEffect(at(0, 0, .05f), t.W + 4, {1.f, .5f, .15f, 1}, .5f);
                    if (live && std::abs(along) < PressDepth * .5f + .9f && std::abs(lateral) < t.W + 1 && up > -3 && up < PressTall - PressHead)
                        kit.Hurt(world, combat, harm(PressDamage));
                    if (live && away < 70)
                    {   // fire flies out along the ground and up into the air
                        const float rise[3] = {.05f, .7f, 1.22f}; const int orbs[3] = {12, 8, 4};
                        for (int ring = 0; ring < 3; ++ring)
                            for (int k = 0; k < orbs[ring]; ++k)
                            {
                                const float a = 2 * Pi * (static_cast<float>(k) + .5f * static_cast<float>(ring)) / static_cast<float>(orbs[ring]);
                                const float flat = std::cos(rise[ring]) * 9.f;
                                kit.SpawnOrb(foot, {std::sin(a) * flat, std::sin(rise[ring]) * 9.f, std::cos(a) * flat}, harm(PressOrbDamage), {1.f, .5f, .15f, 1}, 2.8f);
                            }
                    }
                }
                t.State = down ? 1 : 0;
                if (t.Slot >= 0 && t.Slot < static_cast<int>(mMonsters.size()) && mMonsters[t.Slot].Active && !mMonsters[t.Slot].Dying)
                {   // the link: it hangs over the frame; her blows bite only while it glows
                    auto& link = kit.Enemies()[t.Slot];
                    link.Pos = at(0, 0, PressTall + PressLinkUp); link.Yaw = std::atan2(t.Tx, t.Tz);
                    link.Weak = open ? 1.f : 1e-6f;
                    mMonsters[t.Slot].Stage = open ? 1 : 0;
                }
                continue;
            }
            if (t.Won || !live) { t.In = false; t.Entered = false; continue; }

            // through it: in at one end, out at the other
            if (inside && !t.In) { t.In = true; t.Side = along < 0 ? -1.f : 1.f; t.Entered = std::abs(along) > half - 8; }
            else if (!inside && t.In)
            {
                t.In = false;
                if (t.Entered && along * t.Side < 0 && std::abs(along) >= half && t.Kind != TrapSeal)
                {
                    WinTrap(t, TrapName[t.Kind], t.Kind == TrapWind ? L"The wind has no teeth for one who steers." :
                                                 t.Kind == TrapRunes ? L"The stones have thrown their last fire." : L"They did not hold you. Their light goes out.");
                    continue;
                }
            }

            switch (t.Kind)
            {
            case TrapWind:
            {
                const float cycle = WindCalm + WindBlow, now = std::fmod(t.Clock, cycle);
                const int gust = static_cast<int>(t.Clock / cycle);
                const float dir = gust % 2 == 0 ? 1.f : -1.f;
                if (t.In && gust + 1 != t.Count)
                {   // a new gust gathers: say which way it will throw her, as she faces
                    t.Count = gust + 1;
                    const float facing = std::sin(pl.Yaw) * t.Tx + std::cos(pl.Yaw) * t.Tz;
                    kit.Notice((dir > 0) == (facing >= 0) ? L"THE WIND TURNS: IT WILL THROW YOU RIGHT" : L"THE WIND TURNS: IT WILL THROW YOU LEFT", 1.6f);
                }
                if (t.In && now > WindCalm)
                {
                    const float push = cruise * WindPush * (mOnFoot ? .5f : 1.f) * Smooth(now, WindCalm, WindCalm + .3f) * dt * dir;
                    pl.Position.x += t.Nx * push; pl.Position.z += t.Nz * push;
                }
                // the teeth: a wall of ice wind along each edge, as high as the sky
                const float edge = t.W + WindEdge;
                const float across = (pl.Position.x - t.P.x) * t.Nx + (pl.Position.z - t.P.z) * t.Nz;
                if (std::abs(along) < half && high && std::abs(std::abs(across) - edge) < WindWall)
                {
                    const float to = (std::abs(across) < edge ? edge - WindWall : edge + WindWall) * (across < 0 ? -1.f : 1.f);
                    pl.Position.x += t.Nx * (to - across); pl.Position.z += t.Nz * (to - across);
                    if (kit.Hurt(world, combat, harm(WindDamage))) { kit.Effect(chest, {.6f, .85f, 1.f, 1}, 20, 4.f, .2f); kit.Shake(.16f); }
                }
                break;
            }
            case TrapRunes:
                if (!t.In) break;
                for (int k = 0; k < 3; ++k)
                {
                    t.Fire[k] -= dt;
                    if (t.Fire[k] > 0) continue;
                    t.Fire[k] = LauncherEvery;
                    const XMFLOAT3 from = Add(t.Post[k], {0, LauncherTall * .85f, 0});
                    const XMFLOAT3 mark = Add(chest, Mul(mPlayerVelocity, std::min(Len(Sub(chest, from)) / LauncherSpeed, 1.5f) * .8f));
                    const XMFLOAT3 aim = Norm(Sub(mark, from));
                    for (int v = -1; v <= 1; ++v)
                    {   // three in a narrow fan
                        const float turn = static_cast<float>(v) * .13f, c = std::cos(turn), s = std::sin(turn);
                        kit.SpawnOrb(from, Mul(XMFLOAT3{aim.x * c + aim.z * s, aim.y, aim.z * c - aim.x * s}, LauncherSpeed), harm(LauncherDamage), {1.f, .35f, .85f, 1}, 3.6f);
                    }
                    kit.Effect(from, {1.f, .4f, .9f, 1}, 14, 3.f, .2f); Sound::Play("creatures/attack", .5f, .2f);
                }
                break;
            case TrapWatch:
                t.Next = std::max(0.f, t.Next - dt);
                if (!inside) break;
                for (int k = 0; k < 2; ++k)
                {
                    const float angle = t.Fire[k] + t.Clock * WatchTurn * (k ? -1.f : 1.f);
                    const XMFLOAT3 dir{std::sin(angle), 0, std::cos(angle)}, d = Sub(p, t.Post[k]);
                    const float reach = d.x * dir.x + d.z * dir.z, off = std::abs(d.x * dir.z - d.z * dir.x);
                    if (reach < 2.5f || reach > WatchReach || off > WatchWidth) continue;
                    const XMFLOAT3 eye = Add(t.Post[k], {0, WatchTall * .82f, 0});
                    if (kit.Blocks(world, eye) || !kit.Hurt(world, combat, harm(WatchDamage))) continue;
                    kit.Effect(chest, t.Look ? XMFLOAT4{.75f, .45f, 1.f, 1} : XMFLOAT4{1.f, .7f, .25f, 1}, 22, 4.f, .22f); kit.Shake(.18f);
                    Sound::Play("world/bell", .5f, .1f);
                    if (t.Next <= 0)
                    {   // seen: what guards the place wakes
                        t.Next = WatchGuardEvery;
                        kit.Notice(L"THE WATCHER HAS SEEN YOU", 1.8f);
                        int roaming = 0;
                        for (const auto& m : mMonsters) if (m.Active && !m.Dying && !m.Encounter && m.Kind < ChestKind) ++roaming;
                        if (roaming < 6) wake(t.S, 2);
                    }
                }
                break;
            case TrapSeal:
                if (!t.In) { t.Next = .5f; break; }
                t.Next -= dt;
                if (t.Next > 0) break;
                {
                    t.Next = SealEvery * (.85f + .3f * Random());
                    const float angle = Random() * 2 * Pi, r = Random() * 1.6f;
                    Strike strike; strike.Trap = i; strike.T = SealWarn; strike.Drop = std::max(18.f, up + 30.f);
                    strike.P = {p.x + std::sin(angle) * r, 0, p.z + std::cos(angle) * r};
                    // it lands on the road's stones in the clearing, on the land beyond them
                    const Sample& under = mSamples[Nearest(strike.P.x, strike.P.z, mIndex, 40)];
                    const float beyond = std::abs((strike.P.x - under.P.x) * under.Nx + (strike.P.z - under.P.z) * under.Nz) - under.W;
                    strike.P.y = beyond > 0 ? GetNature().Height(strike.P.x, strike.P.z) : under.P.y;
                    mStrikes.push_back(strike);
                    kit.RingEffect({strike.P.x, strike.P.y + .05f, strike.P.z}, RockfallRadius + .6f, {1.f, .55f, .25f, 1}, SealWarn);
                    if (p.y - strike.P.y > 3) kit.RingEffect({strike.P.x, p.y + .2f, strike.P.z}, RockfallRadius + .6f, {1.f, .55f, .25f, 1}, SealWarn);   // and at her own height
                }
                break;
            default: break;
            }
        }
    }

    float Journey::TopAt(float x, float z) const
    {
        float best = -1.0e9f;
        for (const auto& b : mBuildings)
        {
            const Model& m = mCityModels[b.Model];
            if (m.Top.empty()) continue;
            const float scale = b.Height / (std::max)(m.Max.y - m.Min.y, 1e-4f);
            const float wx = x - b.P.x, wz = z - b.P.z, ex = (m.Max.x - m.Min.x) * .5f, ez = (m.Max.z - m.Min.z) * .5f;
            if (wx * wx + wz * wz > (ex * ex + ez * ez) * scale * scale) continue;
            // world to model: undo the placement of Place() (translation, turn about Y, scale, centring)
            const float c = std::cos(b.Yaw), sn = std::sin(b.Yaw);
            const float lx = (wx * c - wz * sn) / scale + ex, lz = (wx * sn + wz * c) / scale + ez;
            const int gx = static_cast<int>(std::floor(lx / (2 * ex) * RoofGrid)), gz = static_cast<int>(std::floor(lz / (2 * ez) * RoofGrid));
            if (gx < 0 || gz < 0 || gx >= RoofGrid || gz >= RoofGrid) continue;
            const float top = m.Top[static_cast<size_t>(gz) * RoofGrid + gx];
            if (top > -1.0e8f) best = (std::max)(best, b.P.y + (top - m.Min.y) * scale);
        }
        return best;
    }

    void Journey::AddObstacle(float x, float z, float radius, bool house)
    {
        const long long key = (static_cast<long long>(std::floor(x / 16.f)) << 32) ^ (static_cast<long long>(std::floor(z / 16.f)) & 0xFFFFFFFFll);
        mObstacleGrid[key].push_back(static_cast<int>(mObstacles.size()));
        mObstacles.push_back({x, z, radius, house});
    }

    // The way. The whole land is hers to walk, so the game says where the road is whenever she is off it, and
    // where the fight is that she went past: a mark on a small compass at the top of the screen with the
    // distance, and a trail of lights on the ground from her feet toward it (Draw).
    void Journey::UpdateWay(const WorldState& world, float realDt)
    {
        bool show = false;
        const XMFLOAT3 p = world.MainPlayer.Position;
        if (!mFighting && !mCompleted && !mSamples.empty())
        {
            const int last = static_cast<int>(mSamples.size()) - 1;
            int goal = last, slack = 0;
            if (mArenasCleared < static_cast<int>(mArenas.size()))
            {
                const Arena& a = mArenas[mArenasCleared];
                goal = std::clamp(static_cast<int>(a.S / mStep), 0, last); slack = static_cast<int>(a.R / mStep) + 2;
            }
            const float beyond = std::abs(mLateral) - mSamples[mIndex].W;
            const bool off = beyond > WayOffRoad;
            mWayBack = mIndex > goal + slack;
            show = off || mWayBack;
            if (show)
            {
                const int reach = static_cast<int>(WayStep / mStep);
                const int to = std::clamp(mIndex + std::clamp(goal - mIndex, -reach, reach), 0, last);
                mWayTarget = mSamples[to].P;
                mWayDistance = off ? LenXZ(Sub(mWayTarget, p)) : static_cast<float>(mIndex - goal) * mStep;
            }
        }
        mWayShow = std::clamp(mWayShow + (show ? 1.f : -1.f) * realDt / WayFadeSeconds, 0.f, 1.f);
    }

    void Journey::Leash(WorldState& world)
    {
        auto& p = world.MainPlayer;
        const float x = p.Position.x, z = p.Position.z;
        mLateral = 0;
        GameSession().SupportY = -1.0e9f;   // set again below when a building's top is under her
        const bool eagleDown = mFinale == Finale::Chains || mFinale == Finale::Freed || mFinale == Finale::Done;
        if (z > LedgeWalkFrontZ - .5f && z < LedgeWalkBackZ + 1 && std::abs(x) < LedgeWalkHalfWidth + 1 && eagleDown)
        { mIndex = static_cast<int>(mSamples.size()) - 1; mS = mIndex * mStep; mStage = 11; return; }

        mIndex = Nearest(x, z, mIndex, 90);
        {
            const float dx = mSamples[mIndex].P.x - x, dz = mSamples[mIndex].P.z - z;
            if (dx * dx + dz * dz > 90.f * 90.f) mIndex = Nearest(x, z, -1, 0);
        }
        mS = mIndex * mStep;
        mStage = mSamples[mIndex].Stage;

        float minS = 0, maxS = static_cast<float>(mSamples.size() - 1) * mStep;
        if (!eagleDown) maxS -= 1.0f;
        if (mArenasCleared < static_cast<int>(mArenas.size()))
        {
            const Arena& a = mArenas[mArenasCleared];
            if (a.Kind != 2) maxS = std::min(maxS, CageEnd(a, 1));
            if (mFighting) minS = CageEnd(a, -1);
        }
        // where she is along the road to the centimetre (mS is rounded to a sample, 2 m apart)
        const float exact = mS + (x - mSamples[mIndex].P.x) * mSamples[mIndex].Tx + (z - mSamples[mIndex].P.z) * mSamples[mIndex].Tz;
        float past = exact > maxS ? exact - maxS : exact < minS ? exact - minS : 0.f;
        if (!mFighting)
        {   // Outside a fight the wall of the next arena stands across the road only. On the open land she walks
            // round it, and once she is past it, it does not pull her back.
            const float side = (x - mSamples[mIndex].P.x) * mSamples[mIndex].Nx + (z - mSamples[mIndex].P.z) * mSamples[mIndex].Nz;
            const bool atWall = past > 0 && past <= 6.f && std::abs(side) <= mSamples[mIndex].W + WallReach && !mPastWall;
            if (past > 0 && !atWall) mPastWall = true;
            else if (past <= 0) mPastWall = false;
            if (!atWall) past = 0;
        }
        else mPastWall = false;
        int index = mIndex; bool fix = false;
        if (std::abs(past) > 6.f)
        {   // far outside (a respawn, a checkpoint): put her back on the road
            index = past > 0 ? static_cast<int>(maxS / mStep) : static_cast<int>(minS / mStep) + 1; fix = true;
        }
        else if (past != 0)
        {   // at a wall: she is held exactly at it, so she and the camera do not jump
            p.Position.x -= mSamples[mIndex].Tx * past; p.Position.z -= mSamples[mIndex].Tz * past;
        }
        const Sample& s = mSamples[index];
        const float lateral = (p.Position.x - mSamples[mIndex].P.x) * mSamples[mIndex].Nx + (p.Position.z - mSamples[mIndex].P.z) * mSamples[mIndex].Nz;
        mLateral = lateral;
        if (!fix)
        {   // the edge of where she may go: she slides along it (the collision is wider, so the engine never stops her dead)
            const Sample& here = mSamples[mIndex];
            const float limit = here.W - .5f;
            if (mFighting && std::abs(lateral) > limit)   // a fight holds her in its clearing; otherwise the land is hers
            {
                const float over = lateral - std::clamp(lateral, -limit, limit);
                p.Position.x -= here.Nx * over; p.Position.z -= here.Nz * over;
                mLateral = lateral - over;
            }
            // A building is hers to stand on: its top surface under her feet carries her (the engine's SupportY),
            // and its wall stops her only when that surface is over her head, or when she is on the ground beside it.
            const float top = TopAt(p.Position.x, p.Position.z);
            const bool onTop = top > -1.0e8f && p.Position.y >= top - RoofStep;
            const bool underTop = top > -1.0e8f && !onTop;
            const bool low = p.Position.y < GetNature().Height(p.Position.x, p.Position.z) + 1.f;
            // Nothing of hers is under the land. The walkable sheet lies level with the road in its corridor and with the
            // land beyond; where the land is lower the sheet has a rim, the engine does not count so steep a face as ground,
            // and coming in from the low side (or down onto a cliff face) she got under the sheet, where there is no ground
            // at all: she fell for ever. She is lifted back instead.
            if (const float land = std::min(GetNature().Height(p.Position.x, p.Position.z), here.P.y); !p.IsGrounded && p.Position.y < land - UnderLand)
            {
                Log("[JOURNEY] under the land at %.0f m (%.1f %.1f %.1f, land %.1f, lateral %.1f; grounded %d, falling %.1f, ground %.1f, flight %d): lifted back.\n", mS, p.Position.x, p.Position.y, p.Position.z, land, lateral,
                    p.IsGrounded ? 1 : 0, p.VerticalVelocity, p.GroundY, p.TraversalMode == DoorwaysPlayerTraversalMode::Flight ? 1 : 0);
                p.Position.y = std::max(GetNature().Height(p.Position.x, p.Position.z), std::abs(lateral) <= here.W + CorridorRim ? here.P.y : -1.0e9f) + .5f;
                p.GroundY = p.Position.y; p.VerticalVelocity = 0;
            }
            GameSession().SupportY = onTop ? top : -1.0e9f;
            // off the road she walks round trees, boulders, towers and the piers of the gates
            const int gx = static_cast<int>(std::floor(p.Position.x / 16.f)), gz = static_cast<int>(std::floor(p.Position.z / 16.f));
            for (int cz = gz - 1; cz <= gz + 1; ++cz)
                for (int cx = gx - 1; cx <= gx + 1; ++cx)
                {
                    const auto cell = mObstacleGrid.find((static_cast<long long>(cx) << 32) ^ (static_cast<long long>(cz) & 0xFFFFFFFFll));
                    if (cell == mObstacleGrid.end()) continue;
                    for (const int i : cell->second)
                    {
                        const Obstacle& o = mObstacles[i];
                        if (o.House && !underTop && !(low && !onTop)) continue;   // over it, or on it
                        const float keep = o.R + RoamBody, dx = p.Position.x - o.X, dz = p.Position.z - o.Z, d2 = dx * dx + dz * dz;
                        if (d2 >= keep * keep || d2 < 1e-6f) continue;
                        const float d = std::sqrt(d2);
                        p.Position.x = o.X + dx / d * keep; p.Position.z = o.Z + dz / d * keep;
                    }
                }
            if (std::abs(mLateral) > here.W) GetNature().PushFromTrees(p.Position.x, p.Position.z, RoamBody);
            return;
        }
        const float keep = std::clamp(lateral, -(s.W - .5f), s.W - .5f);
        p.Position = {s.P.x + s.Nx * keep, s.P.y, s.P.z + s.Nz * keep};
        p.GroundY = s.P.y; p.VerticalVelocity = 0;
        mIndex = index; mS = index * mStep;
    }

    // ================================================================ monsters
    int Journey::Spawn(int kind, XMFLOAT3 at, bool encounter, float healthScale)
    {
        auto& enemies = GetNyxaraKit().Enemies();
        int slot = -1;
        for (int i = 0; i < static_cast<int>(mMonsters.size()); ++i)
            if (!mMonsters[i].Active) { slot = i; break; }
        if (slot < 0)
        {
            if (static_cast<int>(mMonsters.size()) >= NyxaraKit::MaxEnemies) return -1;
            mMonsters.emplace_back(); enemies.emplace_back();
            slot = static_cast<int>(mMonsters.size()) - 1;
        }
        const KindDef& def = Kinds[kind];
        Monster m;
        m.Kind = kind; m.Active = true; m.Encounter = encounter;
        m.Cooldown = .8f + Random(); m.Shoot = 1.5f + 2 * Random(); m.Special = def.Boss ? 5.f : 3.f + 4 * Random();
        m.Phase = Random() * 6; m.Strafe = Random() < .5f ? -1.f : 1.f; m.Hover = def.Hover;
        m.Index = Nearest(at.x, at.z, -1, 0);
        m.Ground = at.y;
        if (kind == Eagle) { m.Perch = 1; m.FlyY = at.y; m.Way = m.Strafe; }   // (it sits on its court until roused: UpdateEagle)
        mMonsters[slot] = m;
        NyxaraKit::Wraith w;
        w.Alive = true; w.MaxHealth = w.Health = std::max(1, static_cast<int>(static_cast<float>(def.Health) * healthScale));
        w.Radius = def.Radius; w.PushScale = def.PushScale;
        w.Pos = {at.x, at.y + 1.3f, at.z}; w.Anchor = w.Pos; w.Fade = 1;
        w.Height = def.Height;   // its build, for her throw and her thrown swords
        if (kind < static_cast<int>(mModels.size()) && mModels[kind].Mesh.Submeshes.size())
        {
            const auto& model = mModels[kind];
            w.Neck = NeckLocal(model.Min, model.Max, model.Rig, def.Height);
            w.Knee = KneeHeight(model.Min, model.Max, model.Rig, def.Height);
            w.Depth = (model.Max.z - model.Min.z) * def.Height / std::max(model.Max.y - model.Min.y, 1e-4f);
            w.Width = ShoulderWidth(model.Min, model.Max, model.Rig, def.Height, def.Radius);
        }
        else { w.Neck = {0, def.Height * .85f, 0}; w.Knee = def.Height * .28f; w.Depth = def.Radius * 1.5f; w.Width = def.Radius; }
        // her finishing kills: every creature, its bosses too (owner, 2026-11-20: "make sure all 12 monsters are able to be
        // killed with finishings"; not chests, the chained press or its links)
        w.Finishable = kind < ChestKind;
        enemies[slot] = w;
        if (kind != ChestKind && kind != ChainKind && kind != LinkKind && !mMountain)   // (on the mountain they were there all along)
        {
            GetNyxaraKit().Effect(w.Pos, def.Color, def.Boss ? 60 : 18, def.Boss ? 7.f : 3.f, .3f);
            GetNyxaraKit().RingEffect({at.x, at.y + .05f, at.z}, def.Radius * 3 + 1, def.Color, .7f);
        }
        return slot;
    }

    bool Journey::InitializeCreatureStations(Renderer& renderer, std::string& error)
    {
        mCreatureStations=true;
        // One flat sample supplies the campaign AI's stage/ground queries;
        // no road, save, city, encounter or progression initialization runs.
        mSamples={Sample{}};mSamples[0].W=100;mStep=100;
        mArenas.clear();mCities.clear();mFighting=false;mArenasCleared=0;
        mModels.resize(KindCount);
        for(int kind=0;kind<=Eagle;++kind)
        {
            if(!LoadModel(renderer,Kinds[kind].Model,mModels[kind],error))return false;
            if(!mModels[kind].Rig.Load(ResolveDoorwaysRuntimePath("assets/Compiled")/(std::string(Kinds[kind].Model)+".rig"),error))return false;
            mModels[kind].Rig.Sole=mModels[kind].Min.y;
        }
        {   // CAUCASIAN_EAGLE_LAB_CREATURE_MOVES: the moves every station creature shows, one after another, over and over,
            // harmlessly (2026-11-20; names: MoveNames, and shot, dodge, dodgeback, and on the spot walk, run, strafe, back)
            char asked[512]={};mShowMoves.clear();
            if(GetEnvironmentVariableA("CAUCASIAN_EAGLE_LAB_CREATURE_MOVES",asked,sizeof(asked))>0)
            {
                std::stringstream list(asked);std::string word;
                while(std::getline(list,word,','))
                {
                    int code=-1;
                    for(int k=1;k<MoveCount;++k)if(word==MoveNames[k])code=k;
                    if(word=="shot")code=ShowShot;else if(word=="dodge")code=ShowDodge;else if(word=="dodgeback")code=ShowDodgeBack;
                    else if(word=="walk")code=ShowWalk;else if(word=="run")code=ShowRun;
                    else if(word=="strafe")code=ShowStrafe;else if(word=="back")code=ShowBack;
                    if(code>=0)mShowMoves.push_back(code);
                }
            }
            mShowHarmless=!mShowMoves.empty();
        }
        ResetCreatureStations();return true;
    }

    void Journey::ResetCreatureStations()
    {
        if(!mCreatureStations)return;
        auto& kit=GetNyxaraKit();kit.SetExternalEnemies(true);kit.SetTrainingMode(true);
        auto& enemies=kit.Enemies();enemies.clear();mMonsters.clear();
        Monster dummy;dummy.Kind=ChestKind;dummy.Active=true;dummy.Spawn=1;mMonsters.push_back(dummy);
        NyxaraKit::Wraith target;target.Pos={0,1.3f,2.4f};target.Anchor=target.Pos;target.Health=target.MaxHealth=1000;target.PushScale=0;enemies.push_back(target);
        for(int kind=0,n=0;kind<=Eagle;++kind)
        {
            if(kind==Giant)continue;   // (the Eagle's Ascent's Giant is the Uaig's body, larger: the arena keeps its twelve)
            const float x=-30.f+20.f*static_cast<float>(n%4);
            const float z=20.f*static_cast<float>(n/4);
            ++n;
            const int slot=Spawn(kind,{x,0,z},false,Kinds[kind].Boss?1.f:MonsterHealthScale);
            if(slot>=0){enemies[slot].PushScale=0;mMonsters[slot].Spawn=1;}
        }
    }

    // A station creature that dies lies where it fell while her kill of it lasts (the kit's Linger, less the while the
    // game lets a body lie after it: Wraith::LiesAfter), sinks away over StationDeathSeconds and stands in its place
    // again StationBackSeconds after her kill of it was over, or after it died where there was none (the owner,
    // 2026-11-20: "let monsters die and respawn after 1 sec in character-lab, i want to test finishers"; it lay as long
    // as in the game and was gone 5 s more).
    constexpr float StationDeathSeconds=.55f, StationBackSeconds=1.f, StationAwaySeconds=StationBackSeconds-StationDeathSeconds;

    void Journey::UpdateCreatureStations(WorldState& world, CombatSystem& combat, float dt, bool attacks)
    {
        if(!mCreatureStations)return;
        mTime+=dt;
        {   // A station creature dies in its place and stands there again (StationBackSeconds). Its death is kept away
            // from OnDeath: that pays gold, drops charms and writes the journey's save, none of which a test fixture may do.
            auto& all=GetNyxaraKit().Enemies();
            for(size_t i=0;i<mMonsters.size();++i)
            {
                auto& e=all[i];auto& m=mMonsters[i];
                e.Flash=std::max(0.f,e.Flash-dt);
                if(i==0){e.Health=e.MaxHealth;e.Alive=true;continue;}   // the training dummy only flinches (her blows may take health)
                if(m.Dying)
                {
                    if(!attacks)m.Death-=dt;                 // (UpdateMonsters counts it down otherwise)
                    if(m.Death<=dt+1e-3f)
                    {   // before UpdateMonsters would give the slot away
                        Monster fresh;fresh.Kind=m.Kind;fresh.Active=true;fresh.Index=m.Index;fresh.Hover=m.Hover;fresh.Strafe=m.Strafe;
                        fresh.Cooldown=1.2f;fresh.Phase=m.Phase;m=fresh;
                        e.Health=e.MaxHealth;e.Alive=true;e.Flash=0;e.Fade=1;e.Doom=0;e.Linger=0;
                    }
                }
                else if(m.Active && (!e.Alive || e.Health<=0))
                {   // (finished by her, it lies where it fell until her kill of it is over: its Linger, less LiesAfter)
                    e.Alive=false;e.Health=0;m.Dying=true;
                    m.Death=std::max(0.f,std::clamp(e.Linger,0.f,6.f)-NyxaraKit::Wraith::LiesAfter)+StationBackSeconds;m.Windup=-1;m.Lunge=0;m.Slam=0;
                    m.Rush=0;m.Emit=0;m.Evade=0;m.EvadeIn=-1;m.Leap=0;
                }
            }
        }
        for(size_t i=0;i<mMonsters.size() && i<mStationDown.size();++i)
            if(mStationDown[i]>0)
            {   // thrown: whatever it was doing is over, and it does nothing until it is up again
                auto& m=mMonsters[i];m.Windup=-1;m.Lunge=0;m.Slam=0;
                m.Cooldown=std::max(m.Cooldown,.8f);m.Shoot=std::max(m.Shoot,.8f);m.Special=std::max(m.Special,.8f);
            }
        for(size_t i=0;i<mMonsters.size() && i<mStationHeld.size();++i)
            if(mStationHeld[i].Hold>0)
            {   // held by the neck: the same
                auto& m=mMonsters[i];m.Windup=-1;m.Lunge=0;m.Slam=0;
                m.Cooldown=std::max(m.Cooldown,.8f);m.Shoot=std::max(m.Shoot,.8f);m.Special=std::max(m.Special,.8f);
            }
        if(!mShowMoves.empty())
        {   // the lab's show: the station creature she stands before shows the moves asked, one after another, and
            // nothing else; the rest stand by
            const XMFLOAT3 her=world.MainPlayer.Position;
            auto& all=GetNyxaraKit().Enemies();
            size_t shown=0;float nearest=1e9f;
            for(size_t i=1;i<mMonsters.size() && i<all.size();++i)
            {
                if(!mMonsters[i].Active || mMonsters[i].Kind>=ChestKind)continue;
                const float d=LenXZ(Sub(all[i].Anchor,her))-all[i].Radius;
                if(d<nearest){nearest=d;shown=i;}
            }
            for(size_t i=1;i<mMonsters.size() && i<all.size();++i)
            {
                auto& m=mMonsters[i];const auto& e=all[i];
                if(!m.Active || m.Dying || e.Doom>0 || m.Kind>=ChestKind)continue;
                m.Cooldown=m.Shoot=m.Special=m.SlamWait=m.LeapWait=5.f;m.FarWait[0]=m.FarWait[1]=5.f;   // (only what it is asked)
                if(i!=shown)continue;
                if(m.ShowGo>0){m.ShowGo-=dt;continue;}
                if(m.Windup>=0 || m.Rush>0 || m.Leap>0 || m.Emit>0 || m.Evade>0 || m.Lunge>0 || m.Slam>0)continue;
                if(LenXZ(m.Show)>.05f)continue;   // (back in its place first)
                if((m.ShowWait-=dt)>0)continue;
                const int code=mShowMoves[static_cast<size_t>(m.ShowAt++)%mShowMoves.size()];
                m.ShowWait=1.1f;
                const XMFLOAT3 to{her.x-e.Pos.x,0,her.z-e.Pos.z};
                if(code==ShowDodge)BeginEvade(static_cast<int>(i),to,m.ShowAt%2?2:3);
                else if(code==ShowDodgeBack)BeginEvade(static_cast<int>(i),to,1);
                else if(code==ShowWalk || code==ShowRun || code==ShowStrafe || code==ShowBack)
                {   // on the spot: ahead, faster, to a side (each time the other), back
                    m.ShowHow=code;m.ShowGo=2.5f;
                    m.ShowSide=code==ShowStrafe?(m.ShowAt%2?Pi*.5f:-Pi*.5f):code==ShowBack?Pi:0.f;
                }
                else if(code==ShowShot){m.Look=Looks(Styles[m.Kind].Shot);m.Mirror=false;m.Strikes(.3f);m.Move=MoveNone;}
                else if(code>MoveNone && code<MoveCount)
                {   // a blow as its kind gives it (its look), or a move from afar
                    m.Look=Moves[code].Look>=0?Moves[code].Look:Looks(m.Kind>=Gveleshapi && m.Kind!=DeviLord && m.Kind!=Giant?Styles[m.Kind].Shot:Pose::Swing);
                    for(const auto& b:Styles[m.Kind].Blows)if(b.Move==code && b.Weight>0)m.Look=Looks(b.Look);
                    m.Mirror=m.Kind==Kudiani;
                    BeginMove(static_cast<int>(i),code,world);
                }
            }
        }
        if(attacks)UpdateMonsters(world,combat,dt);
        else for(auto& m:mMonsters){m.Phase+=dt;m.Lunge=std::max(0.f,m.Lunge-dt);}
        // Also catches boss dives/teleports and any kit knockback/launch.
        auto& enemies=GetNyxaraKit().Enemies();
        for(size_t i=0;i<mMonsters.size();++i)
        {
            auto& e=enemies[i];auto& m=mMonsters[i];
            e.Pos=e.Anchor;e.Push={};e.Lift=e.LiftVel=0;e.PushScale=0;
            m.Ground=0;if(m.Leap<=0)m.Air=0;
            // (on the spot, walking or running for the lab's show; walking back to its place after a move)
            if(m.ShowGo>0 && i>0)
            {
                m.Moving=Kinds[m.Kind].Speed*MonsterSpeedScale*(m.ShowHow==ShowRun?1.4f:.55f);
                m.Heading+=std::remainder(m.ShowSide-m.Heading,2*Pi)*std::min(1.f,dt*8);
            }
            else if(m.Rush>0)m.Moving=m.RushSpeed;
            else if(!attacks)m.Moving=0;   // (else as UpdateMonsters left it: walking back to its place, or standing)
        }
    }

    void Journey::HoldCreatureStation(int index, const XMFLOAT3& neck, const XMFLOAT3& feet, float hold)
    {
        if(!mCreatureStations || index<0 || index>=static_cast<int>(mMonsters.size()))return;
        if(mStationHeld.size()<mMonsters.size())mStationHeld.resize(mMonsters.size());
        mStationHeld[index]={std::clamp(hold,0.f,1.f),neck,feet};
    }

    void Journey::LayCreatureStation(int index, float down)
    {
        if(!mCreatureStations || index<0 || index>=static_cast<int>(mMonsters.size()))return;
        if(mStationDown.size()<mMonsters.size())mStationDown.resize(mMonsters.size(),0.f);
        mStationDown[index]=std::clamp(down,0.f,1.f);
    }

    int Journey::StrikeCreatureStations(const XMFLOAT3& from, float yaw, float reach, float arcDegrees, int damage)
    {
        if(!mCreatureStations)return 0;
        auto& enemies=GetNyxaraKit().Enemies();int hits=0;
        const float limit=std::cos(XMConvertToRadians(arcDegrees));
        for(size_t i=0;i<mMonsters.size();++i)
        {
            auto& e=enemies[i];auto& m=mMonsters[i];
            if(!m.Active || m.Dying || !e.Alive)continue;
            const float dx=e.Anchor.x-from.x,dz=e.Anchor.z-from.z,d=std::sqrt(dx*dx+dz*dz);
            if(d>reach+e.Radius)continue;
            if(from.y>(i==0?1.8f:Kinds[m.Kind].Height)+.5f)continue;   // from over its head (she flies): out of reach
            if(d>e.Radius+.3f && (dx*std::sin(yaw)+dz*std::cos(yaw))/d<limit)continue;   // (inside it, every side counts)
            e.Flash=.16f;++hits;
            if(i==0)continue;                              // the training dummy
            e.Health=std::max(0,e.Health-damage);if(e.Health<=0)e.Alive=false;
        }
        return hits;
    }

    std::vector<Journey::CreatureStation> Journey::CreatureStations() const
    {
        std::vector<CreatureStation> result;
        if(!mCreatureStations)return result;
        const auto& enemies=GetNyxaraKit().Enemies();
        for(size_t i=0;i<mMonsters.size();++i)
        {
            const auto& m=mMonsters[i];const auto& e=enemies[i];const auto& def=Kinds[m.Kind];
            CreatureStation station;station.Name=i==0?L"TRAINING DUMMY":def.Name;
            station.Anchor={e.Anchor.x,0,e.Anchor.z};station.Height=i==0?1.8f:def.Height;station.Radius=e.Radius;
            station.Health=e.Health;station.MaximumHealth=e.MaxHealth;station.Shots=m.Shots;
            station.Windup=m.Windup>=0?1-m.Windup/std::max(m.WindupFull,.01f):m.Slam>0?1-m.Slam/SlamSeconds:0;
            station.Strike=std::min(1.f,m.Lunge/std::max(m.LungeFull,.05f));
            if(i>0 && m.Kind<ChestKind)
            {   // what it is doing, for the lab's films
                const Look look=LookOf(static_cast<int>(i));
                const char* part=m.Dying?"dying":m.Evade>0?"dodge":m.Rush>0?"rush":m.Leap>0?"leap":m.Emit>0?"spray":m.Stage>=100?"dive":
                                 m.Windup>=0?"windup":m.Slam>0?"slam":m.Lunge>0?"strike":m.ShowGo>0?"going":m.Moving>.1f?"return":"";
                // (its move while it is under way; a dodge, a walk on the spot, as such)
                const bool moving=m.Windup>=0 || m.Slam>0 || m.Lunge>0 || m.Rush>0 || m.Leap>0 || m.Emit>0 || m.Stage>=100;
                const char* shown=m.ShowHow==ShowRun?"run":m.ShowHow==ShowStrafe?"strafe":m.ShowHow==ShowBack?"back":"walk";
                const char* name=m.Evade>0?(m.EvadeSide==0?"dodgeback":"dodge"):m.ShowGo>0?shown:
                                 !moving?"idle":m.Move>MoveNone && m.Move<MoveCount?MoveNames[m.Move]:   // (a shot, a throw, a giant's slam: no move)
                                 m.Slam>0 || m.Struck==Looks(Pose::Slam) || m.Struck==Looks(Pose::Pound)?"slam":
                                 m.Struck==Looks(Pose::Throw)?"throw":"shot";
                char doing[96];
                std::snprintf(doing,sizeof doing,"%s %s w%.2f a%.2f s%.2f e%.2f",name,part,
                              look.Pose.Windup,look.Pose.Action,look.Pose.Strike,look.Pose.Evade);
                station.Doing=doing;
            }
            {
                const auto& model=mModels[m.Kind];const XMFLOAT3 local=NeckLocal(model.Min,model.Max,model.Rig,def.Height);
                XMFLOAT3 turned;XMStoreFloat3(&turned,XMVector3TransformNormal(XMLoadFloat3(&local),XMMatrixRotationY(e.Yaw)));
                station.Neck={e.Anchor.x+turned.x,turned.y,e.Anchor.z+turned.z};
            }
            result.push_back(station);
        }
        return result;
    }

    bool Journey::CreatureStationAnchorsValid() const
    {
        if(!mCreatureStations)return false;
        const auto& enemies=GetNyxaraKit().Enemies();
        if(enemies.size()!=mMonsters.size() || enemies.size()!=static_cast<size_t>(Eagle+1))return false;   // the dummy and every kind to the Eagle but the Giant
        for(const auto& e:enemies)
            if(Len(Sub(e.Pos,e.Anchor))>1e-6f || e.Lift!=0 || e.LiftVel!=0 || Len(e.Push)>0 || !e.Alive || e.Health!=e.MaxHealth)return false;
        return true;
    }

    void Journey::DrawCreatureStations(Renderer& renderer, const WorldState& world, const XMMATRIX& viewProjection)
    {
        if(!mCreatureStations)return;
        const auto& enemies=GetNyxaraKit().Enemies();
        // Her flair (the Character Lab asks for it; the game never): its own light is on what she strikes, and a body
        // white for a sixth of a second hides it. So with it a struck body is white for its first moment only, and less.
        const bool flair=GetNyxaraKit().FlairLit();   // (plain, as she set out: no light of hers on it, and it flashes white as ever)
        const auto struckNow=[flair](float flash){return flash>(flair?.115f:0.f);};
        for(size_t i=0;i<mMonsters.size();++i)
        {
            const auto& m=mMonsters[i];const auto& e=enemies[i];
            const auto& def=Kinds[m.Kind];const XMFLOAT3 feet{e.Anchor.x,0,e.Anchor.z};
            const float radius=i==0?1.2f:def.Radius+1;
            const Material marker=Surface(renderer.mWhiteTextureView.Get(),{.18f,.42f,.5f,1},.12f);
            for(float side:{-1.f,1.f})
            {
                renderer.DrawBox(XMMatrixScaling(radius*2,.012f,.05f)*XMMatrixTranslation(feet.x,.009f,feet.z+side*radius),viewProjection,marker);
                renderer.DrawBox(XMMatrixScaling(.05f,.012f,radius*2)*XMMatrixTranslation(feet.x+side*radius,.009f,feet.z),viewProjection,marker);
            }
            if(i==0)
            {renderer.DrawBox(XMMatrixScaling(.8f,1.8f,.8f)*XMMatrixTranslation(0,.9f,2.4f),viewProjection,Surface(renderer.mWhiteTextureView.Get(),struckNow(e.Flash)?(flair?XMFLOAT4{1.1f,.7f,.45f,1}:XMFLOAT4{2,1,1,1}):XMFLOAT4{.55f,.35f,.18f,1},.05f));continue;}
            if(m.Dying && m.Death<StationAwaySeconds)continue;        // dead and gone until it stands here again
            if(!m.Dying && e.Doom<=0)
            {   // its health, over its head, turned to the camera (as in the campaign's Draw)
                const float ratio=static_cast<float>(e.Health)/static_cast<float>(std::max(1,e.MaxHealth));
                const float top=def.Height+.35f,width=std::min(2.4f,.9f+def.Radius);
                const XMFLOAT3 bar{feet.x+m.Show.x,0,feet.z+m.Show.z};   // (over where its moves have carried it)
                const XMMATRIX face=XMMatrixRotationY(std::atan2(world.MainCamera.Position.x-bar.x,world.MainCamera.Position.z-bar.z));
                renderer.DrawBox(XMMatrixScaling(width,.09f,.03f)*face*XMMatrixTranslation(bar.x,top,bar.z),viewProjection,Surface(renderer.mWhiteTextureView.Get(),{.03f,.03f,.04f,1},0));
                if(ratio>0)
                    renderer.DrawBox(XMMatrixScaling(width*.96f*ratio,.06f,.04f)*XMMatrixTranslation(-width*.48f*(1-ratio),0,0)*face*XMMatrixTranslation(bar.x,top,bar.z),viewProjection,
                                     Surface(renderer.mWhiteTextureView.Get(),ratio<.2f?XMFLOAT4{1.f,.15f,.1f,1}:XMFLOAT4{def.Color.x,def.Color.y,def.Color.z,1},.9f));
            }
            const auto& model=mModels[m.Kind];const bool rigged=model.Rig.Kind!=CreatureRig::Type::None;
            // Same combat pose parameters as campaign Draw (LookOf): no root lunge/hover translation, but where its moves
            // carried it from its place (Show) and a leap's height.
            const Look look=LookOf(static_cast<int>(i));
            if(look.Hidden && !m.Dying)continue;   // (a Kaji in the middle of its step through fire)
            float pitch=m.Windup>=0?-.32f*std::sin(look.Pose.Windup*Pi*.5f):m.Lunge>0?.45f*look.Pose.Strike:0;
            if(rigged)pitch*=.25f;
            pitch+=look.Pitch;
            if(i<mStationDown.size() && mStationDown[i]>0)pitch=pitch*(1-mStationDown[i])+1.5f*mStationDown[i];   // thrown: over its feet onto its face
            // dying, in its last StationDeathSeconds it sinks away (before that it lies where it fell); on its knees,
            // doomed, it is let down onto them (NyxaraKit::Wraith::KneelDrop)
            const float sink=m.Dying?(1-std::clamp((m.Death-StationAwaySeconds)/StationDeathSeconds,0.f,1.f))*def.Height*.3f:0.f;
            const XMFLOAT3 standing{feet.x+m.Show.x,feet.y+m.Air+look.Lift-sink-NyxaraKit::Wraith::KneelDrop(e.Knee,e.Kneel),feet.z+m.Show.z};
            auto place=Place(model.Min,model.Max,def.Height,e.Yaw+look.Yaw,standing,pitch,look.Roll);
            const float held=i<mStationHeld.size()?mStationHeld[i].Hold:0;
            if(e.Hold>0)
            {   // the kit holds it (as the campaign's Draw has it): pushed over by V, or fallen
                const XMFLOAT3 neck{e.HeldNeck.x,e.HeldNeck.y-sink,e.HeldNeck.z},low{e.HeldFeet.x,e.HeldFeet.y-sink,e.HeldFeet.z};
                place=HeldPlace(model.Min,model.Max,model.Rig,def.Height,e.Yaw,feet,e.Hold,neck,low);
            }
            else if(held>0)
            {   // held by the neck (HeldPlace)
                const auto& hold=mStationHeld[i];
                place=HeldPlace(model.Min,model.Max,model.Rig,def.Height,e.Yaw,feet,held,hold.Neck,hold.Feet);
            }
            const bool white=struckNow(e.Flash);
            const Material skin=Surface(model.Texture.Get(),white?(flair?XMFLOAT4{1.8f,1.8f,1.8f,1}:XMFLOAT4{3,3,3,1}):XMFLOAT4{MonsterTint,MonsterTint,MonsterTint,1},white?(flair?.5f:1.f):MonsterEmission,false,model.Normal.Get());
            if(rigged)
            {
                CreaturePose pose=look.Pose;
                if(held>0 || e.Hold>0){pose.Walk=0;pose.Windup=0;pose.Strike=0;pose.Action=0;pose.Ready=0;pose.Evade=0;pose.Death=e.Limp>=0?e.Limp:.8f*std::max(held,e.Hold);}   // limp: arms flung up, head back, knees loose
                else if(e.Limp>=0)pose.Death=e.Limp;
                pose.Daze=e.Daze;pose.Kneel=e.Kneel;   // (doomed: her finishing kills)
                if(e.Doom>0){pose.Walk=0;pose.Windup=0;pose.Strike=0;pose.Action=0;pose.Ready=0;pose.Evade=0;}
                static DoorwaysGpuSkinningPalette palette;BuildCreaturePalette(model.Rig,pose,palette);
                renderer.DrawDoorwaysGpuMeshSkinned(model.Mesh,place,viewProjection,palette,skin);
            }
            else renderer.DrawDoorwaysGpuMesh(model.Mesh,place,viewProjection,skin);
        }
    }

    // ================================================================ the Eagle's Ascent's creatures (Journey.h)
    // A group wakes when she comes within MountainWake of its place and there is room among the three alive; a calm
    // group sleeps again past MountainSleep (it is there when she comes back). A waiting creature sees her within
    // MountainSight (and its height; a boss within MountainBossSight) and not much over or under it, or is struck: its
    // whole group comes at her. Out of its reach (MountainLeash from its place, or flown off over it) for
    // MountainLoseAfter, it goes home at a walk and mends while it waits.
    constexpr float MountainWake = 110.f, MountainSleep = 150.f;
    constexpr float MountainGiveWay = 70.f;      // m: a calm group farther than this may sleep to give a nearer one room
    constexpr float MountainSight = 20.f, MountainBossSight = 34.f;
    // m over or under its feet she is still seen, and more the farther off she is: the way climbs stairs as steep as 45
    // degrees, and a group at the top of a flight sees her coming up it (2026-11-20, the creatures' tour: 7 m flat missed
    // a third of them); over its head she is seen within half as much (she may fly away over it)
    constexpr float MountainOver = 7.f, MountainCone = 1.f;
    constexpr float MountainLeash = 45.f, MountainBossLeash = 70.f;
    constexpr float MountainLoseAfter = 2.5f;
    constexpr float MountainPace = .32f;         // of its speed, as it walks its stretch (going home: twice that)
    constexpr float MountainMend = .12f;         // of its health a second, while it is calm

    int Journey::KindByName(const std::string& name)
    {
        static const char* const names[] = {"chinka", "ali", "kudiani", "ochokochi", "almasty", "kaji", "uaig", "devi",
                                            "rokapi", "gveleshapi", "devi_lord", "giant", "eagle"};
        static_assert(sizeof(names) / sizeof(names[0]) == Eagle + 1, "a name for every creature to the Eagle");
        for (int k = 0; k <= Eagle; ++k)
            if (name == names[k]) return k;
        return -1;
    }

    float Journey::KindHeight(int kind) { return kind >= 0 && kind < KindCount ? Kinds[kind].Height : 0.f; }
    const wchar_t* Journey::KindTitle(int kind) { return kind >= 0 && kind < KindCount ? Kinds[kind].Name : L""; }

    bool Journey::InitializeMountain(Renderer& renderer, std::string& error)
    {
        mMountain = true; mCreatureStations = false;
        mArenas.clear(); mCities.clear(); mFighting = false; mArenasCleared = 0;
        mModels.resize(KindCount);
        for (int kind = 0; kind <= Eagle; ++kind)
        {
            if (kind == Rokapi) continue;   // never on the mountain (the owner, 2026-11-19)
            if (!LoadModel(renderer, Kinds[kind].Model, mModels[kind], error)) return false;
            if (!mModels[kind].Rig.Load(ResolveDoorwaysRuntimePath("assets/Compiled") / (std::string(Kinds[kind].Model) + ".rig"), error)) return false;
            mModels[kind].Rig.Sole = mModels[kind].Min.y;
        }
        auto& kit = GetNyxaraKit(); kit.SetExternalEnemies(true); kit.SetTrainingMode(false);
        kit.Enemies().clear(); mMonsters.clear();
        return true;
    }

    void Journey::SetMountainLines(const std::vector<std::vector<MountainPoint>>& lines)
    {
        mSamples.clear(); mMountainAlong.clear(); mMountainLines.clear(); mStep = 4;
        for (const auto& line : lines)
        {
            MountainLine l; l.First = static_cast<int>(mSamples.size()); l.Count = static_cast<int>(line.size());
            for (size_t i = 0; i < line.size(); ++i)
            {
                const XMFLOAT3 a = line[i > 0 ? i - 1 : i].P, b = line[i + 1 < line.size() ? i + 1 : i].P;
                XMFLOAT3 t{b.x - a.x, 0, b.z - a.z};
                const float n = LenXZ(t);
                t = n > 1e-4f ? Mul(t, 1 / n) : XMFLOAT3{0, 0, 1};
                Sample s; s.P = line[i].P; s.W = line[i].Half; s.Tx = t.x; s.Tz = t.z; s.Nx = t.z; s.Nz = -t.x;
                s.Stage = static_cast<int>(std::clamp(s.P.y / 450.f, 0.f, 9.f));   // its harm grows with the height (StageDamageGrowth)
                mSamples.push_back(s); mMountainAlong.push_back(line[i].Along);
            }
            mMountainLines.push_back(l);
        }
    }

    void Journey::SetMountainCreatures(const std::vector<MountainCreature>& creatures, const std::vector<std::string>& beaten)
    {
        for (int i = 0; i < static_cast<int>(mMonsters.size()); ++i) if (mMonsters[i].Active) Release(i);
        mMountainCreatures = creatures; mMountainBeaten = beaten; mMountainNews.clear(); mMountainRoused = -1;
        mMountainStates.assign(creatures.size(), MountainState{});
        mMountainGroups.clear();
        for (int c = 0; c < static_cast<int>(creatures.size()); ++c)
        {
            const int g = creatures[c].Group;
            if (g < 0) continue;
            if (g >= static_cast<int>(mMountainGroups.size())) mMountainGroups.resize(g + 1);
            mMountainGroups[g].push_back(c);
            mMountainStates[c].Beaten = std::find(beaten.begin(), beaten.end(), creatures[c].Id) != beaten.end();
        }
    }

    int Journey::MountainSample(int creature, float metres) const
    {
        const auto& mc = mMountainCreatures[creature];
        if (mc.Line < 0 || mc.Line >= static_cast<int>(mMountainLines.size()) || mMountainLines[mc.Line].Count <= 0) return 0;
        const auto& line = mMountainLines[mc.Line];
        const auto begin = mMountainAlong.begin() + line.First, end = begin + line.Count;
        const auto at = std::lower_bound(begin, end, metres);
        int i = static_cast<int>(at - mMountainAlong.begin());
        if (at == end) i = line.First + line.Count - 1;
        else if (at != begin && metres - *(at - 1) < *at - metres) --i;
        return i;
    }

    int Journey::NearestOn(float x, float z, int first, int last) const
    {
        int best = first; float bestD = 1e30f;
        for (int i = std::max(0, first); i <= last && i < static_cast<int>(mSamples.size()); ++i)
        {
            const float dx = mSamples[i].P.x - x, dz = mSamples[i].P.z - z, d = dx * dx + dz * dz;
            if (d < bestD) { bestD = d; best = i; }
        }
        return best;
    }

    float Journey::MountainGroundAt(float x, float z, float nearY) const
    {   // the scene's walkable ground there, from a little over to a fall under where it stood (a bridge over a path
        // is not its ground); none there: it stays at that height
        if (!mMountainScene) return nearY;
        const auto hit = QueryDoorwaysRuntimeSceneWalkableGroundInHeightRange(*mMountainScene, x, z, nearY - 2.5f, nearY + 1.2f);
        if (hit.Hit) return hit.GroundY;
        // none there: it may stand under a step up (2026-11-22: the Eagle came down from its dive onto the court, 1.95 m
        // over the slope it had stood on, and kept the slope's height: it was drawn 2 m into the court)
        const auto up = QueryDoorwaysRuntimeSceneWalkableGroundInHeightRange(*mMountainScene, x, z, nearY + 1.2f, nearY + 4.f);
        return up.Hit ? up.GroundY : nearY;
    }

    void Journey::WakeMountain(int c)
    {
        auto& st = mMountainStates[c];
        if (st.Slot >= 0 || st.Beaten) return;
        const auto& mc = mMountainCreatures[c];
        const KindDef& def = Kinds[mc.Kind];
        const float growth = 1 + StageHealthGrowth * std::clamp(mc.Home.y / 450.f, 0.f, 9.f);   // the higher, the harder
        const int slot = Spawn(mc.Kind, mc.Home, true, (def.Boss ? BossHealthScale : MonsterHealthScale) * growth);   // as on the road (Arena)
        if (slot < 0) return;
        st.Slot = slot;
        auto& m = mMonsters[slot]; auto& e = GetNyxaraKit().Enemies()[slot];
        m.Place = c; m.Calm = 1; m.Spawn = 0;
        m.First = MountainSample(c, mc.Lo); m.Last = std::max(m.First, MountainSample(c, mc.Hi));
        m.Index = NearestOn(mc.Home.x, mc.Home.z, m.First, m.Last);
        m.Walk = mc.At; m.WalkWay = c % 2 ? 1.f : -1.f;
        m.Ground = MountainGroundAt(mc.Home.x, mc.Home.z, mc.Home.y + .5f);
        e.Pos = {mc.Home.x, m.Ground + 1.3f, mc.Home.z}; e.Anchor = e.Pos; e.Yaw = mc.Yaw;
        Trace("woke", c);
    }

    void Journey::SleepMountain(int c)
    {
        auto& st = mMountainStates[c];
        if (st.Slot < 0) return;
        if (mMonsters[st.Slot].Place == c && !mMonsters[st.Slot].Dying) Release(st.Slot);
        st.Slot = -1;
    }

    int Journey::MountainAwake() const
    {
        int alive = 0;
        for (const auto& st : mMountainStates)
            if (st.Slot >= 0 && mMonsters[st.Slot].Active && !mMonsters[st.Slot].Dying) ++alive;
        return alive;
    }

    bool Journey::MountainBoss(std::wstring& name, float& health) const
    {
        if (mMountainRoused < 0) return false;
        const int slot = mMountainStates[mMountainRoused].Slot;
        if (slot < 0 || !mMonsters[slot].Active || mMonsters[slot].Dying) return false;
        const auto& e = GetNyxaraKit().Enemies()[slot];
        name = Kinds[mMonsters[slot].Kind].Name;
        health = static_cast<float>(e.Health) / static_cast<float>(std::max(1, e.MaxHealth));
        return true;
    }

    void Journey::UpdateMountain(WorldState& world, CombatSystem& combat, float dt)
    {
        if (!mMountain) return;
        mTime += dt;
        mMountainScene = world.RuntimeScene;
        auto& kit = GetNyxaraKit(); auto& enemies = kit.Enemies();
        const XMFLOAT3 her = world.MainPlayer.Position;
        const bool alive = combat.PlayerActionsAllowed();
        const int count = static_cast<int>(mMountainCreatures.size());
        static const wchar_t* const rises[] = {L"The water stands up. It has teeth.", L"\"A bird on my mountain. Come down.\"",
                                               L"\"Little bird. I have eaten eagles.\"", L"\"Daughter. You have climbed far enough.\""};
        static const wchar_t* const falls[] = {L"The gorge is quiet. The way up is open.", L"The giant falls, and the forest is still.",
                                               L"The Devi Lord's three heads are silent.", L"Her father is beaten. Amirani is free."};
        const auto bossLine = [&](int kind, bool beaten)
        {
            const int i = kind == Gveleshapi ? 0 : kind == Giant ? 1 : kind == DeviLord ? 2 : 3;
            return beaten ? falls[i] : rises[i];
        };

        // ---- the dead: beaten for good (finished by her, it lies where it fell first: Wraith::Linger)
        for (int c = 0; c < count; ++c)
        {
            auto& st = mMountainStates[c];
            if (st.Slot < 0) continue;
            auto& m = mMonsters[st.Slot]; auto& e = enemies[st.Slot];
            if (!m.Active || m.Place != c) { Trace("gone", c); st.Slot = -1; continue; }   // its body is gone
            if (m.Dying || (e.Alive && e.Health > 0)) continue;
            const KindDef& def = Kinds[m.Kind];
            e.Alive = false; e.Health = 0; m.Dying = true; m.Calm = 0;
            m.Death = .55f + std::clamp(e.Linger, 0.f, 6.f); m.Windup = -1; m.Lunge = 0; m.Slam = 0;
            m.Rush = 0; m.Emit = 0; m.Evade = 0; m.EvadeIn = -1;
            st.Beaten = true; mMountainBeaten.push_back(mMountainCreatures[c].Id); Trace("beaten", c);
            Sound::Play(def.Boss ? "creatures/boss_death" : "creatures/death", def.Boss ? 1.f : .9f, .18f);
            Sound::Play("combat/kill", 1.f, .1f);
            if (def.Boss || mTime - mRageAt > RageCrySeconds) { mRageAt = mTime; Sound::Play("nyxara/rage", 1.f, .08f); }
            kit.Effect(e.Pos, def.Color, def.Boss ? 90 : 14, def.Boss ? 9.f : 4.f, .3f);
            if (def.Boss)
            {
                kit.Shake(.35f);
                mMountainNews.push_back({std::wstring(def.Name) + L" IS BEATEN", bossLine(m.Kind, true), true});
                if (mMountainRoused == c) mMountainRoused = -1;
            }
        }

        // ---- sleep: a calm group far from her (it will be there when she comes back)
        for (const auto& group : mMountainGroups)
        {
            bool awake = false, calm = true;
            for (const int c : group)
            {
                const auto& st = mMountainStates[c];
                if (st.Slot < 0) continue;
                awake = true;
                if (mMonsters[st.Slot].Dying || mMonsters[st.Slot].Calm == 0) calm = false;
            }
            if (awake && calm && Len(Sub(her, mMountainCreatures[group[0]].Home)) > MountainSleep)
                for (const int c : group) { Trace("sleep_far", c); SleepMountain(c); }
        }

        // ---- wake: the nearest sleeping groups, as many as the three alive leave room for
        {
            std::vector<std::pair<float, int>> waking;
            for (int g = 0; g < static_cast<int>(mMountainGroups.size()); ++g)
            {
                const auto& group = mMountainGroups[g];
                if (group.empty()) continue;
                bool asleep = false, awake = false;
                for (const int c : group)
                {
                    if (mMountainStates[c].Slot >= 0) awake = true;
                    else if (!mMountainStates[c].Beaten) asleep = true;
                }
                const float d = Len(Sub(her, mMountainCreatures[group[0]].Home));
                if (asleep && !awake && d < MountainWake) waking.push_back({d, g});
            }
            std::sort(waking.begin(), waking.end());
            const auto calmAt = [&](int g)
            {   // m from her to a group awake and calm (none of it fighting or dying); -1: not awake, or not calm
                bool awake = false;
                for (const int c : mMountainGroups[g])
                {
                    const auto& st = mMountainStates[c];
                    if (st.Slot < 0) continue;
                    if (mMonsters[st.Slot].Dying || mMonsters[st.Slot].Calm == 0) return -1.f;
                    awake = true;
                }
                return awake ? Len(Sub(her, mMountainCreatures[mMountainGroups[g][0]].Home)) : -1.f;
            };
            int awakeNow = MountainAwake();
            for (const auto& [d, g] : waking)
            {
                int wanted = 0;
                for (const int c : mMountainGroups[g]) if (!mMountainStates[c].Beaten) ++wanted;
                if (awakeNow + wanted > MountainMostAlive)
                {   // (only when the calm groups that may give way make room enough: else none is put to sleep for nothing,
                    // to wake again the next moment as the nearest, and so on, every frame, while a fight holds a place:
                    // the creatures' tour of 2026-11-21 saw cave-14 and way-4500 wake and sleep thirty times a second, and
                    // 0.5.0's found way-4500 never waking)
                    const float least = std::max(d, MountainGiveWay);
                    int could = 0;
                    for (int h = 0; h < static_cast<int>(mMountainGroups.size()); ++h)
                        if (calmAt(h) > least)
                            for (const int c : mMountainGroups[h]) if (mMountainStates[c].Slot >= 0) ++could;
                    if (awakeNow - could + wanted > MountainMostAlive) continue;
                }
                while (awakeNow + wanted > MountainMostAlive)
                {   // no room: a calm group she has gone past, farther from her than this one and out of her way, gives
                    // way to it (or the group ahead of her would not be there when she comes to it)
                    int farthest = -1; float most = std::max(d, MountainGiveWay);
                    for (int h = 0; h < static_cast<int>(mMountainGroups.size()); ++h)
                        if (const float at = calmAt(h); at > most) { most = at; farthest = h; }
                    if (farthest < 0) break;
                    for (const int c : mMountainGroups[farthest]) { Trace("sleep_giving_way", c); SleepMountain(c); }
                    awakeNow = MountainAwake();
                }
                if (awakeNow + wanted > MountainMostAlive) continue;
                for (const int c : mMountainGroups[g]) WakeMountain(c);
                awakeNow = MountainAwake();
            }
        }

        // ---- the awake: waiting, walking their stretch or going home; seeing her; losing her
        for (int c = 0; c < count; ++c)
        {
            const auto& st = mMountainStates[c];
            if (st.Slot < 0) continue;
            auto& m = mMonsters[st.Slot]; auto& e = enemies[st.Slot];
            if (m.Dying || !e.Alive) continue;
            const auto& mc = mMountainCreatures[c];
            const KindDef& def = Kinds[m.Kind];
            const float over = her.y - m.Ground, d = LenXZ(Sub(her, e.Pos));
            const bool level = over > -(MountainOver + MountainCone * d) && over < MountainOver + def.Height + .5f * MountainCone * d;
            const bool reach = alive && level && LenXZ(Sub(her, mc.Home)) < (def.Boss ? MountainBossLeash : MountainLeash);
            if (m.Calm > 0)
            {
                const bool sees = alive && level && d < (def.Boss ? MountainBossSight : MountainSight + def.Height);
                if (sees || (e.Flash > 0 && alive))
                {   // it sees her, or she struck it: its group comes at her
                    Trace(sees ? "roused_seeing_her" : "roused_struck", c);
                    for (const int k : mMountainGroups[mc.Group])
                    {
                        const int slot = mMountainStates[k].Slot;
                        if (slot < 0 || mMonsters[slot].Dying) continue;
                        mMonsters[slot].Calm = 0; mMonsters[slot].Lost = 0; mMonsters[slot].Cooldown = std::max(mMonsters[slot].Cooldown, .6f);
                    }
                    if (def.Boss)
                    {
                        if (mMountainRoused != c) mMountainNews.push_back({def.Name, bossLine(m.Kind, false), false});
                        mMountainRoused = c;
                        Sound::Play("creatures/boss_roar", 1.f, .05f);
                    }
                    else Sound::Play("creatures/growl", .8f, .15f);
                    continue;
                }
                // calm: home, or along its stretch and back, or it stands and looks about
                XMFLOAT3 goal = mc.Home;
                if (m.Calm == 1 && mc.Roam > 0)
                {
                    m.Walk += m.WalkWay * def.Speed * MountainPace * dt;
                    if (m.Walk > mc.At + mc.Roam) { m.Walk = mc.At + mc.Roam; m.WalkWay = -1; }
                    if (m.Walk < mc.At - mc.Roam) { m.Walk = mc.At - mc.Roam; m.WalkWay = 1; }
                    const Sample& home = mSamples[MountainSample(c, mc.At)], &s = mSamples[MountainSample(c, m.Walk)];
                    const float side = (mc.Home.x - home.P.x) * home.Nx + (mc.Home.z - home.P.z) * home.Nz;   // its own place in the group, across the way
                    goal = {s.P.x + s.Nx * side, s.P.y, s.P.z + s.Nz * side};
                }
                XMFLOAT3 step = Sub(goal, e.Pos); step.y = 0;
                const float left = LenXZ(step);
                XMFLOAT3 next = e.Pos;
                if (left > .2f)
                {
                    const float move = std::min(left, def.Speed * MountainPace * (m.Calm == 2 ? 2.f : 1.f) * dt);
                    next = Add(e.Pos, Mul(step, move / left));
                    e.Yaw = AngleTo(e.Yaw, std::atan2(step.x, step.z), MonsterTurnRate * .5f * dt);
                    m.Moving = move / std::max(dt, 1e-4f);
                    Head(m.Heading, Sub(next, e.Pos), e.Yaw, dt);
                }
                else
                {
                    m.Moving = 0;
                    if (m.Calm == 2) { m.Calm = 1; Trace("home", c); }   // home again
                    e.Yaw = AngleTo(e.Yaw, mc.Yaw + .45f * std::sin(m.Phase * .35f + static_cast<float>(c)), MonsterTurnRate * .15f * dt);
                }
                m.Index = NearestOn(next.x, next.z, m.First, m.Last);
                m.Ground = MountainGroundAt(next.x, next.z, m.Ground);
                m.Air = std::max(0.f, m.Air - 3 * dt);
                e.Pos = {next.x, m.Ground + 1.3f + m.Air, next.z};
                if (e.Health < e.MaxHealth)
                {   // it mends while it is calm
                    m.Mend += static_cast<float>(e.MaxHealth) * MountainMend * dt;
                    const int whole = static_cast<int>(m.Mend);
                    e.Health = std::min(e.MaxHealth, e.Health + whole); m.Mend -= static_cast<float>(whole);
                }
            }
            else
            {   // fighting: she is out of its reach, or flew off over it, for a while: it goes home
                m.Lost = reach ? 0.f : m.Lost + dt;
                if (m.Lost > MountainLoseAfter && e.Doom <= 0 && !e.Pinned && e.Hold <= 0)
                {
                    m.Calm = 2; m.Lost = 0; m.Windup = -1; m.Lunge = 0; m.Slam = 0; m.Leap = 0; m.Rush = 0; m.Emit = 0; m.Evade = 0; m.EvadeIn = -1; m.Stage = m.Stage >= 100 ? m.Stage - 100 : m.Stage;
                    if (m.Kind == Eagle && m.CourtSet)
                    {   // (down onto its court, walking home with its wings folded; roused again, it rises first)
                        m.Air = std::max(0.f, m.FlyY - m.Court.y); m.Ground = m.Court.y; m.Perch = 1; m.Flight = 0; m.FlightT = 0; m.FlightNext = -1; m.Chain = 0;
                    }
                    Trace("lost_her", c);
                    if (mMountainRoused == c) mMountainRoused = -1;
                }
            }
        }

        UpdateMonsters(world, combat, dt);   // the road's own AI for those that fight, and the dying
    }

    std::vector<Journey::MountainLook> Journey::MountainLooks() const
    {
        std::vector<MountainLook> out;
        const auto& enemies = GetNyxaraKit().Enemies();
        for (int c = 0; c < static_cast<int>(mMountainStates.size()); ++c)
        {
            const int slot = mMountainStates[c].Slot;
            if (slot < 0 || !mMonsters[slot].Active) continue;
            const auto& m = mMonsters[slot]; const auto& e = enemies[slot]; const auto& mc = mMountainCreatures[c];
            out.push_back({mc.Id, mc.Group, m.Kind, m.Calm, m.Dying, e.Pos, mc.Home, m.Ground,
                           static_cast<float>(e.Health) / static_cast<float>(std::max(1, e.MaxHealth))});
            out.back().Slot = slot;   // (its enemy: the kit's creature)
        }
        return out;
    }

    void Journey::MountainStrike(int group)
    {
        if (group < 0 || group >= static_cast<int>(mMountainGroups.size())) return;
        auto& enemies = GetNyxaraKit().Enemies();
        for (const int c : mMountainGroups[group])
        {
            const int slot = mMountainStates[c].Slot;
            if (slot < 0 || mMonsters[slot].Dying) continue;
            enemies[slot].Health = 0; enemies[slot].Alive = false;
        }
    }

    void Journey::MountainHome(int group)
    {   // (the creatures' tour, before it puts her by a group: one awake and calm since an earlier stop stands at its place
        // again, as it woke there. A group wakes within 110 m, so the tour often comes to one already awake; way-4500's
        // Kaji, which walks a stretch of the way, woke two stops earlier and was by then 12 m up it and walking on: 26 m
        // and more from where the tour put her, out of its sight (22.6 m), the slope under it 3 m over its place. The
        // tour took that for off its ground, never roused and never came (2026-11-29; its records of 0.5.0, 0.5.2 and
        // 0.5.3 flag the same Kaji, techplan/08-testing.md); in play it sees her as she comes within its sight.)
        if (group < 0 || group >= static_cast<int>(mMountainGroups.size())) return;
        auto& enemies = GetNyxaraKit().Enemies();
        for (const int c : mMountainGroups[group])
        {
            const int slot = mMountainStates[c].Slot;
            if (slot < 0 || mMonsters[slot].Dying || mMonsters[slot].Calm == 0) continue;   // (asleep, or fighting: as it is)
            const auto& mc = mMountainCreatures[c];
            auto& m = mMonsters[slot]; auto& e = enemies[slot];
            m.Calm = 1;
            m.Index = NearestOn(mc.Home.x, mc.Home.z, m.First, m.Last);
            m.Walk = mc.At; m.WalkWay = c % 2 ? 1.f : -1.f;
            m.Ground = MountainGroundAt(mc.Home.x, mc.Home.z, mc.Home.y + .5f);
            e.Pos = {mc.Home.x, m.Ground + 1.3f, mc.Home.z}; e.Anchor = e.Pos; e.Yaw = mc.Yaw;
        }
    }

    void Journey::DrawMountain(Renderer& renderer, const WorldState& world, const XMMATRIX& viewProjection)
    {
        if (!mMountain) return;
        renderer.ResetDefaultWorldRenderState();
        renderer.BindDoorwaysSkinningDisabled();
        DrawMonsters(renderer, world, viewProjection);
    }

    void Journey::Release(int slot)
    {
        if (slot < 0 || slot >= static_cast<int>(mMonsters.size())) return;
        if (mMonsters[slot].Chest >= 0) mChests[mMonsters[slot].Chest].Slot = -1;
        mMonsters[slot] = Monster{};
        GetNyxaraKit().Enemies()[slot].Alive = false;
    }

    int Journey::AliveEncounterCount() const
    {
        int count = 0;
        for (const auto& m : mMonsters) if (m.Active && m.Encounter && !m.Dying) ++count;
        return count;
    }

    void Journey::BuildWave(int arena, int wave, std::vector<int>& out) const
    {
        const Arena& a = mArenas[arena];
        int inStage = 0;
        for (int i = 0; i < arena; ++i) if (mArenas[i].Stage == a.Stage) ++inStage;
        const auto& roster = Rosters[a.Stage];
        if (a.Kind == 1 && wave == mWaves - 1) { out.push_back(StageBoss[a.Stage]); return; }
        float budget = (4.f + 1.4f * static_cast<float>(a.Stage)) * (1 + .2f * static_cast<float>(inStage)) * (.8f + .2f * static_cast<float>(wave));
        int cheapest = roster[0];
        for (int k : roster) if (Kinds[k].Cost < Kinds[cheapest].Cost) cheapest = k;
        for (int pick = wave + inStage; budget >= static_cast<float>(Kinds[cheapest].Cost) && out.size() < 11; ++pick)
        {
            int kind = roster[static_cast<size_t>(pick) % roster.size()];
            if (static_cast<float>(Kinds[kind].Cost) > budget) kind = cheapest;
            out.push_back(kind); budget -= static_cast<float>(Kinds[kind].Cost);
        }
    }

    void Journey::StartEncounter(int arena)
    {
        const Arena& a = mArenas[arena];
        mFighting = true; mWave = 0;
        mWaves = a.Kind == 1 ? 2 : (a.Stage == 0 ? 2 : (a.Stage >= LateWaveStage ? 4 : 3));
        mWaveDelay = 1.0f; mQueue.clear();
        GetNyxaraKit().Notice(a.Kind == 1 ? L"SOMETHING VAST IS WAKING" : L"AMBUSH", 1.6f);
        if (!Sound::Narrating()) Sound::Play("nyxara/say_fight", 1, 0);
        Log("[JOURNEY] arena %d (stage %d) begins at %.0f s played.\n", arena, a.Stage, mPlaySeconds);
    }

    void Journey::ClearArena(WorldState& world, CombatSystem& combat)
    {
        const int arena = mArenasCleared;
        mFighting = false; ++mArenasCleared;
        combat.RestorePlayerHealth(world, static_cast<int>(ArenaHeal * (Gift(1) ? SpringsHealScale : 1.f)) + Collection::WinHeal(mCollection));
        GetNyxaraKit().Notice(L"THE WAY IS OPEN", 2.2f);
        Sound::Play("combat/victory", .9f, 0); Sound::Play("nyxara/say_win", 1, 0);
        GetNyxaraKit().RingEffect(Add(mArenas[arena].P, {0, .05f, 0}), mArenas[arena].R, {.7f, 1.f, .85f, 1}, 1.2f);
        Log("[JOURNEY] arena %d cleared at %.0f s played (gold %d, feathers %d, deaths %d).\n", arena, mPlaySeconds, mGold, mFeathers, mDeaths);
        Save();
    }

    void Journey::UpdatePatrols(WorldState&, CombatSystem& combat)
    {
        const int count = static_cast<int>(mPatrols.size());
        while (mPatrolNext < count && mPatrols[mPatrolNext] < mS + 8) ++mPatrolNext;   // already behind her (checkpoint, load)
        for (int i = 0; i < static_cast<int>(mMonsters.size()); ++i)
        {   // a pack she has outrun gives up
            const Monster& m = mMonsters[i];
            if (m.Active && !m.Dying && !m.Encounter && m.Kind < ChestKind &&
                (static_cast<float>(mIndex - m.Index) * mStep > PatrolGiveUp || LenXZ(Sub(GetNyxaraKit().Enemies()[i].Pos, mPlayerLast)) > PackLost)) Release(i);
        }
        if (mFighting || mPatrolNext >= count || !combat.PlayerActionsAllowed()) return;
        const float s = mPatrols[mPatrolNext];
        if (s - mS > PatrolAhead) return;
        const int stage = mSamples[std::clamp(static_cast<int>(s / mStep), 0, static_cast<int>(mSamples.size()) - 1)].Stage;
        const auto& roster = Rosters[stage];
        int cheapest = roster[0];
        for (int k : roster) if (Kinds[k].Cost < Kinds[cheapest].Cost) cheapest = k;
        float budget = std::max(static_cast<float>(Kinds[cheapest].Cost) * 2, (4.f + 1.4f * static_cast<float>(stage)) * PatrolBudget);
        const float scale = MonsterHealthScale * (1 + StageHealthGrowth * static_cast<float>(stage));
        int spawned = 0;
        for (int pick = mPatrolNext; budget >= static_cast<float>(Kinds[cheapest].Cost) && spawned < 5; ++pick, ++spawned)
        {
            int kind = roster[static_cast<size_t>(pick) % roster.size()];
            if (static_cast<float>(Kinds[kind].Cost) > budget) kind = cheapest;
            budget -= static_cast<float>(Kinds[kind].Cost);
            // The first of three stands in the road ahead. The others come out of the land at both sides of it, nearer
            // to her: a pack is an ambush, not a line across the road.
            const bool flank = spawned % 3 != 0;
            const float at = s + (Random() * 2 - 1) * 5 - (flank ? PatrolAhead * .45f : 0.f);
            const Sample& sample = mSamples[std::clamp(static_cast<int>(at / mStep), 0, static_cast<int>(mSamples.size()) - 1)];
            const float lateral = (Random() * 2 - 1) * std::max(.5f, sample.W - 1.5f - Kinds[kind].Radius);
            XMFLOAT3 where{sample.P.x + sample.Nx * lateral, sample.P.y, sample.P.z + sample.Nz * lateral};
            if (flank)
            {
                const float out = (spawned % 3 == 1 ? 1.f : -1.f) * (sample.W + PackFlank * (.6f + .4f * Random()));
                const float x = sample.P.x + sample.Nx * out, z = sample.P.z + sample.Nz * out, land = GetNature().Height(x, z);
                if (land > sample.P.y - PackDrop && land < sample.P.y + PackClimb) where = {x, land, z};   // (not out of water or a cliff)
            }
            Spawn(kind, where, false, scale);
        }
        Log("[JOURNEY] roaming pack %d of %d (%d creatures) at %.0f m.\n", mPatrolNext + 1, count, spawned, s);
        ++mPatrolNext;
    }

    void Journey::UpdateEncounter(WorldState& world, CombatSystem& combat, float dt)
    {
        if (mArenasCleared >= static_cast<int>(mArenas.size())) return;
        const int arena = mArenasCleared;
        const Arena& a = mArenas[arena];
        if (a.Kind == 2) return; // the finale has its own script
        if (!mFighting)
        {
            // the ambush springs when she stands in the clearing itself, not when she passes beside it on the land
            if (mS > a.S - a.R * .55f && mS < a.S + a.R && std::abs(mLateral) <= mSamples[mIndex].W && combat.PlayerActionsAllowed()) StartEncounter(arena);
            return;
        }
        if (!mQueue.empty())
        {
            mSpawnTimer -= dt;
            if (mSpawnTimer <= 0)
            {
                mSpawnTimer = SpawnInterval;
                const int kind = mQueue.back(); mQueue.pop_back();
                XMFLOAT3 at = a.P;
                for (int attempt = 0; attempt < 8; ++attempt)
                {
                    const float s = a.S + (Random() * 2 - 1) * a.R * .75f;
                    const Sample& sample = mSamples[std::clamp(static_cast<int>(s / mStep), 0, static_cast<int>(mSamples.size()) - 1)];
                    const float lateral = (Random() * 2 - 1) * (sample.W - 1.5f - Kinds[kind].Radius);
                    at = {sample.P.x + sample.Nx * lateral, sample.P.y, sample.P.z + sample.Nz * lateral};
                    if (LenXZ(Sub(at, world.MainPlayer.Position)) > 7.f + Kinds[kind].Radius) break;
                }
                const float scale = (Kinds[kind].Boss ? BossHealthScale : MonsterHealthScale) * (1 + StageHealthGrowth * static_cast<float>(a.Stage));
                const int slot = Spawn(kind, at, true, scale);
                if (slot >= 0) Sound::Play(Kinds[kind].Boss ? "creatures/boss_roar" : "creatures/growl", Kinds[kind].Boss ? 1.f : .55f, .2f);
                if (slot >= 0 && Kinds[kind].Boss)
                    Announce(L"A GUARDIAN OF THE ROAD", Kinds[kind].Name, kind == Gveleshapi ? L"The water stands up. It has teeth." :
                        kind == DeviLord ? L"\"Little bird. I have eaten eagles.\"" : L"\"He sent you. Of course he did.\"", 5.5f);
            }
            return;
        }
        if (AliveEncounterCount() > 0) return;
        mWaveDelay -= dt;
        if (mWaveDelay > 0) return;
        if (mWave >= mWaves) { ClearArena(world, combat); return; }
        BuildWave(arena, mWave, mQueue);
        if (mWave > 0) combat.RestorePlayerHealth(world, static_cast<int>(WaveHeal * (Gift(1) ? SpringsHealScale : 1.f)) + Collection::WinHeal(mCollection));
        ++mWave; mWaveDelay = WaveDelay; mSpawnTimer = 0;
        if (mWave > 1 && !(a.Kind == 1 && mWave == mWaves)) GetNyxaraKit().Notice(mWave == mWaves ? L"LAST WAVE" : L"MORE ARE COMING", 1.4f);
    }

    void Journey::OnDeath(int slot, WorldState& world, CombatSystem& combat)
    {
        Monster& m = mMonsters[slot];
        // (finished by her, or fallen doomed, it lies where it fell as long as the kit says, then fades: Wraith::Linger)
        m.Dying = true; m.Death = .55f + std::clamp(GetNyxaraKit().Enemies()[slot].Linger, 0.f, 6.f);
        const KindDef& def = Kinds[m.Kind];
        const XMFLOAT3 at = GetNyxaraKit().Enemies()[slot].Pos;
        if (m.Kind == ChestKind) { Sound::Play("world/chest", .9f); OpenChest(m.Chest, world, combat); return; }
        if (m.Kind == LinkKind)
        {   // the link over the Kaji press: with it the press is beaten
            Sound::Play("combat/chain", 1, .03f); GetNyxaraKit().Effect(at, {1.f, .6f, .25f, 1}, 70, 9.f, .35f); GetNyxaraKit().Shake(.3f);
            for (auto& t : mTraps)
                if (t.Slot == slot) { t.Slot = -1; WinTrap(t, TrapName[TrapPress], L"The link is broken. The hammer lies where it fell."); }
            return;
        }
        if (m.Kind == ChainKind) { Sound::Play("combat/chain", 1, .03f); GetNyxaraKit().Effect(at, {.8f, .9f, 1.f, 1}, 60, 8.f, .35f); GetNyxaraKit().Shake(.25f); return; }
        mGold += def.Boss ? 150 : def.Cost * 2 + 1;
        mGrowth.Crystals += def.Boss ? BossCrystals : static_cast<int>(std::ceil(static_cast<float>(def.Cost) * Collection::Crystals(CitiesVisited())));
        if (m.Kind < Collection::CharmKinds && mCollection.Charms[m.Kind] < CharmSet && Random() < CharmChance)
        {   // it drops its charm; she keeps it (her window, second page)
            const int have = ++mCollection.Charms[m.Kind];
            Sound::Play("world/charm", .8f, 0);
            Notify(HudArt::IconSkull, have >= CharmSet ? Palette::GoldLight : Palette::Silver, Ui::Upper(Collection::CharmName(m.Kind)),
                   have >= CharmSet ? std::wstring(L"The set is complete: you strike the ") + Collection::CreatureName(m.Kind) + L" harder and it hurts you less."
                                    : std::to_wstring(have) + L" of " + std::to_wstring(CharmSet) + L". Press I, then D, to see what you carry.", 5);
            Save();
        }
        if (def.Boss && m.Kind != Eagle && mCollection.Links < Collection::LinkCount)
        {
            ++mCollection.Links;
            Notify(HudArt::IconMountain, Palette::Silver, L"A LINK OF AMIRANI'S CHAIN",
                   mCollection.Links >= Collection::LinkCount ? L"You hold all three. The end of the road will not be the same."
                                                              : std::to_wstring(mCollection.Links) + L" of 3. Every guardian of the road carries one.", 8);
        }
        Sound::Play(def.Boss ? "creatures/boss_death" : "creatures/death", def.Boss ? 1.f : .9f, .18f); Sound::Play("world/crystal", .5f, .1f);
        Sound::Play("combat/kill", 1.f, .1f);                                  // the killing blow lands hard
        if (def.Boss || mTime - mRageAt > RageCrySeconds)                    // and she cries out, but not on every one of a pack
        { mRageAt = mTime; Sound::Play("nyxara/rage", 1.f, .08f); }
        // (Felling a creature gives her no health: only a wave or an arena won, a potion, and a city do.)
        GetNyxaraKit().Effect(at, def.Color, def.Boss ? 90 : 14, def.Boss ? 9.f : 4.f, .3f);
        if (def.Boss)
        {
            GetNyxaraKit().Shake(.35f);
            for (int i = 0; i < static_cast<int>(mMonsters.size()); ++i) // the pack falls with its master
                if (i != slot && mMonsters[i].Active && mMonsters[i].Encounter && !mMonsters[i].Dying) GetNyxaraKit().Enemies()[i].Health = 0, GetNyxaraKit().Enemies()[i].Alive = false;
            Log("[JOURNEY] boss %ls defeated at %.0f s played.\n", def.Name, mPlaySeconds);
        }
    }

    void Journey::UpdateBoss(int slot, WorldState& world, CombatSystem& combat, float dt, float distance, XMFLOAT3 toPlayer)
    {
        auto& kit = GetNyxaraKit();
        Monster& m = mMonsters[slot];
        auto& e = kit.Enemies()[slot];
        const KindDef& def = Kinds[m.Kind];
        const float health = static_cast<float>(e.Health) / static_cast<float>(e.MaxHealth);
        const XMFLOAT3 chest = Add(world.MainPlayer.Position, {0, 1.2f, 0});
        const auto ring = [&](int count, float speed, int damage)
        {
            for (int i = 0; i < count; ++i)
            {
                const float a = 2 * Pi * (static_cast<float>(i) + .5f * static_cast<float>(m.Stage % 2)) / static_cast<float>(count);
                kit.SpawnOrb(Add(e.Pos, {std::sin(a) * def.Radius, 0, std::cos(a) * def.Radius}), {std::sin(a) * speed, 0, std::cos(a) * speed}, damage, def.Color, 3.2f);
            }
            kit.RingEffect({e.Pos.x, m.Ground + .05f, e.Pos.z}, def.Radius * 2.5f, def.Color, .6f);
        };
        const auto summon = [&](int kind, int count)
        {
            if (mArenasCleared >= static_cast<int>(mArenas.size())) return;
            const Arena& a = mArenas[mArenasCleared];
            for (int i = 0; i < count && AliveEncounterCount() < 9; ++i)
            {
                const float ang = Random() * 2 * Pi, r = a.R * (.3f + .5f * Random());
                int index = m.Index;
                const XMFLOAT3 at{a.P.x + std::sin(ang) * r, 0, a.P.z + std::cos(ang) * r};
                Spawn(kind, {at.x, GroundAt(at.x, at.z, index), at.z}, true, MonsterHealthScale * (1 + StageHealthGrowth * static_cast<float>(a.Stage)));
            }
        };
        // dive / slam in flight
        if (m.Stage >= 100)
        {   // Eagle dive: a marked circle, then he comes through it
            m.Special -= dt;
            if (m.Special <= 0)
            {
                e.Pos = {m.Aim.x, m.Aim.y + 1.3f, m.Aim.z};
                kit.RingEffect({m.Aim.x, m.Aim.y + .05f, m.Aim.z}, 4.5f, {1, 1, 1, 1}, .5f);
                kit.Effect(e.Pos, def.Color, 40, 8.f, .3f); kit.Shake(.3f);
                if (LenXZ(Sub(world.MainPlayer.Position, m.Aim)) < 3.6f && combat.PlayerActionsAllowed() && !kit.Blocks(world, e.Pos))
                    kit.Hurt(world, combat, static_cast<int>(22 * DamageTaken()), &e.Pos);
                m.Stage -= 100; m.Special = health < .5f ? 4.5f : 6.5f; m.Look = Looks(Pose::Swing); m.Mirror = false; m.Strikes(.4f);
                m.Move = MoveSwoop;   // (low as it comes through, and up again: LookOf)
            }
            return;
        }
        m.Special -= dt;
        if (m.Special > 0) return;
        const Pose special = BossPose(m.Kind, m.Stage);
        const bool quiet = m.Windup < 0 && m.Slam <= 0 && m.Rush <= 0 && m.Leap <= 0 && m.Emit <= 0 && m.Evade <= 0 && m.Lunge <= 0;
        switch (m.Kind)
        {
        case Rokapi:
        {
            if (mArenasCleared < static_cast<int>(mArenas.size()))
            {   // she steps through the dark to another place on the hill
                const Arena& a = mArenas[mArenasCleared];
                kit.Effect(e.Pos, def.Color, 30, 5.f, .3f);
                const float ang = Random() * 2 * Pi, r = a.R * .6f;
                e.Pos.x = a.P.x + std::sin(ang) * r; e.Pos.z = a.P.z + std::cos(ang) * r;
                kit.Effect(e.Pos, def.Color, 30, 5.f, .3f);
            }
            if (m.Stage % 3 == 0 && AliveEncounterCount() < 4) summon(Kudiani, 2);   // her court comes now and then, not without end
            m.Special = health < .5f ? 9.f : 12.f; ++m.Stage;
            break;
        }
        case Gveleshapi:
            if (health < .5f && m.Stage < 50) { summon(Ali, 3); m.Stage += 50; kit.Notice(L"THE LAKE ANSWERS ITS MASTER", 2); }
            ring(10, 6.5f, static_cast<int>(8 * DamageTaken())); ++m.Stage;
            m.Special = health < .5f ? 6.f : 9.f;
            break;
        case DeviLord:
            if ((health < .66f && m.Stage < 30) || (health < .33f && m.Stage < 60)) { summon(Chinka, 4); m.Stage += 30; }
            ring(10, 7.f, static_cast<int>(9 * DamageTaken())); kit.Shake(.2f); ++m.Stage;
            m.Special = 8.f;
            break;
        case Giant:
            // it stamps: a ring of stones flies out round it and the ground shakes (more of them when it is hurt)
            ring(health < .5f ? 12 : 8, 6.f, static_cast<int>(8 * DamageTaken())); kit.Shake(.3f); ++m.Stage;
            Sound::Play("combat/blow", .9f, .1f);
            m.Special = health < .5f ? 6.f : 8.f;
            break;
        case Eagle:
            if (m.Stage % 2 == 0)
            {   // dive
                m.Aim = world.MainPlayer.Position;
                kit.RingEffect({m.Aim.x, m.Aim.y + .05f, m.Aim.z}, 4.2f, {1.f, .35f, .25f, 1}, 1.0f);
                kit.Notice(L"HE DIVES", .9f);
                m.Stage += 101; m.Special = 1.0f; m.DiveFrom = e.Pos;
            }
            else
            {
                ring(health < .5f ? 16 : 12, 7.5f, static_cast<int>(9 * DamageTaken())); ++m.Stage;
                m.Special = health < .5f ? 4.5f : 6.5f;
            }
            break;
        default: m.Special = 5; break;
        }
        if (quiet && m.Stage < 100) { m.Look = Looks(special); m.Mirror = false; m.Strikes(BossBlowSeconds); m.Move = MoveNone; }
        (void)distance; (void)toPlayer; (void)chest;
    }

    // ================================================================ the Eagle's own fight (2026-11-23)
    // The owner, 2026-11-22: "main Eagle's combat is very poor and it also was fighting half way in the ground". It
    // fought as the others do, hovering in one place over its ground, 9 m from her, with a dive now and then (and the
    // dive onto higher ground left its ground under the court: MountainGroundAt). Now it flies, and its height is its
    // own (Air over the ground under it), so her blows reach it only when it is low:
    //   - it rises off its court with a ring of feathers, and circles her high over it, out of her swords' reach,
    //     throwing feathers at her;
    //   - it swoops down through where she stands and up beyond her (low through her, she can strike it; her guard
    //     throws it down onto the court);
    //   - it marks her place, rises and dives onto it, and is down there, winded, its wings folded: her moment; it
    //     strikes with its talons and, hurt, beats its wings in a ring of feathers, then rises again;
    //   - it hangs before her and throws a fan of feathers;
    //   - hurt (two thirds of its health) it calls a storm of feathers down on marks round her, and swoops twice in a
    //     row; in its fury (one third) it dives three times in a row and is down longer after it.
    // It keeps over its court (SetEagleCourt), and off Amirani.
    namespace
    {
        enum EagleFlight { EagleRise, EagleCircle, EagleSwoop, EagleDive, EagleDown, EagleStorm, EagleFan };
        constexpr float EagleCircleAir = 3.8f;     // m over its court it circles at (its body drawn 2 m over that: in sight)
        constexpr float EagleCircleRadius = 11.f;  // m from her (in its fury 9)
        constexpr float EagleCircleSpeed = 9.f;    // m/s round her (in its fury 11)
        constexpr float EagleSwoopSpeed = 20.f;    // m/s through a swoop
        constexpr float EagleDiveHigh = 10.f;      // m over her place it dives from
        constexpr float EagleDownSeconds = 3.6f;   // down after a dive (after three in a row: 5.2)
    }

    float Journey::EagleFloor(float x, float z, float level, int index) const
    {   // the ground under it in flight: the highest walkable ground from a little over its court down 10 m (none, over a
        // drop: 10 m under its court)
        if (!mMountain || !mMountainScene) return GroundAt(x, z, index);
        const auto hit = QueryDoorwaysRuntimeSceneWalkableGroundInHeightRange(*mMountainScene, x, z, level - 10.f, level + 2.5f);
        return hit.Hit ? hit.GroundY : level - 10.f;
    }

    void Journey::UpdateEagle(int slot, WorldState& world, CombatSystem& combat, float dt, float damageScale, bool alive)
    {
        auto& kit = GetNyxaraKit();
        Monster& m = mMonsters[slot];
        auto& e = kit.Enemies()[slot];
        const KindDef& def = Kinds[m.Kind];
        const XMFLOAT3 her = world.MainPlayer.Position, chest = Add(her, {0, 1.2f, 0});
        const float health = static_cast<float>(e.Health) / static_cast<float>(std::max(1, e.MaxHealth));
        const XMFLOAT4 red{1.f, .35f, .25f, 1}, yellow{1.f, .72f, .15f, 1}, white{.92f, .95f, 1.f, 1};
        const int blow = std::max(1, static_cast<int>(static_cast<float>(def.Damage) * damageScale));
        if (!m.CourtSet)
        {   // its court: as the game set it, or where it rose
            m.Court = mEagleRadius > 0 ? mEagleCentre : XMFLOAT3{e.Pos.x, m.Ground, e.Pos.z};
            m.CourtSet = true; m.FlyY = m.Ground + m.Air; m.Flight = EagleRise; m.FlightT = 0; m.FlightFull = 1.6f;
        }
        const float level = m.Court.y, reach = mEagleRadius > 0 ? mEagleRadius : 16.f;
        m.Special = 99;   // (no boss's brace of the road's: LookOf)
        if (m.Flight == EagleRise && m.FlightT == 0) m.FlyY = m.Ground + m.Air;   // (roused: from where it sits)
        m.FlightT += dt;

        // its fury: 1 from two thirds of its health, 2 from one third; each told once, and what it does next
        const int fury = health < .34f ? 2 : health < .67f ? 1 : 0;
        if (fury > m.Stage && m.Stage < 100)
        {
            m.Stage = fury;
            m.FlightNext = fury == 1 ? EagleStorm : EagleDive;
            kit.Notice(fury == 1 ? L"HE CALLS THE WIND DOWN ON YOU" : L"IN HIS FURY HE DIVES AGAIN AND AGAIN", 2.4f);
            Sound::Play("creatures/boss_roar", 1.f, .05f);
        }

        const auto begin = [&](int flight, float seconds)
        {
            m.Flight = flight; m.FlightT = 0; m.FlightFull = seconds;
            m.Windup = -1; m.Rush = 0; m.RushHit = false;
        };
        const auto circle = [&]()
        {   // back up onto its circle round her, from where it is
            begin(EagleCircle, fury == 2 ? 2.6f + 1.2f * Random() : 3.6f + 2.f * Random());
            m.Angle = std::atan2(e.Pos.x - her.x, e.Pos.z - her.z);
            if (Random() < .3f) m.Way = -m.Way;
            m.Shoot = .8f + .6f * Random();
        };
        const auto keepOff = [&](XMFLOAT3& p)
        {   // over its court, and off Amirani
            XMFLOAT3 out = Sub(p, m.Court); out.y = 0;
            const float outward = LenXZ(out);
            if (outward > reach) { p.x = m.Court.x + out.x * reach / outward; p.z = m.Court.z + out.z * reach / outward; }
            if (mEagleKeepOffRadius > 0)
            {
                XMFLOAT3 off = Sub(p, mEagleKeepOff); off.y = 0;
                const float d = LenXZ(off);
                if (d < mEagleKeepOffRadius)
                {
                    const XMFLOAT3 way = d > .01f ? Mul(off, 1 / d) : Norm(Sub(m.Court, mEagleKeepOff));
                    p.x = mEagleKeepOff.x + way.x * mEagleKeepOffRadius; p.z = mEagleKeepOff.z + way.z * mEagleKeepOffRadius;
                }
            }
        };
        XMFLOAT3 at{e.Pos.x, 0, e.Pos.z};
        const XMFLOAT3 was = at;
        const auto flyTo = [&](XMFLOAT3 goal, float y, float speed, float climb)
        {   // toward a place in the air (its feet at height y), as fast as it flies
            keepOff(goal);
            XMFLOAT3 step = Sub(goal, at); step.y = 0;
            const float left = LenXZ(step), move = std::min(left, speed * dt);
            if (left > 1e-3f) at = Add(at, Mul(step, move / left));
            m.FlyY += std::clamp(y - m.FlyY, -climb * dt, climb * dt);
        };
        const auto face = [&](XMFLOAT3 toward, float rate)
        {
            if (LenXZ(toward) > 1e-3f) e.Yaw = AngleTo(e.Yaw, std::atan2(toward.x, toward.z), rate * dt);
        };
        const auto shoot = [&](XMFLOAT3 from, float angle, float speed, float fall, float life)
        { kit.SpawnOrb(from, {std::sin(angle) * speed, fall * speed, std::cos(angle) * speed}, mShowHarmless ? 0 : std::max(1, static_cast<int>(static_cast<float>(def.OrbDamage) * damageScale)), white, life); };
        const auto feathersRound = [&](int count, float speed, float up)
        {   // a ring of feathers out from it, low
            const XMFLOAT3 from{e.Pos.x, m.FlyY + up, e.Pos.z};
            for (int k = 0; k < count; ++k)
            {
                const float a = 2 * Pi * (static_cast<float>(k) + .5f * Random()) / static_cast<float>(count);
                kit.SpawnOrb(Add(from, {std::sin(a) * def.Radius, 0, std::cos(a) * def.Radius}), {std::sin(a) * speed, 0, std::cos(a) * speed},
                             mShowHarmless ? 0 : std::max(1, static_cast<int>(static_cast<float>(def.OrbDamage) * damageScale)), white, 2.6f);
            }
            kit.RingEffect({e.Pos.x, m.Ground + .05f, e.Pos.z}, def.Radius * 2.6f, white, .6f);
            Sound::Play("nyxara/wing", 1.f, .1f);
        };
        const auto body = [&]() { return XMFLOAT3{e.Pos.x, m.FlyY + def.Hover * (1 - m.Perch) * m.HoverShare + def.Height * .35f, e.Pos.z}; };
        const auto herGround = [&]()
        {   // the ground she stands over (in the air: the ground under her, if it is near)
            if (!kit.Airborne()) return her.y;
            const float g = mMountain ? MountainGroundAt(her.x, her.z, her.y) : her.y;
            return her.y - g < 3.f ? g : her.y;
        };
        const auto markHer = [&](float lead)
        {   // where she will be
            XMFLOAT3 mark{her.x + mPlayerVelocity.x * lead, herGround(), her.z + mPlayerVelocity.z * lead};
            keepOff(mark);
            if (mMountain) { const float g = MountainGroundAt(mark.x, mark.z, mark.y); m.DiveLands = std::abs(g - mark.y) < 1.5f; mark.y = g; }
            else m.DiveLands = !kit.Airborne();
            return mark;
        };
        const auto next = [&]()
        {   // what it does now it is up again
            if (m.FlightNext >= 0) { const int n = m.FlightNext; m.FlightNext = -1; return n; }
            const float r = Random();
            if (fury == 0) return r < .48f ? static_cast<int>(EagleSwoop) : r < .84f ? static_cast<int>(EagleDive) : static_cast<int>(EagleFan);
            if (fury == 1) return r < .34f ? static_cast<int>(EagleSwoop) : r < .64f ? static_cast<int>(EagleDive) : r < .84f ? static_cast<int>(EagleStorm) : static_cast<int>(EagleFan);
            return r < .3f ? static_cast<int>(EagleSwoop) : r < .72f ? static_cast<int>(EagleDive) : static_cast<int>(EagleStorm);
        };
        const auto start = [&](int flight)
        {
            switch (flight)
            {
            case EagleSwoop:
                m.Chain = m.Chain > 0 ? m.Chain : (fury >= 1 ? 2 : 1);
                begin(EagleSwoop, fury == 2 ? .7f : .9f);
                m.Look = Looks(Pose::Swoop); m.Mirror = false; m.Windup = m.WindupFull = m.FlightFull;
                kit.RingEffect({her.x, herGround() + .05f, her.z}, 2.6f, yellow, m.FlightFull);
                Sound::Play("creatures/attack", .9f, .1f);
                break;
            case EagleDive:
                m.Chain = m.Chain > 0 ? m.Chain : (fury == 2 ? 3 : 1);
                begin(EagleDive, 0);
                m.Aim = markHer(.35f); m.DiveFrom = {e.Pos.x, m.FlyY, e.Pos.z};
                {
                    const float rise = m.Chain > 1 || fury == 2 ? .6f : .9f;
                    m.FlightFull = rise + .25f + .35f;   // up, hanging over it, down
                    kit.RingEffect({m.Aim.x, m.Aim.y + .05f, m.Aim.z}, 4.2f, red, m.FlightFull);
                }
                m.Look = Looks(Pose::Swoop); m.Mirror = false;
                kit.Notice(L"HE DIVES", .9f);
                Sound::Play("nyxara/wing", 1.f, .1f);
                break;
            case EagleStorm:
                begin(EagleStorm, fury == 2 ? 4.4f : 2.6f);
                m.MarkCount = 0;
                m.Look = Looks(Pose::Gust); m.Mirror = false; m.Windup = m.WindupFull = 1.2f;
                Sound::Play("creatures/boss_roar", .8f, .1f);
                break;
            case EagleFan:
                begin(EagleFan, fury >= 1 ? 1.9f : 1.3f);
                m.Look = Looks(Pose::Gust); m.Mirror = false; m.Windup = m.WindupFull = .7f;
                kit.RingEffect({e.Pos.x, m.Ground + .05f, e.Pos.z}, def.Radius * 2 + .6f, def.Color, .7f);
                break;
            default: circle(); break;
            }
        };
        const auto down = [&](float seconds)
        {   // down on the ground, winded: her moment
            begin(EagleDown, seconds); m.Chain = 0; m.Cooldown = .9f; m.Once = false;
            if (!m.ToldDown) { m.ToldDown = true; kit.Notice(L"HE IS DOWN: STRIKE NOW", 1.8f); }
        };
        const float distance = LenXZ(Sub(her, e.Pos));

        switch (m.Flight)
        {
        case EagleRise:
        {   // off its court: its wings thrown out, a ring of feathers, and up
            const float t = m.FlightT;
            m.HoverShare = 1;
            if (t < .6f) { m.Look = Looks(Pose::Gust); m.Mirror = false; m.Windup = .6f - t; m.WindupFull = .6f; }
            else if (m.Windup >= 0) { m.Windup = -1; m.Strikes(.35f); feathersRound(fury >= 1 ? 12 : 9, 8.f, .8f); }
            if (t > .6f)
            {
                m.Perch = std::max(0.f, m.Perch - 2.5f * dt);
                flyTo(at, level + EagleCircleAir, 0, 7.f);
            }
            face(Sub(her, e.Pos), MonsterTurnRate);
            if (t > m.FlightFull) circle();
            break;
        }
        case EagleCircle:
        {   // round her, high over its court, throwing feathers at her
            m.Perch = std::max(0.f, m.Perch - 2.5f * dt); m.HoverShare += (1 - m.HoverShare) * std::min(1.f, dt * 3);
            XMFLOAT3 mid{her.x, 0, her.z};
            {
                XMFLOAT3 out = Sub(mid, m.Court); out.y = 0;
                const float outward = LenXZ(out), keep = reach * .55f;
                if (outward > keep) { mid.x = m.Court.x + out.x * keep / outward; mid.z = m.Court.z + out.z * keep / outward; }
            }
            const float radius = fury == 2 ? 9.f : EagleCircleRadius, speed = fury == 2 ? 11.f : EagleCircleSpeed;
            m.Angle += m.Way * speed / radius * dt;
            const XMFLOAT3 goal{mid.x + std::sin(m.Angle) * radius, 0, mid.z + std::cos(m.Angle) * radius};
            flyTo(goal, level + EagleCircleAir + .5f * std::sin(m.Phase * 1.3f), speed * 1.4f, 6.f);
            const XMFLOAT3 going = Sub(at, was);
            face(LenXZ(going) > 1e-3f ? Add(Norm(XMFLOAT3{going.x, 0, going.z}), Mul(Norm(Sub(her, e.Pos)), .6f)) : Sub(her, e.Pos), MonsterTurnRate);
            m.Shoot -= dt;
            if (m.Shoot <= 0 && alive && distance < def.Range)
            {   // feathers, at where she will be
                const XMFLOAT3 from = body();
                const float flight = LenXZ(Sub(chest, from)) / 13.f;
                const XMFLOAT3 mark = Add(chest, Mul(mPlayerVelocity, std::min(flight, 1.2f) * .8f));
                const float base = std::atan2(mark.x - from.x, mark.z - from.z), along = std::max(1.f, LenXZ(Sub(mark, from)));
                const int volley = fury == 0 ? 3 : 5;
                for (int v = 0; v < volley; ++v) shoot(from, base + (static_cast<float>(v) - static_cast<float>(volley - 1) * .5f) * .16f, 13.f, (mark.y - from.y) / along, 2.4f);
                m.Look = Looks(Pose::Gust); m.Mirror = false; m.Strikes(.3f);
                Sound::Play("nyxara/wing", .7f, .1f);
                m.Shoot = (fury == 0 ? 2.3f : fury == 1 ? 1.8f : 1.4f) * (.85f + .3f * Random());
            }
            if (m.FlightT > m.FlightFull && alive) start(next());
            break;
        }
        case EagleSwoop:
        {
            if (m.Rush <= 0 && m.FlightT < m.FlightFull)
            {   // it draws back, its wings swept: a little up, still over where it was
                m.Windup = m.FlightFull - m.FlightT;
                flyTo(at, m.FlyY + 1.5f, 0, 2.f);
                face(Sub(her, e.Pos), MonsterTurnRate * 1.5f);
                break;
            }
            if (m.Rush <= 0 && !m.RushHit)
            {   // through where she will be and on 10 m beyond her
                m.Windup = -1;
                m.DiveFrom = {e.Pos.x, m.FlyY, e.Pos.z};
                m.Aim = {her.x + mPlayerVelocity.x * .3f, herGround(), her.z + mPlayerVelocity.z * .3f};
                XMFLOAT3 way = Sub(m.Aim, m.DiveFrom); way.y = 0;
                const float toHer = std::max(2.f, LenXZ(way));
                way = Mul(way, 1 / toHer);
                m.SwoopEnd = {m.Aim.x + way.x * 10.f, level + 4.5f, m.Aim.z + way.z * 10.f};
                keepOff(m.SwoopEnd);
                m.Rush = m.RushFull = (toHer + LenXZ(Sub(m.SwoopEnd, m.Aim))) / EagleSwoopSpeed;
                m.RushHit = true;   // (set out: it strikes her at most once, below)
                m.Lunge = 0; m.Struck = Looks(Pose::Swoop);
                m.FlightFull = 1e9f;   // (it ends with its rush)
                m.Once = true;         // (it strikes her at most once)
                Sound::Play("nyxara/wing", 1.f, .1f); Sound::Play("creatures/attack", 1.f, .1f);
            }
            if (m.Rush > 0)
            {   // low through her, and up again
                m.Rush -= dt;
                const float u = 1 - std::max(0.f, m.Rush) / std::max(m.RushFull, 1e-3f);
                const float first = LenXZ(Sub(m.Aim, m.DiveFrom)), second = LenXZ(Sub(m.SwoopEnd, m.Aim)), s = u * (first + second);
                float y;
                if (s < first)
                {
                    const float f = s / std::max(first, 1e-3f);
                    at = {m.DiveFrom.x + (m.Aim.x - m.DiveFrom.x) * f, 0, m.DiveFrom.z + (m.Aim.z - m.DiveFrom.z) * f};
                    y = m.Aim.y + .2f + (m.DiveFrom.y - m.Aim.y - .2f) * (1 - f) * (1 - f);
                }
                else
                {
                    const float f = (s - first) / std::max(second, 1e-3f);
                    at = {m.Aim.x + (m.SwoopEnd.x - m.Aim.x) * f, 0, m.Aim.z + (m.SwoopEnd.z - m.Aim.z) * f};
                    y = m.Aim.y + .2f + (m.SwoopEnd.y - m.Aim.y - .2f) * f * f;
                }
                m.FlyY = y;
                m.HoverShare = .25f + .75f * std::min(1.f, std::abs(s - first) / 5.f);
                face(Sub(m.SwoopEnd, m.DiveFrom), MonsterTurnRate * 2);
                const float feet = m.FlyY, low = std::abs(her.y + .9f - (feet + def.Hover * m.HoverShare + 1.2f));
                if (m.Once && alive && LenXZ(Sub(her, XMFLOAT3{at.x, 0, at.z})) < def.Radius + 1.3f && low < 2.6f)
                {
                    m.Once = false;
                    if (kit.Blocks(world, e.Pos))
                    {   // her guard throws it down
                        kit.Effect(chest, white, 30, 6.f, .3f); kit.Shake(.35f); Sound::Play("combat/blow", 1.f, .1f);
                        kit.Notice(L"YOUR GUARD THROWS HIM DOWN", 1.6f);
                        m.Rush = 0; m.FlyY = std::max(m.FlyY, m.Aim.y);
                        down(3.f);
                        break;
                    }
                    kit.Hurt(world, combat, std::max(1, static_cast<int>(static_cast<float>(blow) * 1.4f)), &e.Pos);
                    kit.Effect(chest, red, 20, 3.5f, .22f); kit.Shake(.25f);
                    m.Lunge = .25f; m.LungeFull = .25f;
                }
                if (m.Rush <= 0)
                {
                    m.Rush = 0; m.RushHit = false;
                    if (m.Chain > 1) { --m.Chain; begin(EagleSwoop, .55f); m.Look = Looks(Pose::Swoop); m.Windup = m.WindupFull = .55f; kit.RingEffect({her.x, herGround() + .05f, her.z}, 2.6f, yellow, .55f); }
                    else { m.Chain = 0; circle(); }
                }
            }
            break;
        }
        case EagleDive:
        {   // up over its mark, a moment there, and down onto it
            const float fall = .35f, hang = .25f, rise = m.FlightFull - fall - hang, t = m.FlightT;
            m.HoverShare = 1 - .75f * Smooth(t, rise, m.FlightFull);
            XMFLOAT3 back = Sub(m.DiveFrom, m.Aim); back.y = 0;
            back = LenXZ(back) > .5f ? Mul(Norm(back), 5.f) : XMFLOAT3{0, 0, 5.f};
            const XMFLOAT3 over{m.Aim.x + back.x, m.Aim.y + EagleDiveHigh, m.Aim.z + back.z};
            if (t < rise)
            {
                const float f = Smooth(t, 0, rise);
                at = {m.DiveFrom.x + (over.x - m.DiveFrom.x) * f, 0, m.DiveFrom.z + (over.z - m.DiveFrom.z) * f};
                m.FlyY = m.DiveFrom.y + (over.y - m.DiveFrom.y) * f;
                m.Perch = std::max(0.f, m.Perch - 4 * dt);
                m.Windup = rise + hang - t; m.WindupFull = rise + hang;
            }
            else if (t < rise + hang) { at = {over.x, 0, over.z}; m.FlyY = over.y; m.Windup = rise + hang - t; }
            else
            {
                const float f = std::min(1.f, (t - rise - hang) / fall);
                at = {over.x + (m.Aim.x - over.x) * f, 0, over.z + (m.Aim.z - over.z) * f};
                m.FlyY = over.y + (m.Aim.y - over.y) * f * f;
                m.Windup = -1; m.Rush = m.RushFull = .01f;   // (wings swept back through its fall: LookOf)
            }
            face(t < rise ? Sub(her, e.Pos) : Sub(m.Aim, XMFLOAT3{over.x, 0, over.z}), MonsterTurnRate * 2);
            if (t >= m.FlightFull)
            {   // it strikes the ground
                m.Rush = 0; at = {m.Aim.x, 0, m.Aim.z}; m.FlyY = m.Aim.y;
                const XMFLOAT3 there{m.Aim.x, m.Aim.y + .5f, m.Aim.z};
                kit.RingEffect({m.Aim.x, m.Aim.y + .05f, m.Aim.z}, 4.6f, white, .5f);
                kit.Effect(there, def.Color, 50, 9.f, .35f); kit.Shake(.4f);
                Sound::Play("combat/blow", 1.f, .1f);
                if (alive && LenXZ(Sub(her, m.Aim)) < 3.6f && her.y < m.Aim.y + 2.5f && !kit.Blocks(world, there))
                    kit.Hurt(world, combat, std::max(1, static_cast<int>(static_cast<float>(blow) * 1.4f)), &there);
                m.Look = Looks(Pose::Swoop); m.Strikes(.4f);
                m.Ground = m.Aim.y; m.HoverShare = 0;
                if (fury >= 1 && m.DiveLands) feathersRound(10, 8.f, .7f);
                const bool chained = m.Chain > 1;
                if (chained) { --m.Chain; start(EagleDive); }
                else if (m.DiveLands) { m.Perch = 1; down(fury == 2 ? 5.2f : EagleDownSeconds); }
                else { m.Chain = 0; circle(); }
            }
            break;
        }
        case EagleDown:
        {   // down on the ground, winded, its wings folded: it hops at her and strikes with its talons
            m.Perch = std::min(1.f, m.Perch + 4 * dt); m.HoverShare = 0;
            const float floor = mMountain ? MountainGroundAt(at.x, at.z, m.FlyY) : GroundAt(at.x, at.z, m.Index);
            m.FlyY += std::clamp(floor - m.FlyY, -9.f * dt, 6.f * dt);
            const float strike = def.Reach + def.Radius;
            if (m.Windup >= 0)
            {
                m.Windup -= dt;
                if (m.Windup < 0)
                {
                    if (m.Look == Looks(Pose::Gust)) feathersRound(12, 7.5f, .8f);   // its wings beaten
                    else if (alive && distance < strike + .4f && !kit.Blocks(world, e.Pos))
                    {
                        kit.Hurt(world, combat, blow, &e.Pos);
                        kit.Effect(chest, red, 16, 3.f, .2f);
                    }
                    m.Strikes(.3f); m.Cooldown = 1.1f + .5f * Random();
                }
            }
            else
            {
                if (distance > strike - .5f && alive)
                {   // a few hops at her
                    XMFLOAT3 step = Sub(her, e.Pos); step.y = 0;
                    const float move = std::min(distance - (strike - .8f), 2.4f * dt);
                    if (move > 0) at = Add(at, Mul(Norm(step), move));
                }
                m.Cooldown -= dt;
                if (m.Cooldown <= 0 && alive && m.FlightT < m.FlightFull - .8f)
                {
                    const bool wings = fury >= 1 && !m.Once && m.FlightT > m.FlightFull * .4f;
                    if (wings || distance < strike)
                    {
                        if (wings) m.Once = true;   // (its wings once while down)
                        m.Look = Looks(wings ? Pose::Gust : Pose::Swing); m.Mirror = Random() < .5f;
                        m.Windup = m.WindupFull = wings ? .7f : .75f;
                        kit.RingEffect({e.Pos.x, m.Ground + .05f, e.Pos.z}, wings ? def.Radius * 2.6f : strike, wings ? yellow : red, m.Windup);
                        Sound::Play("creatures/attack", .8f, .15f);
                    }
                }
            }
            face(Sub(her, e.Pos), MonsterTurnRate * .8f);
            if (m.FlightT > m.FlightFull && m.Windup < 0) { begin(EagleRise, 1.6f); }
            break;
        }
        case EagleStorm:
        {   // high over her: marks round her, and feathers come down on them (in its fury, twice)
            m.Perch = std::max(0.f, m.Perch - 2.5f * dt); m.HoverShare = 1;
            flyTo(at, level + EagleCircleAir + 2.f, 0, 5.f);
            face(Sub(her, e.Pos), MonsterTurnRate);
            if (m.Windup >= 0) { m.Windup -= dt; if (m.Windup < 0) m.Strikes(.4f); }
            for (int wave = 0; wave < (fury == 2 ? 2 : 1); ++wave)
            {
                const float marked = .4f + 1.8f * static_cast<float>(wave), falls = marked + 1.4f;
                const int count = fury == 2 ? 6 : 4;
                if (m.FlightT >= marked && m.FlightT - dt < marked)
                {
                    m.MarkCount = count;
                    for (int k = 0; k < count; ++k)
                    {
                        XMFLOAT3 mark{her.x + mPlayerVelocity.x * .5f, herGround(), her.z + mPlayerVelocity.z * .5f};
                        if (k > 0)
                        {
                            const float a = 2 * Pi * (static_cast<float>(k) / static_cast<float>(count - 1) + .2f * Random()), r = 3.f + 4.f * Random();
                            mark.x += std::sin(a) * r; mark.z += std::cos(a) * r;
                            if (mMountain) mark.y = MountainGroundAt(mark.x, mark.z, mark.y);
                        }
                        m.Marks[k] = mark;
                        kit.RingEffect({mark.x, mark.y + .05f, mark.z}, 2.4f, red, falls - marked);
                    }
                }
                if (m.FlightT >= falls - .45f && m.FlightT - dt < falls - .45f)
                    for (int k = 0; k < m.MarkCount; ++k) kit.Effect(Add(m.Marks[k], {0, 6.f, 0}), white, 14, 2.f, .3f);   // (they come down)
                if (m.FlightT >= falls && m.FlightT - dt < falls)
                {
                    bool struck = false;
                    for (int k = 0; k < m.MarkCount; ++k)
                    {
                        const XMFLOAT3 mark = m.Marks[k];
                        kit.Effect(Add(mark, {0, .5f, 0}), white, 26, 6.f, .3f);
                        kit.RingEffect({mark.x, mark.y + .05f, mark.z}, 2.8f, white, .4f);
                        if (!struck && alive && LenXZ(Sub(her, mark)) < 2.5f && her.y < mark.y + 3.f && !kit.Blocks(world, Add(mark, {0, 6.f, 0})))
                        {
                            struck = true;
                            kit.Hurt(world, combat, std::max(1, static_cast<int>(static_cast<float>(blow) * .9f)), &mark);
                        }
                    }
                    kit.Shake(.3f); Sound::Play("combat/blow", .9f, .15f);
                }
            }
            if (m.FlightT > m.FlightFull) { m.MarkCount = 0; circle(); }
            break;
        }
        case EagleFan:
        {   // it hangs before her and throws its wings forward: a wide fan of feathers (hurt, two)
            m.Perch = std::max(0.f, m.Perch - 2.5f * dt); m.HoverShare = 1;
            flyTo(at, level + EagleCircleAir - 1.f, 0, 4.f);
            face(Sub(her, e.Pos), MonsterTurnRate * 1.5f);
            const auto fan = [&]()
            {
                const XMFLOAT3 from = body();
                const float base = std::atan2(chest.x - from.x, chest.z - from.z), along = std::max(1.f, LenXZ(Sub(chest, from)));
                for (int k = 0; k < 9; ++k) shoot(from, base + static_cast<float>(k - 4) * .22f, 12.f, (chest.y - from.y) / along, 2.4f);
                m.Strikes(.35f); Sound::Play("nyxara/wing", 1.f, .1f);
            };
            if (m.Windup >= 0) { m.Windup -= dt; if (m.Windup < 0) fan(); }
            if (fury >= 1 && m.FlightT >= 1.2f && m.FlightT - dt < 1.2f) fan();
            if (m.FlightT > m.FlightFull) circle();
            break;
        }
        default: circle(); break;
        }

        // where it is now: its ground (in flight, the ground under it; down, the ground it stands on) and its height
        keepOff(at);
        if (m.Flight == EagleDown || m.Perch > .5f)
        {
            m.Ground = mMountain ? MountainGroundAt(at.x, at.z, std::max(m.Ground, m.FlyY - .5f)) : GroundAt(at.x, at.z, m.Index);
            m.FlyY = std::max(m.FlyY, m.Ground);
        }
        else
        {
            m.Ground = EagleFloor(at.x, at.z, level, m.Index);
            m.FlyY = std::max(m.FlyY, m.Ground + (m.Flight == EagleSwoop || m.Flight == EagleDive ? 0.f : 1.5f));
        }
        m.Air = m.FlyY - m.Ground;
        m.Moving = LenXZ(Sub(at, was)) / std::max(dt, 1e-4f);
        Head(m.Heading, Sub(at, was), e.Yaw, dt);
        if (!mMountain) m.Index = Nearest(at.x, at.z, m.Index, 30);
        e.Pos = {at.x, m.FlyY + 1.3f, at.z};
        e.Push = {}; e.Lift = 0; e.LiftVel = 0;
    }

    // ================================================================ how the creatures fight and go (2026-11-20)
    float Journey::LegLength(int kind) const
    {   // m from its hips to its soles (two-legged: from its rig; the rest: a share of its height)
        const KindDef& def = Kinds[kind];
        if (kind < static_cast<int>(mModels.size()) && mModels[kind].Rig.Kind == CreatureRig::Type::Biped)
        {
            const Model& model = mModels[kind];
            const float scale = def.Height / std::max(model.Max.y - model.Min.y, 1e-4f);
            const float hips = std::max(model.Rig.Pivot[CreatureRig::LegL].y, model.Rig.Pivot[CreatureRig::LegR].y);
            const float leg = (hips - model.Min.y) * scale;
            if (leg > .1f * def.Height && leg < .7f * def.Height) return leg;
        }
        return def.Height * .4f;
    }

    float Journey::StrideRate(int kind, float speed) const
    {   // radians of its legs' phase a second at this speed: a step (pi) carries it as far as its legs reach, swinging .55
        // rad each way at a full walk and less as it goes slower (CreatureRig), so the foot it stands on does not slide
        const float walk = std::clamp(speed / std::max(Kinds[kind].Speed, .1f), .2f, 1.f);
        return speed / (.35f * LegLength(kind) * walk);
    }

    void Journey::ChooseBlow(int slot, float gap)
    {   // one of its blows in reach, by weight (those for her close in under it only when she is), now and then with its
        // other arm (the Kudiani's staff is in her left hand)
        Monster& m = mMonsters[slot];
        const StyleDef& style = Styles[m.Kind];
        float total = 0;
        for (const auto& b : style.Blows)
            if (b.Weight > 0 && (!b.Close || gap < CloseIn)) total += b.Weight;
        float pick = Random() * total;
        m.Move = MoveSwing; m.Look = Looks(Pose::Swing);
        for (const auto& b : style.Blows)
        {
            if (b.Weight <= 0 || (b.Close && gap >= CloseIn)) continue;
            m.Move = b.Move; m.Look = Looks(b.Look);
            pick -= b.Weight;
            if (pick <= 0) break;
        }
        m.Mirror = m.Kind == Kudiani || ((m.Move == MoveSwing || m.Move == MoveSweep || m.Move == MoveStamp) && Random() < .4f);
    }

    void Journey::BeginMove(int slot, int move, const WorldState& world)
    {   // its wind-up, and what she sees of it coming: a ring where it will land (a light blow's red; a heavy one's, or one
        // all round it, yellow); a move from afar, a yellow ring round its feet; a marked one, a red ring where she stands
        auto& kit = GetNyxaraKit();
        Monster& m = mMonsters[slot];
        const auto& e = kit.Enemies()[slot];
        const KindDef& def = Kinds[m.Kind];
        const MoveDef& mv = Moves[move];
        const XMFLOAT3 feet{e.Pos.x, m.Ground + .05f, e.Pos.z};
        const XMFLOAT4 red{1.f, .35f, .25f, 1}, yellow{1.f, .72f, .15f, 1};
        m.Move = move; m.Blow = move == MoveHeavy ? 1 : move == MoveQuick ? 2 : 0;
        if (mv.Look >= 0) { m.Look = mv.Look; m.Mirror = false; }
        m.Windup = m.WindupFull = mv.Seconds > 0 ? mv.Seconds : def.Windup * mv.Windup;
        switch (move)
        {
        case MoveSwing: case MoveQuick: kit.RingEffect(feet, def.Reach + def.Radius, red, m.Windup); break;
        case MoveHeavy: case MoveSweep: case MovePound: case MoveStamp: kit.RingEffect(feet, Lands(m.Kind, move), yellow, m.Windup); break;
        case MoveCurse: case MoveRear: case MoveLeapSlam:
        {   // where she will be when it comes
            const XMFLOAT3 her = world.MainPlayer.Position;
            m.Aim = {her.x + mPlayerVelocity.x * .35f, her.y, her.z + mPlayerVelocity.z * .35f};
            kit.RingEffect({m.Aim.x, m.Aim.y + .05f, m.Aim.z}, mv.Reach, red, m.Windup + (move == MoveLeapSlam ? LeapSlamSeconds : 0.f));
            break;
        }
        case MoveCharge: case MovePounce: case MoveSwoop: kit.RingEffect(feet, def.Radius * 2 + 1, yellow, m.Windup); break;
        default: kit.RingEffect(feet, def.Radius * 2 + .6f, def.Color, m.Windup); break;   // its fire, its cry, its spray, its gust
        }
        Sound::Play(move == MoveShriek || move == MoveNova || move == MoveRear ? "creatures/growl" : "creatures/attack",
                    move == MoveSwing || move == MoveQuick ? .6f : .8f, .2f);
    }

    void Journey::EndWindup(int slot, WorldState& world, CombatSystem& combat, float distance, bool overhead, float damageScale, bool alive)
    {   // what its move does as its wind-up ends
        auto& kit = GetNyxaraKit();
        Monster& m = mMonsters[slot];
        const auto& e = kit.Enemies()[slot];
        const KindDef& def = Kinds[m.Kind];
        const StyleDef& style = Styles[m.Kind];
        const int move = m.Move;
        const MoveDef& mv = Moves[move];
        const XMFLOAT3 herFeet = world.MainPlayer.Position, chest = Add(herFeet, {0, 1.2f, 0});
        XMFLOAT3 to = Sub(herFeet, e.Pos); to.y = 0;
        const XMFLOAT3 dir = Norm(to);
        const int damage = std::max(1, static_cast<int>(static_cast<float>(def.Damage) * damageScale * mv.Damage));
        const int orb = std::max(1, static_cast<int>(static_cast<float>(def.OrbDamage > 0 ? def.OrbDamage : def.Damage) * damageScale));
        const auto shoot = [&](XMFLOAT3 from, float angle, float speed, float rise, float life, XMFLOAT4 colour)
        {   // (in the lab's show, harmless)
            kit.SpawnOrb(from, {std::sin(angle) * speed, rise, std::cos(angle) * speed}, mShowHarmless ? 0 : orb, colour, life);
        };
        m.Strikes(mv.After);
        m.Blow = 0;
        switch (move)
        {
        case MoveSwing: case MoveHeavy: case MoveQuick: case MoveSweep: case MovePound: case MoveStamp:
        {   // a blow: she is within its reach and before it (a blow all round it: anywhere; one into the ground she may
            // jump over)
            const bool heavy = move != MoveSwing && move != MoveQuick;
            const float lands = Lands(m.Kind, move);
            m.Cooldown = def.Cooldown * MonsterAttackPace * Collection::CreaturePace(mCollection) * (.85f + .3f * Random()) * (heavy ? 1.25f : 1.f);
            const XMFLOAT3 faces{std::sin(e.Yaw), 0, std::cos(e.Yaw)};
            const bool before = mv.Arc >= 360 || distance < def.Radius + .6f || dir.x * faces.x + dir.z * faces.z >= std::cos(mv.Arc * .5f * Pi / 180);
            if (distance < lands && alive && !overhead && before && !(mv.Round && kit.Airborne()))
            {
                if (kit.Blocks(world, e.Pos)) { if (!def.Boss) m.Round = RoundGuardSeconds; }   // her guard is up: go round it
                else
                {
                    kit.Hurt(world, combat, damage, &e.Pos);
                    kit.Effect(chest, {1.f, .3f, .25f, 1}, heavy ? 22 : 10, 3.f, .2f); kit.Shake(def.Damage > 12 || heavy ? .22f : .1f);
                }
            }
            if (def.Radius > 1.2f || heavy) kit.RingEffect({e.Pos.x, m.Ground + .05f, e.Pos.z}, lands, def.Color, .45f);
            if (mv.Round)
            {   // the ground takes it
                kit.Effect({e.Pos.x, m.Ground + .3f, e.Pos.z}, def.Color, 24, 5.f, .3f); kit.Shake(.18f);
                Sound::Play("combat/blow", .7f, .15f);
            }
            if (!def.Boss && move == MoveSwing && alive)
            {
                if (def.Windup < QuickWindup && distance < lands + 1.5f && Random() < FollowUpChance)
                {   // quick creatures strike twice, the second time with the other arm
                    m.Move = MoveQuick; m.Blow = 2; m.Mirror = !m.Mirror;
                    m.Windup = m.WindupFull = def.Windup * FollowUpWindup;
                    kit.RingEffect({e.Pos.x, m.Ground + .05f, e.Pos.z}, def.Reach + def.Radius, {1.f, .35f, .25f, 1}, m.Windup);
                }
                else if ((style.Evade.How == Dodge::SideHop || style.Evade.How == Dodge::BackHop) && def.Keep == 0)
                    BeginEvade(slot, to, 1);   // small ones strike and spring back out of her reach
            }
            break;
        }
        case MoveCharge:
        {   // the rush: straight through where she will be
            const float speed = def.Speed * (def.Boss ? 1.f : MonsterSpeedScale) * 3.2f;
            XMFLOAT3 aim = Add(to, Mul(mPlayerVelocity, .25f)); aim.y = 0;
            m.HopDir = LenXZ(aim) > .3f ? Norm(aim) : dir;
            m.RushSpeed = speed; m.Rush = m.RushFull = std::clamp((LenXZ(aim) + 2.5f) / speed, .3f, 1.1f); m.RushHit = false;
            m.Lunge = 0;   // (its blow is seen as the rush ends)
            kit.Effect({e.Pos.x, m.Ground + .3f, e.Pos.z}, def.Color, 16, 3.f, .25f);
            break;
        }
        case MovePounce:
        {   // a leap at where she will be, claws first; it comes down just before her
            XMFLOAT3 mark = Add(to, Mul(mPlayerVelocity, PounceSeconds * .6f)); mark.y = 0;
            m.HopDir = LenXZ(mark) > .2f ? Norm(mark) : dir;
            m.Leap = m.LeapFull = PounceSeconds; m.LeapMove = MovePounce; m.LeapHit = false;
            m.LeapHigh = .4f + .3f * def.Height; m.LeapSpeed = std::max(0.f, LenXZ(mark) - def.Radius - .3f) / PounceSeconds;
            m.Lunge = 0;
            break;
        }
        case MoveLeapSlam:
        {   // up, and down onto its mark (it strikes as it lands: UpdateMonsters)
            XMFLOAT3 mark = Sub(m.Aim, e.Pos); mark.y = 0;
            m.HopDir = LenXZ(mark) > .2f ? Norm(mark) : dir;
            m.Leap = m.LeapFull = LeapSlamSeconds; m.LeapMove = MoveLeapSlam; m.LeapHit = true;
            m.LeapHigh = 2.f + .25f * def.Height; m.LeapSpeed = LenXZ(mark) / LeapSlamSeconds;
            m.Lunge = 0;
            kit.Shake(.15f); Sound::Play("creatures/growl", .9f, .1f);
            break;
        }
        case MoveCurse: case MoveRear:
        {   // the marked ground bursts
            m.Cooldown = std::max(m.Cooldown, .8f);
            kit.Effect(Add(m.Aim, {0, .6f, 0}), def.Color, 40, 7.f, .3f); kit.Shake(move == MoveRear ? .35f : .15f);
            kit.RingEffect({m.Aim.x, m.Aim.y + .05f, m.Aim.z}, mv.Reach * 1.3f, def.Color, .5f);
            Sound::Play("combat/blow", .8f, .15f);
            if (alive && LenXZ(Sub(herFeet, m.Aim)) < mv.Reach && !kit.Airborne() && !kit.Blocks(world, e.Pos)) kit.Hurt(world, combat, damage, &m.Aim);
            break;
        }
        case MoveShriek:
        {   // a ring of cold round it; then it glides back from her
            const XMFLOAT3 from{e.Pos.x, m.Ground + m.Air + def.Height * .5f, e.Pos.z};
            for (int k = 0; k < 8; ++k) shoot(from, 2 * Pi * static_cast<float>(k) / 8, 5.f, 0, 1.5f, def.Color);
            kit.RingEffect({e.Pos.x, m.Ground + .05f, e.Pos.z}, def.Radius * 3 + 1, def.Color, .5f);
            BeginEvade(slot, to, 1);
            break;
        }
        case MoveBreath:
        {   // a short fan of fire at her
            const XMFLOAT3 from{e.Pos.x + dir.x * def.Radius, m.Ground + def.Height * .8f, e.Pos.z + dir.z * def.Radius};
            const float base = std::atan2(dir.x, dir.z), fall = (chest.y - from.y) / std::max(distance, 1.f);
            for (int k = 0; k < 5; ++k) shoot(from, base + static_cast<float>(k - 2) * .2f, 11.f, fall * 11.f, .8f, def.Color);
            kit.Effect(from, def.Color, 18, 4.f, .25f);
            break;
        }
        case MoveNova:
        {   // a ring of fire round itself
            const XMFLOAT3 from = Add(e.Pos, {0, def.Height * .25f, 0});
            for (int k = 0; k < KajiNovaOrbs; ++k) shoot(from, 2 * Pi * static_cast<float>(k) / KajiNovaOrbs, 6.f, 0, 2.4f, def.Color);
            kit.RingEffect({e.Pos.x, m.Ground + .05f, e.Pos.z}, def.Radius * 3, def.Color, .5f);
            kit.Shake(.12f);
            break;
        }
        case MoveSpray: m.Emit = m.EmitFull = .8f; m.Emitted = 0; m.Lunge = 0; m.Mirror = Random() < .5f; break;   // (its orbs go out as its head sweeps: UpdateMonsters)
        case MoveGust:
        {   // a wide fan of feathers at her
            const XMFLOAT3 from{e.Pos.x, m.Ground + std::max(0.f, def.Hover) + def.Height * .4f, e.Pos.z};
            const float base = std::atan2(dir.x, dir.z), fall = (chest.y - from.y) / std::max(distance, 1.f);
            for (int k = 0; k < 9; ++k) shoot(from, base + static_cast<float>(k - 4) * .24f, 12.f, fall * 12.f, 2.2f, {.92f, .95f, 1.f, 1});
            Sound::Play("nyxara/wing", 1.f, .1f);
            break;
        }
        case MoveSwoop:
        {   // low through where she is, and on beyond her
            m.HopDir = dir; m.RushSpeed = 17.f; m.Rush = m.RushFull = std::clamp((distance + 9.f) / 17.f, .6f, 2.2f); m.RushHit = false;
            m.Lunge = 0;
            Sound::Play("nyxara/wing", 1.f, .1f);
            break;
        }
        default: break;
        }
    }

    void Journey::BeginEvade(int slot, const XMFLOAT3& toHer, int way, bool counter)
    {   // its dodge, as its kind dodges: aside (way 0 either way, 2 its right, 3 its left) or back (1); a blow it was
        // winding up is given up; counter: out of her blow's way it strikes back at once
        auto& kit = GetNyxaraKit();
        Monster& m = mMonsters[slot];
        const auto& e = kit.Enemies()[slot];
        const StyleDef& style = Styles[m.Kind];
        if (style.Evade.How == Dodge::None) return;
        const XMFLOAT3 flat{toHer.x, 0, toHer.z};
        const XMFLOAT3 dir = LenXZ(flat) > 1e-3f ? Norm(flat) : XMFLOAT3{std::sin(e.Yaw), 0, std::cos(e.Yaw)}, right{dir.z, 0, -dir.x};
        m.EvadeHow = static_cast<int>(style.Evade.How);
        m.Evade = m.EvadeFull = style.Evade.Seconds; m.EvadeMetres = style.Evade.Metres; m.EvadeMoved = false; m.EvadeIn = -1;
        m.EvadeCounter = counter;
        m.EvadeSide = way == 1 ? 0.f : way == 2 ? 1.f : way == 3 ? -1.f : Random() < .5f ? -1.f : 1.f;
        m.HopDir = way == 1 ? Mul(dir, -1.f) : Norm(Add(Mul(right, m.EvadeSide), Mul(dir, -.35f)));
        m.Windup = -1; m.Blow = 0;
        if (style.Evade.How == Dodge::FlameStep) kit.Effect(Add(e.Pos, {0, .4f, 0}), Kinds[m.Kind].Color, 26, 3.5f, .3f);
        if (style.Evade.How == Dodge::Glide || style.Evade.How == Dodge::AirStrafe) Sound::Play("nyxara/wing", .5f, .2f);
    }

    XMFLOAT3 Journey::EvadeStep(int slot, float dt)
    {   // its dodge under way: the step it takes this frame (m/s), gentle at its start and end; a step through fire all at
        // once, halfway, while it is hidden; as it ends, those that strike back may strike at once
        auto& kit = GetNyxaraKit();
        Monster& m = mMonsters[slot];
        const auto& e = kit.Enemies()[slot];
        if (m.Evade <= 0 || m.EvadeFull <= 0) return {0, 0, 0};
        const float was = 1 - m.Evade / m.EvadeFull;
        m.Evade = std::max(0.f, m.Evade - dt);
        const float now = 1 - m.Evade / m.EvadeFull;
        const auto gone = [](float at) { return at - std::sin(2 * Pi * at) / (2 * Pi); };   // the share of its way gone by then
        float share = gone(now) - gone(was);
        if (m.EvadeHow == static_cast<int>(Dodge::FlameStep))
        {
            share = 0;
            if (!m.EvadeMoved && now >= .5f)
            {
                share = 1; m.EvadeMoved = true;
                const XMFLOAT3 there = Add(e.Pos, Mul(m.HopDir, m.EvadeMetres));
                kit.Effect(Add(there, {0, .4f, 0}), Kinds[m.Kind].Color, 26, 3.5f, .3f);
                kit.RingEffect({there.x, m.Ground + .05f, there.z}, Kinds[m.Kind].Radius * 2 + .5f, Kinds[m.Kind].Color, .4f);
            }
        }
        if (m.Evade <= 0 && m.EvadeCounter) m.Cooldown = std::min(m.Cooldown, .05f);
        return Mul(m.HopDir, m.EvadeMetres * share / std::max(dt, 1e-4f));
    }

    Journey::Look Journey::LookOf(int slot) const
    {   // its pose (CreatureRig) and how its whole body moves with it, for the road's drawing and the creature stations'
        const Monster& m = mMonsters[slot];
        const auto& e = GetNyxaraKit().Enemies()[slot];
        const KindDef& def = Kinds[m.Kind];
        Look look;
        CreaturePose& pose = look.Pose;
        float walk = std::min(1.f, m.Moving / std::max(def.Speed, .1f));
        // running: from its own speed to 1.8 times it (it chases her at 1.2 times, sprints at nearly twice); in a charge
        // only half (its charge has its own lean)
        pose.Run = std::clamp((m.Moving / std::max(def.Speed, .1f) - 1) / .8f, 0.f, 1.f) * (m.Rush > 0 ? .5f : 1.f);
        pose.Gait = Styles[m.Kind].Gait;
        pose.Stride = m.Stride; pose.Heading = m.Heading; pose.Time = m.Phase;
        pose.Attack = static_cast<CreatureRig::Attack>(m.Look); pose.Mirror = m.Mirror;
        pose.Struck = static_cast<CreatureRig::Attack>(m.Struck); pose.StruckMirror = m.StruckMirror;
        if (!m.Dying)
        {
            if (m.Windup >= 0) pose.Windup = 1 - m.Windup / std::max(m.WindupFull, .01f);
            else if (m.Slam > 0) pose.Windup = 1 - m.Slam / SlamSeconds;
            else if (m.Rush > 0) { pose.Windup = 1; pose.Action = 1 - m.Rush / std::max(m.RushFull, .01f); }
            else if (m.Leap > 0)
            {   // in the air: its legs do not step, and its feet are not kept on the ground (CreatureRig)
                pose.Windup = 1; pose.Action = 1 - m.Leap / std::max(m.LeapFull, .01f);
                walk = 0; pose.Air = std::sin(Pi * pose.Action);
            }
            else if (m.Emit > 0) { pose.Windup = 1; pose.Action = 1 - m.Emit / std::max(m.EmitFull, .01f); }
            else if (m.Stage >= 100)
            {   // the Eagle's dive: its wings folded, up, and down onto its mark (UpdateMonsters carries it there)
                const float t = 1 - std::clamp(m.Special, 0.f, 1.f);
                pose.Attack = Pose::Swoop; pose.Mirror = false; pose.Windup = 1; pose.Action = t;
                look.Rise = DiveRise * (t < .35f ? Smooth(t, 0, .35f) : 1 - Smooth(t, .35f, 1));
                look.Hover = 1 - .8f * Smooth(t, .35f, 1);
            }
            else if (def.Boss && m.Calm == 0 && m.Special > 0 && m.Special < BossBrace && m.Lunge <= 0 && m.Evade <= 0)
            {   // a boss gathers itself for its own blow (UpdateBoss)
                pose.Attack = BossPose(m.Kind, m.Stage); pose.Mirror = false; pose.Windup = 1 - m.Special / BossBrace;
            }
            pose.Strike = std::min(1.f, m.Lunge / std::max(m.LungeFull, .05f));
            pose.Recoil = std::min(1.f, e.Flash / .16f);
            pose.Ready = m.Ready;
            if (m.Evade > 0)
            {   // its dodge: its pose, and its whole body (a hop's arc, banking; a Kaji hidden in its fire); its legs
                // step no more through it (a hop is off the ground)
                pose.Dodge = static_cast<CreatureRig::Dodge>(m.EvadeHow); pose.EvadeSide = m.EvadeSide;
                pose.Evade = 1 - m.Evade / std::max(m.EvadeFull, .01f);
                const float h = std::sin(Pi * pose.Evade);
                walk *= 1 - h;
                switch (pose.Dodge)
                {
                case Dodge::SideHop: look.Lift = .18f * def.Height * h; look.Roll = -.08f * h * m.EvadeSide; pose.Air = h; break;
                case Dodge::BackHop: look.Lift = .14f * def.Height * h; look.Pitch = -.10f * h; pose.Air = h; break;
                case Dodge::Glide: look.Roll = -.15f * h * m.EvadeSide; look.Pitch = std::abs(m.EvadeSide) < .5f ? -.12f * h : 0.f; break;
                case Dodge::FlameStep: look.Hidden = pose.Evade > .35f && pose.Evade < .65f; break;
                case Dodge::AirStrafe: look.Roll = -.30f * h * (m.EvadeSide < 0 ? -1.f : 1.f); break;
                default: break;
                }
            }
            pose.Turn = std::clamp(m.Turning / 3.f, -1.f, 1.f) * (1 - walk) * (pose.Air > 0 ? 0.f : 1.f);
        }
        pose.Walk = m.Dying ? 0.f : walk;
        // how much of a blow's lunge its whole body follows: none for one into the ground at its feet or all round it
        switch (pose.Attack)
        {
        case Pose::Pound: case Pose::Stamp: case Pose::Roar: case Pose::Shriek: case Pose::Curse: case Pose::Spray: case Pose::Gust: case Pose::Swoop:
            look.Forward = 0; break;
        case Pose::Sweep: case Pose::Throw: case Pose::Rear: look.Forward = .4f; break;
        default: break;
        }
        const auto type = m.Kind < static_cast<int>(mModels.size()) ? mModels[m.Kind].Rig.Kind : CreatureRig::Type::None;
        if (type == CreatureRig::Type::Winged) look.Roll += std::clamp(-m.Turning * .10f, -.35f, .35f);   // it banks into its turns
        if (type == CreatureRig::Type::Serpent) look.Yaw = .10f * walk * std::sin(m.Stride);                // it winds as it goes
        if (m.Kind == Eagle && !m.Dying)
        {   // its own fight (UpdateEagle): down on the ground, its wings folded; in flight its hover drawn, less of it low
            // through a swoop or onto its mark; through a swoop and a dive its wings swept back
            pose.Perch = m.Perch; pose.Air = 1 - m.Perch;
            look.Hover = (1 - m.Perch) * m.HoverShare; look.Rise = 0;
            if (m.Perch > .5f && m.Moving > .2f) look.Lift = .35f * std::abs(std::sin(m.Phase * 7.f));   // (it hops along)
            if (m.Flight == EagleSwoop || m.Flight == EagleDive) look.Pitch += m.Rush > 0 ? .35f : 0.f;                   // (head down, through)
            return look;
        }
        if (m.Move == MoveSwoop && !m.Dying && m.Stage < 100)
        {   // low through where she is (and up again after it, as after its dive)
            const float low = m.Windup >= 0 ? pose.Windup : m.Rush > 0 ? 1.f : pose.Strike;
            look.Hover = 1 - .8f * low;
        }
        return look;
    }

    void Journey::UpdateMonsters(WorldState& world, CombatSystem& combat, float dt)
    {
        auto& kit = GetNyxaraKit();
        auto& enemies = kit.Enemies();
        const auto& player = world.MainPlayer;
        const XMFLOAT3 chest = Add(player.Position, {0, 1.2f, 0});
        const bool alive = combat.PlayerActionsAllowed() && !mShowHarmless;   // (the lab's show: nothing of theirs touches her)
        const int count = static_cast<int>(mMonsters.size());
        const Arena* arena = mFighting && mArenasCleared < static_cast<int>(mArenas.size()) ? &mArenas[mArenasCleared] : nullptr;

        {   // her velocity, smoothed; a jump in position (respawn, checkpoint) is not movement
            XMFLOAT3 step = Sub(player.Position, mPlayerLast); step.y = 0;
            const XMFLOAT3 now = dt > 1e-4f && LenXZ(step) < 3.f ? Mul(step, 1 / dt) : XMFLOAT3{0, 0, 0};
            const float blend = std::min(1.f, dt * 8);
            mPlayerVelocity = Add(Mul(mPlayerVelocity, 1 - blend), Mul(now, blend));
            mPlayerLast = player.Position;
        }
        int windingUp = 0;   // ordinary creatures in the middle of a blow
        int pack = 0;        // creatures alive
        for (int i = 0; i < count; ++i)
            if (mMonsters[i].Active && !mMonsters[i].Dying && mMonsters[i].Kind < ChestKind) ++pack;
        const XMFLOAT3 facing{std::sin(player.Yaw), 0, std::cos(player.Yaw)};
        for (int i = 0; i < count; ++i)
            if (mMonsters[i].Active && !mMonsters[i].Dying && mMonsters[i].Kind < ChestKind && mMonsters[i].Windup >= 0 && !Kinds[mMonsters[i].Kind].Boss) ++windingUp;

        for (int i = 0; i < count; ++i)
        {
            Monster& m = mMonsters[i];
            if (!m.Active) continue;
            auto& e = enemies[i];
            if (m.Dying)
            {
                m.Death -= dt;
                if (m.Death <= 0) Release(i);
                continue;
            }
            if (!e.Alive) { if (!mMountain) OnDeath(i, world, combat); continue; }   // (the mountain's dead: UpdateMountain)
            m.Spawn = std::min(1.f, m.Spawn + dt * 2.2f);
            m.Phase += dt;
            m.Lunge = std::max(0.f, m.Lunge - dt);
            {   // how it goes (2026-11-20): its legs step as far as it has gone, or round on the spot as it turns; its
                // fighting stance comes up as it is awake and near her
                const float turned = std::remainder(e.Yaw - m.LastYaw, 2 * Pi); m.LastYaw = e.Yaw;
                m.Turning += (std::clamp(turned / std::max(dt, 1e-4f), -6.f, 6.f) - m.Turning) * std::min(1.f, dt * 10);
                const float spin = std::abs(m.Turning) * Kinds[m.Kind].Radius * .8f;   // (stepping round on the spot)
                const float aside = 1 + (Shorter(m.Heading) - 1) * m.Moving / std::max(m.Moving + spin, 1e-4f);
                if (m.Kind < ChestKind) m.Stride += dt * StrideRate(m.Kind, m.Moving + spin) * aside;
                const bool close = m.Calm == 0 && e.Doom <= 0 && LenXZ(Sub(player.Position, e.Pos)) < 14.f;
                m.Ready += ((close ? 1.f : 0.f) - m.Ready) * std::min(1.f, dt * 3);
            }
            if (m.Calm > 0) continue;   // on the mountain, waiting at its place or going home (UpdateMountain moves it)
            if (m.Kind == ChestKind || m.Kind == ChainKind || m.Kind == LinkKind) continue;
            const KindDef& def = Kinds[m.Kind];
            const float damageScale = DamageTaken() * (1 + StageDamageGrowth * static_cast<float>(mSamples[m.Index].Stage)) * Collection::DamageFrom(mCollection, m.Kind);
            e.Weak = Collection::DamageTo(mCollection, m.Kind);
            if ((e.Pinned || e.Hold > 0) && m.Stage < 100)
            {   // her swords are in it, or she holds it (NyxaraKit): whatever it was doing is over, and it waits
                m.Windup = -1; m.Lunge = 0; m.Slam = 0; m.Moving = 0;
                m.Rush = 0; m.Emit = 0; m.Evade = 0; m.EvadeIn = -1; if (m.Leap > 0) { m.Leap = 0; m.Air = 0; }
                m.Cooldown = std::max(m.Cooldown, .8f); m.Shoot = std::max(m.Shoot, .8f); m.Special = std::max(m.Special, .8f);
                if (m.Kind == Eagle && m.CourtSet)
                {   // (the Eagle: it comes down where it is, and is down when it is let go)
                    const float floor = mMountain ? MountainGroundAt(e.Pos.x, e.Pos.z, std::max(m.Ground, m.Court.y)) : m.Ground;
                    m.Ground = floor; m.FlyY = std::max(floor, m.FlyY - 9.f * dt); m.Air = m.FlyY - floor;
                    m.Perch = std::min(1.f, m.Perch + 3 * dt); m.HoverShare = 0;
                    e.Pos.y = m.FlyY + 1.3f;
                    if (m.Flight != EagleDown) { m.Flight = EagleDown; m.FlightT = 0; m.FlightFull = 2.5f; m.Chain = 0; }
                }
                continue;
            }

            XMFLOAT3 to = Sub(player.Position, e.Pos); to.y = 0;
            const float distance = LenXZ(to);
            const XMFLOAT3 dir = Norm(to);
            if (m.Kind == Eagle) { UpdateEagle(i, world, combat, dt, damageScale, alive); continue; }   // (it flies: its own fight)
            e.Yaw = AngleTo(e.Yaw, std::atan2(dir.x, dir.z), MonsterTurnRate * dt);
            if (def.Boss) UpdateBoss(i, world, combat, dt, distance, to);
            if (m.Stage >= 100)
            {   // mid-dive: up, and over onto its mark (LookOf: how high)
                const float t = 1 - std::clamp(m.Special, 0.f, 1.f), f = Smooth(t, .2f, 1.f);
                e.Pos.x = m.DiveFrom.x + (m.Aim.x - m.DiveFrom.x) * f; e.Pos.z = m.DiveFrom.z + (m.Aim.z - m.DiveFrom.z) * f;
                e.Pos.y = m.Ground + (m.Aim.y - m.Ground) * f + 1.3f;
                continue;
            }
            // How far she is over its feet. Over its head she is out of reach of its blows, and it answers another
            // way: spirits and witches come up after her, small creatures leap, giants throw stones, the rest shoot.
            const float over = player.Position.y - (m.Ground + m.Air);
            const bool overhead = over > def.Height + MeleeReachUp;
            if (def.Keep > 0 && !def.Boss)
            {   // spirits and witches ride the air
                const float want = alive ? std::clamp(player.Position.y - m.Ground - .4f, 0.f, FlyerCeiling) : 0.f;
                m.Air += std::clamp(want - m.Air, -FlyerClimb * dt, FlyerClimb * dt);
            }

            const StyleDef& style = Styles[m.Kind];
            const bool bracing = def.Boss && m.Special < BossBrace;   // (a boss gathering itself for its own blow: UpdateBoss)
            // ---- its dodge (2026-11-20): as she begins a blow, before her and near, now and then it gets out of the way, a
            //      moment later (as quick as it is); some strike back at once after it (EvadeStep)
            {
                const int herBlows = kit.AttacksBegun();
                if (herBlows != m.HerBlows)
                {
                    m.HerBlows = herBlows;
                    const bool before = dir.x * facing.x + dir.z * facing.z < -.5f;   // (dir: from it to her; facing: where she looks)
                    if (style.Evade.How != Dodge::None && alive && m.Dodge <= 0 && m.Evade <= 0 && m.EvadeIn < 0 && before && !overhead &&
                        distance - def.Radius < style.Evade.Reach && m.Rush <= 0 && m.Leap <= 0 && m.Emit <= 0 && m.Slam <= 0 &&
                        (m.Windup < 0 || def.Windup < QuickWindup) && !bracing)
                    {
                        m.Dodge = style.Evade.Every * (.7f + .6f * Random());
                        if (Random() < style.Evade.Chance) m.EvadeIn = style.Evade.React;
                    }
                }
                m.Dodge -= dt;
                if (m.EvadeIn >= 0)
                {
                    m.EvadeIn -= dt;
                    if (m.EvadeIn < 0) BeginEvade(i, to, style.Evade.Back && Random() < .6f ? 1 : 0, style.Evade.Counter);
                }
            }

            // ---- melee: one of its blows (ChooseBlow), and what it does as it lands (EndWindup)
            m.Cooldown -= dt;
            bool rooted = false;
            if (m.Windup >= 0)
            {
                rooted = true;
                m.Windup -= dt;
                if (m.Windup < 0) EndWindup(i, world, combat, distance, overhead, damageScale, alive);
            }
            else if (alive && m.Cooldown <= 0 && distance < def.Reach + def.Radius + .2f && def.Reach > 0 && !def.Boss && windingUp >= MaxAttackers)
                m.Cooldown = .25f + .35f * Random();   // others are already striking: wait for a turn
            else if (alive && m.Cooldown <= 0 && distance < def.Reach + def.Radius + .2f && def.Reach > 0 && m.Slam <= 0 && !overhead && m.Leap <= 0 &&
                     m.Rush <= 0 && m.Emit <= 0 && m.Evade <= 0 && m.EvadeIn < 0 && !bracing)   // not in the middle of another move, or of a dodge
            {
                if (!def.Boss) ++windingUp;
                ChooseBlow(i, distance - def.Radius);
                BeginMove(i, m.Move, world);
                rooted = true;
            }

            // ---- its moves from farther off, each on a clock of its own (a pounce, a charge, a curse, its fire, the
            //      serpent's spray and rearing, the giant's leap, the eagle's gust and swoop)
            for (int k = 0; k < 2; ++k)
            {
                const FarDef& distant = style.Far[k];
                if (distant.Move == MoveNone) continue;
                m.FarWait[k] -= dt;
                if (m.FarWait[k] > 0 || !alive || rooted || m.Windup >= 0 || m.Slam > 0 || m.Leap > 0 || m.Rush > 0 || m.Emit > 0 || m.Evade > 0 ||
                    m.EvadeIn >= 0 || m.Stage >= 100 || bracing) continue;
                const float gap = distance - def.Radius;
                if (gap < distant.From || gap > distant.To) continue;
                const bool onGround = distant.Move == MoveCharge || distant.Move == MovePounce || distant.Move == MoveCurse || distant.Move == MoveRear ||
                                      distant.Move == MoveLeapSlam;
                if (onGround && (overhead || std::abs(over) > 2.5f)) continue;   // (a charge, a pounce, a mark: on her ground)
                if (!def.Boss && windingUp >= MaxAttackers) continue;
                if (!def.Boss) ++windingUp;
                m.FarWait[k] = distant.Every * (.75f + .5f * Random());
                if (style.Far[1 - k].Move != MoveNone) m.FarWait[1 - k] = std::max(m.FarWait[1 - k], 2.f);   // (not one straight after the other)
                BeginMove(i, distant.Move, world);
                m.Shoot = std::max(m.Shoot, 1.5f);   // (its shots wait: one thing at a time)
                rooted = true;
                break;
            }

            // ---- giants strike the ground where she stands, from a distance
            if ((!def.Boss || m.Kind == Giant) && def.Radius > 1.2f)
            {
                if (m.Slam > 0)
                {
                    rooted = true; m.Slam -= dt;
                    if (m.Slam <= 0)
                    {
                        m.Slam = 0; m.SlamWait = SlamEvery * (.8f + .4f * Random()); m.Strikes(.4f); m.Move = MoveNone;
                        kit.Effect(Add(m.Aim, {0, .6f, 0}), def.Color, 36, 7.f, .3f); kit.Shake(.25f);
                        kit.RingEffect({m.Aim.x, m.Aim.y + .05f, m.Aim.z}, SlamRadius * 1.4f, def.Color, .5f);
                        Sound::Play("combat/blow", .8f, .15f);
                        if (alive && LenXZ(Sub(player.Position, m.Aim)) < SlamRadius && !kit.Airborne() && !kit.Blocks(world, e.Pos))
                            kit.Hurt(world, combat, std::max(1, static_cast<int>(static_cast<float>(def.Damage) * damageScale * SlamDamage)), &m.Aim);
                    }
                }
                else if (alive && m.Windup < 0 && m.Leap <= 0 && m.Rush <= 0 && m.Emit <= 0 && m.Evade <= 0)
                {
                    m.SlamWait -= dt;
                    if (m.SlamWait <= 0 && distance > 5.f && distance < SlamRange)
                    {
                        m.Aim = Add(player.Position, Mul(mPlayerVelocity, .45f)); m.Slam = SlamSeconds; rooted = true;
                        m.Look = Looks(Pose::Slam); m.Mirror = false; m.Move = MoveNone;
                        kit.RingEffect({m.Aim.x, m.Aim.y + .05f, m.Aim.z}, SlamRadius, {1.f, .35f, .25f, 1}, SlamSeconds);
                        Sound::Play("creatures/attack", .8f, .2f);
                    }
                }
            }

            // ---- she is over its head: small creatures leap up at her, giants throw stones; a pounce and the giant's leap
            //      are leaps too (EndWindup)
            if (m.Leap > 0)
            {   // in the air: up and down again, on toward where it leapt
                rooted = true; m.Leap -= dt;
                const float t = 1 - std::max(0.f, m.Leap) / std::max(m.LeapFull, .01f);
                m.Air = m.LeapHigh * std::sin(t * Pi);
                if (!m.LeapHit && alive && Len(Sub(chest, {e.Pos.x, m.Ground + m.Air + def.Height * .6f, e.Pos.z})) < def.Radius + LeapTouch)
                {
                    m.LeapHit = true;
                    if (!kit.Blocks(world, e.Pos))
                    {
                        const float times = m.LeapMove == MovePounce ? Moves[MovePounce].Damage : LeapDamage;
                        kit.Hurt(world, combat, std::max(1, static_cast<int>(static_cast<float>(def.Damage) * damageScale * times)), &e.Pos);
                        kit.Effect(chest, {1.f, .3f, .25f, 1}, 16, 3.f, .2f); kit.Shake(.16f);
                    }
                }
                if (m.Leap <= 0)
                {
                    m.Air = 0; m.Cooldown = std::max(m.Cooldown, .7f);
                    kit.RingEffect({e.Pos.x, m.Ground + .05f, e.Pos.z}, def.Radius * 2 + 1, def.Color, .35f);
                    if (m.LeapMove == MoveLeapSlam)
                    {   // down on its mark: the ground shakes and bursts round it
                        const float reach = Moves[MoveLeapSlam].Reach;
                        kit.Effect({e.Pos.x, m.Ground + .5f, e.Pos.z}, def.Color, 50, 8.f, .35f); kit.Shake(.4f);
                        kit.RingEffect({e.Pos.x, m.Ground + .05f, e.Pos.z}, reach * 1.3f, def.Color, .6f);
                        Sound::Play("combat/blow", 1.f, .1f);
                        if (alive && distance < reach + def.Radius * .5f && !kit.Airborne() && !kit.Blocks(world, e.Pos))
                            kit.Hurt(world, combat, std::max(1, static_cast<int>(static_cast<float>(def.Damage) * damageScale * Moves[MoveLeapSlam].Damage)), &e.Pos);
                    }
                    m.Strikes(m.LeapMove != MoveNone ? Moves[m.LeapMove].After : .3f);   // (it lands raking, or slamming)
                    m.LeapMove = MoveNone;
                }
            }
            else if (alive && overhead && !rooted && !def.Boss && def.Range == 0)
            {
                if (def.Radius <= 1.2f)
                {
                    m.LeapWait -= dt;
                    if (m.LeapWait <= 0 && over < LeapReach && distance < LeapRange)
                    {
                        m.LeapWait = LeapEvery * (.7f + .6f * Random());
                        m.Leap = m.LeapFull = LeapSeconds; m.LeapMove = MoveNone; m.LeapHigh = std::max(1.f, over - def.Height * .5f); m.LeapHit = false;
                        m.Look = Looks(Pose::Pounce); m.Mirror = false; m.Move = MoveNone;
                        XMFLOAT3 mark = Add(to, Mul(mPlayerVelocity, LeapSeconds * .5f)); mark.y = 0;   // where she will be when it is at the top
                        m.HopDir = LenXZ(mark) > .2f ? Norm(mark) : dir;
                        m.LeapSpeed = LenXZ(mark) / (LeapSeconds * .5f);
                        kit.RingEffect({e.Pos.x, m.Ground + .05f, e.Pos.z}, def.Radius * 2 + 1, {1.f, .72f, .15f, 1}, .4f);
                        Sound::Play("creatures/attack", .7f, .2f);
                        rooted = true;
                    }
                }
                else if (over < ThrowReach && distance < ThrowRange)
                {
                    m.Shoot -= dt;
                    if (m.Shoot <= 0)
                    {
                        const XMFLOAT3 from{e.Pos.x, m.Ground + def.Height * .9f, e.Pos.z};
                        const XMFLOAT3 mark = Add(chest, Mul(mPlayerVelocity, RangedLead * std::min(Len(Sub(chest, from)) / ThrowSpeed, 1.2f)));
                        kit.SpawnOrb(from, Mul(Norm(Sub(mark, from)), ThrowSpeed), std::max(1, static_cast<int>(static_cast<float>(def.Damage) * damageScale * ThrowDamage)),
                                     {.78f, .72f, .62f, 1}, 3.2f);
                        m.Shoot = ThrowEvery * (.8f + .4f * Random()); m.Look = Looks(Pose::Throw); m.Mirror = false; m.Strikes(.35f);
                        m.Move = MoveNone;
                        Sound::Play("creatures/attack", .8f, .2f);
                    }
                }
            }

            // ---- ranged
            if (def.Range > 0 && alive)
            {
                m.Shoot -= dt;
                if (m.Shoot <= 0 && distance < def.Range && (def.Keep > 0 || distance > 5.f) && !rooted && m.Evade <= 0 && m.Rush <= 0 && m.Emit <= 0)
                {
                    const XMFLOAT3 from = Add(e.Pos, {0, def.Height * .25f, 0});
                    const float speed = def.Boss ? 9.5f : 8.f;
                    // aimed at where she will be when the shot arrives
                    const XMFLOAT3 mark = Add(chest, Mul(mPlayerVelocity, RangedLead * std::min(distance / speed, 1.2f)));
                    const float base = std::atan2(mark.x - from.x, mark.z - from.z);
                    const float fall = (chest.y - from.y) / std::max(distance, 1.f);
                    ++m.Shots;
                    int volley = def.Volley;
                    if (!def.Boss && def.Keep > 0 && m.Shots % FanEvery == 0) volley = 3;          // spirits and witches: a fan
                    for (int v = 0; v < volley; ++v)
                    {
                        const float a = base + (static_cast<float>(v) - static_cast<float>(volley - 1) * .5f) * .2f;
                        kit.SpawnOrb(from, {std::sin(a) * speed, fall * speed, std::cos(a) * speed}, std::max(1, static_cast<int>(static_cast<float>(def.OrbDamage) * damageScale)), def.Color);
                    }
                    m.Shoot = def.OrbEvery * (.8f + .4f * Random());
                    for (float& later : m.FarWait) later = std::max(later, 1.2f);   // (and its moves from afar)
                    m.Look = Looks(style.Shot); m.Mirror = false; m.Strikes(.3f); m.Move = MoveNone;
                }
            }

            // ---- a rush under way (a charge; the eagle's swoop): on as it set out, striking her once if it passes close by
            //      (her guard stops it); it ends winded, her moment
            if (m.Rush > 0)
            {
                rooted = true; m.Rush -= dt;
                const MoveDef& rushing = Moves[m.Move];
                if (!m.RushHit && alive && distance < def.Radius + rushing.Reach + .4f && (m.Move == MoveSwoop || !overhead))
                {
                    m.RushHit = true;
                    if (kit.Blocks(world, e.Pos)) m.Rush = std::min(m.Rush, .06f);
                    else
                    {
                        kit.Hurt(world, combat, std::max(1, static_cast<int>(static_cast<float>(def.Damage) * damageScale * rushing.Damage)), &e.Pos);
                        kit.Effect(chest, {1.f, .3f, .25f, 1}, 20, 3.5f, .22f); kit.Shake(.25f);
                    }
                }
                if (m.Rush <= 0)
                {
                    m.Rush = 0; m.Strikes(rushing.After);
                    m.Cooldown = std::max(m.Cooldown, 1.1f);
                    kit.RingEffect({e.Pos.x, m.Ground + .05f, e.Pos.z}, def.Radius * 2 + 1, def.Color, .35f);
                }
            }
            // ---- the serpent's spray under way: its orbs go out one after another as its head sweeps across
            if (m.Emit > 0)
            {
                rooted = true; m.Emit -= dt;
                const float swept = 1 - std::max(0.f, m.Emit) / std::max(m.EmitFull, .01f);
                const float base = std::atan2(dir.x, dir.z), way = m.Mirror ? -1.f : 1.f;
                const XMFLOAT3 from{e.Pos.x, m.Ground + def.Height * .55f, e.Pos.z};
                const float fall = (chest.y - from.y) / std::max(distance, 1.f);
                const int orb = std::max(1, static_cast<int>(static_cast<float>(def.OrbDamage) * damageScale));
                while (m.Emitted < SprayOrbs && swept >= (static_cast<float>(m.Emitted) + .5f) / static_cast<float>(SprayOrbs))
                {
                    const float a = base + way * (.9f - 1.8f * static_cast<float>(m.Emitted) / static_cast<float>(SprayOrbs - 1));
                    kit.SpawnOrb(from, {std::sin(a) * 10.f, fall * 10.f, std::cos(a) * 10.f}, mShowHarmless ? 0 : orb, def.Color, 2.6f);
                    ++m.Emitted;
                }
                if (m.Emit <= 0) { m.Emit = 0; m.Strikes(Moves[MoveSpray].After); }
            }
            const XMFLOAT3 dodged = m.Evade > 0 ? EvadeStep(i, dt) : XMFLOAT3{0, 0, 0};   // (its dodge: the step it takes)

            // Anchored training keeps the campaign attack state machine above,
            // but no chase, separation, retreat, leap or forced displacement:
            // its moves carry it only as it is drawn (Show), and it walks back.
            if (mCreatureStations)
            {
                XMFLOAT3 went = dodged;
                if (m.Rush > 0) went = Mul(m.HopDir, m.RushSpeed);
                if (m.Leap > 0) went = Mul(m.HopDir, m.LeapSpeed);
                m.Moving = 0;
                if (went.x != 0 || went.z != 0) m.Show = Add(m.Show, Mul(went, dt));
                else if (m.Evade <= 0 && m.Windup < 0 && m.Lunge <= 0 && m.Slam <= 0 && m.Emit <= 0 && LenXZ(m.Show) > .01f)
                {   // its move over: walking back to its place (facing her: ahead, aside or back)
                    const float pace = .55f * Kinds[m.Kind].Speed * MonsterSpeedScale;
                    const float back = LenXZ(m.Show), step = std::min(back, pace * dt);
                    const XMFLOAT3 home = Mul(m.Show, -step / back);
                    m.Show = Add(m.Show, home);
                    m.Moving = pace; Head(m.Heading, home, e.Yaw, dt);
                }
                e.Pos=e.Anchor; e.Push={}; e.Lift=e.LiftVel=0;
                if (m.Leap <= 0) m.Air=0; m.Ground=0;
                continue;
            }
            // ---- movement
            XMFLOAT3 move{0, 0, 0};
            if (!rooted && alive)
            {
                float speed = def.Speed * (def.Boss ? 1.f : MonsterSpeedScale);
                if (!def.Boss && distance > MonsterSprintDistance) speed *= MonsterSprint;      // left behind: catch up
                // run to where she is going, not to where she was
                XMFLOAT3 ahead = Add(to, Mul(mPlayerVelocity, std::min(MonsterLeadSeconds, distance / std::max(speed, .1f))));
                const XMFLOAT3 chase = LenXZ(ahead) > .5f ? Norm(ahead) : dir;
                const XMFLOAT3 side{dir.z * (i % 2 ? 1.f : -1.f), 0, -dir.x * (i % 2 ? 1.f : -1.f)};   // odd and even creatures take opposite sides
                if (!def.Boss && def.Range == 0)
                {   // leapers close the last metres in a rush
                    m.Special -= dt;
                    if (m.Special <= 0 && distance > 4 && distance < 13) { m.Special = 5 + 3 * Random(); m.Hover = -1; }
                    if (m.Hover < 0) { speed *= 2.4f; m.Hover += dt * 1.2f; if (m.Hover > -.05f || distance < def.Reach + def.Radius) m.Hover = 0; }
                }
                // toward her back: the side that leads round behind her
                const XMFLOAT3 round = (side.x * facing.x + side.z * facing.z) < 0 ? side : Mul(side, -1.f);
                const bool behind = dir.x * facing.x + dir.z * facing.z > .3f;      // it is behind her already
                if (m.Round > 0) { m.Round -= dt; if (behind) m.Round = 0; }
                const bool wounded = !def.Boss && def.Cost <= 2 && def.Keep == 0 && pack > 1 &&
                                     static_cast<float>(e.Health) < WoundedShare * static_cast<float>(e.MaxHealth);
                if (m.Round > 0 && distance < def.Reach + def.Radius + 3.f)
                    move = Mul(Norm(Add(round, Mul(dir, distance > def.Reach + def.Radius ? .5f : -.15f))), speed * 1.15f);
                else if (wounded && m.Cooldown > .7f)
                {   // badly hurt: it stays out of her reach and comes in only to strike
                    if (distance < WoundedKeep) move = Mul(Norm(Add(Mul(dir, -1.f), Mul(side, .6f))), speed * .9f);
                    else move = Mul(side, speed * MonsterCircleSpeed);
                }
                else if (def.Keep > 0)
                {
                    if (distance > def.Keep + 1.5f) move = Mul(chase, speed);
                    else if (distance < def.Keep - 2.f) move = Mul(dir, -speed * .9f);       // she closes in: fall back, nearly at full speed
                    move = Add(move, Mul(XMFLOAT3{dir.z, 0, -dir.x}, m.Strafe * speed * .65f));
                    if (Random() < dt * .25f) m.Strafe = -m.Strafe;
                }
                else if (distance > def.Reach + def.Radius - .3f)
                {   // close in; over the last metres swing out to a side, so a pack comes at her from around instead of in a line
                    const float gap = distance - (def.Reach + def.Radius);
                    const float swing = def.Boss ? 0.f : MonsterFlank * Smooth(MonsterFlankDistance - gap, 0, MonsterFlankDistance) * Smooth(gap, 0, 1.5f);
                    move = Mul(Norm(Add(chase, Mul(side, swing))), speed);
                }
                else if (!def.Boss && m.Cooldown > 0) move = Mul(side, speed * MonsterCircleSpeed);   // in reach, between blows or waiting for a turn: circle her
            }
            if (m.Leap > 0) move = Mul(m.HopDir, m.LeapSpeed);
            if (m.Rush > 0) move = Mul(m.HopDir, m.RushSpeed);
            if (m.Evade > 0 || dodged.x != 0 || dodged.z != 0) move = dodged;   // (a step through fire stands still, then is gone at once)
            for (int j = 0; j < count; ++j)
            {   // keep apart
                if (j == i || !mMonsters[j].Active || mMonsters[j].Dying || mMonsters[j].Kind == ChestKind || mMonsters[j].Kind == LinkKind) continue;
                XMFLOAT3 away = Sub(e.Pos, enemies[j].Pos); away.y = 0;
                const float d = LenXZ(away), want = def.Radius + enemies[j].Radius + .25f;
                if (d < want && def.PushScale > 0) move = Add(move, Mul(Norm(d > .01f ? away : XMFLOAT3{Random() - .5f, 0, Random() - .5f}), (want - d) * 4.f));
            }
            XMFLOAT3 next = Add(e.Pos, Mul(move, dt));
            // (on the mountain: on its own line, within the stretch it keeps to)
            int index = mMountain && m.Place >= 0 ? NearestOn(next.x, next.z, m.First, m.Last) : Nearest(next.x, next.z, m.Index, 30);
            const bool roams = !m.Encounter && !arena && !def.Boss;   // a roaming pack follows her out over the land
            if (roams)
            {
                const Sample& s = mSamples[index];
                const float lateral = (next.x - s.P.x) * s.Nx + (next.z - s.P.z) * s.Nz;
                if (std::abs(lateral) > s.W - def.Radius)
                {   // not into water or a chasm, not up a cliff, not farther from the road than a pack goes
                    const float land = GetNature().Height(next.x, next.z);
                    if (std::abs(lateral) > s.W + PackRoam || land < s.P.y - PackDrop || land > s.P.y + PackClimb) { next.x = e.Pos.x; next.z = e.Pos.z; index = m.Index; }
                    else GetNature().PushFromTrees(next.x, next.z, def.Radius);
                }
            }
            else if (mMountain || !(next.z > LedgeWalkFrontZ && std::abs(next.x) < LedgeWalkHalfWidth))
            {   // stay on the road, and inside the arena while its fight lasts
                const Sample& s = mSamples[index];
                const float lateral = (next.x - s.P.x) * s.Nx + (next.z - s.P.z) * s.Nz;
                const float along = (next.x - s.P.x) * s.Tx + (next.z - s.P.z) * s.Tz;
                const float limit = std::max(.5f, s.W - def.Radius - .3f);
                const float keep = std::clamp(lateral, -limit, limit);
                next.x = s.P.x + s.Nx * keep + s.Tx * std::clamp(along, -mStep, mStep);
                next.z = s.P.z + s.Nz * keep + s.Tz * std::clamp(along, -mStep, mStep);
                if (arena && m.Encounter)
                {
                    const float sAt = static_cast<float>(index) * mStep;
                    // A guardian keeps to its clearing. The others follow her as far as the walls: the stretch of road
                    // between the clearing and a wall is no safe place to shoot from.
                    const bool whole = !def.Boss && arena->Kind == 0;
                    const float lo = whole ? CageEnd(*arena, -1) + 2.5f : arena->S - arena->R * .9f, hi = whole ? CageEnd(*arena, 1) - 2.5f : arena->S + arena->R * .9f;
                    if (sAt > hi || sAt < lo)
                    {   // knocked or wandered out of the arena: back to its edge, or the fight could never end
                        index = std::clamp(static_cast<int>((sAt > hi ? hi : lo) / mStep), 0, static_cast<int>(mSamples.size()) - 1);
                        const Sample& rim = mSamples[index];
                        const float inside = std::clamp(keep, -std::max(.5f, rim.W - def.Radius - .3f), std::max(.5f, rim.W - def.Radius - .3f));
                        next.x = rim.P.x + rim.Nx * inside; next.z = rim.P.z + rim.Nz * inside;
                    }
                }
            }
            m.Moving = LenXZ(Sub(next, e.Pos)) / std::max(dt, 1e-4f);
            Head(m.Heading, Sub(next, e.Pos), e.Yaw, dt);   // (facing her, it goes ahead, aside or back)
            m.Index = index;
            m.Ground = mMountain ? MountainGroundAt(next.x, next.z, m.Ground) : GroundAt(next.x, next.z, m.Index);
            if (roams)
            {   // off the road it stands on the land (blended over the first metres beyond the edge)
                const Sample& s = mSamples[m.Index];
                const float beyond = std::abs((next.x - s.P.x) * s.Nx + (next.z - s.P.z) * s.Nz) - s.W;
                if (beyond > 0) m.Ground += (GetNature().Height(next.x, next.z) - m.Ground) * std::min(1.f, beyond / 2.f);
            }
            e.Pos = {next.x, m.Ground + 1.3f + m.Air, next.z};
        }
    }

    // ================================================================ chests
    void Journey::UpdateChests(WorldState& world)
    {
        const XMFLOAT3 p = world.MainPlayer.Position;
        for (int i = 0; i < static_cast<int>(mChests.size()); ++i)
        {
            Chest& c = mChests[i];
            if (c.Opened) { c.Open = std::min(1.f, c.Open + .02f); continue; }
            if (c.Arena >= mArenasCleared && c.Tier > 0) continue; // an arena's chest appears when the arena is won
            const float d = LenXZ(Sub(c.P, p));
            if (c.Slot < 0 && d < ChestWakeDistance)
            {
                c.Slot = Spawn(ChestKind, c.P, false, 1);
                if (c.Slot >= 0) mMonsters[c.Slot].Chest = i;
            }
            else if (c.Slot >= 0 && d > ChestWakeDistance + 15) Release(c.Slot);
        }
    }

    void Journey::OpenChest(int index, WorldState& world, CombatSystem& combat)
    {
        (void)world; (void)combat;   // chests no longer heal or strike
        if (index < 0) return;
        Chest& c = mChests[index];
        c.Opened = true; c.Slot = -1;
        auto& kit = GetNyxaraKit();
        const XMFLOAT3 at = Add(c.P, {0, .8f, 0});
        kit.Effect(at, {1.f, .82f, .3f, 1}, c.Tier == 2 ? 90 : 36, 6.f, .28f);
        kit.RingEffect(Add(c.P, {0, .05f, 0}), 2.4f, {1.f, .85f, .35f, 1}, .7f);
        const unsigned hash = static_cast<unsigned>(index) * 2654435761u;
        int gold = 15 + static_cast<int>((hash >> 8) % 30);
        if (c.Tier == 1) gold += 50; else if (c.Tier == 2) gold += 200;
        if (Gift(4)) gold *= FleeceGoldScale;
        mGold += gold;
        mGrowth.Crystals += ChestCrystals * (c.Tier == 2 ? 8 : c.Tier == 1 ? 3 : 1);
        // every chest holds potions; one she cannot carry stays behind (chests themselves never heal)
        int potions = c.Tier == 2 ? 3 : c.Tier == 1 ? 2 : 1;
        mGrowth.Potions = std::min(MaxPotions, mGrowth.Potions + potions);
        const std::wstring coins = L"+" + std::to_wstring(gold) + L" gold, +" + std::to_wstring(potions) + (potions == 1 ? L" potion. " : L" potions. ");
        const int stage = mSamples[Nearest(c.P.x, c.P.z, -1, 0)].Stage;
        if (c.Tier == 2)
        {
            mFeathers += 3;
            Notify(HudArt::IconChest, Palette::GoldLight, L"A KING'S HOARD", coins + L"Three eagle feathers.", 6);
        }
        else if (c.Tier == 1)
        {
            ++mFeathers;
            Notify(HudArt::IconFeather, Palette::Silver, L"EAGLE FEATHER", coins + L"Your swords bite deeper.", 4.5f);
        }
        else if (mLore <= stage && mLore < 12)
        {
            ++mLore;
            { char line[32]; std::snprintf(line, sizeof line, "voice/memory_%02d", mLore); Sound::Narrate(line); }
            Notify(HudArt::IconEye, Palette::GoldLight, std::wstring(L"MEMORY OF THE CAVE  ") + Ui::Roman(mLore), coins + L"Press F1 to read it.", 6);
            mJournal.Unread |= 1u << Story::MemoriesPage;
        }
        else switch ((hash >> 16) % 3)
        {
        case 0:
            mGrowth.Crystals += MoonShardCrystals;
            Notify(HudArt::IconTear, Palette::Moon, L"MOON SHARD", coins + L"+" + std::to_wstring(MoonShardCrystals) + L" crystals.", 4.5f); break;
        case 1:
            ++mFeathers;
            Notify(HudArt::IconFeather, Palette::Silver, L"EAGLE FEATHER", coins + L"Your swords bite deeper.", 4.5f); break;
        default:
            mEmber = EmberSeconds; kit.ResetCooldowns();
            Notify(HudArt::IconEmber, Palette::Soul, L"SOUL EMBER", coins + L"Your skills return and your swords burn.", 4.5f); break;
        }
        if (c.Tier >= 1 && (c.Tier == 2 || Random() < RuneChance))
        {   // a rune for her blades: the kind she has fewest of
            int rune = static_cast<int>(Random() * static_cast<float>(Collection::RuneCount)) % static_cast<int>(Collection::RuneCount);
            for (int i = 0; i < Collection::RuneCount; ++i) if (mCollection.Runes[i] < mCollection.Runes[rune]) rune = i;
            if (mCollection.Runes[rune] < MaxRunes)
            {
                ++mCollection.Runes[rune];
                if (mCollection.Set < 0) mCollection.Set = rune;
                Notify(HudArt::IconEmber, Palette::GoldLight, Ui::Upper(Collection::RuneName(rune)),
                       std::to_wstring(mCollection.Runes[rune]) + L" of " + std::to_wstring(MaxRunes) + L". Press I, then D, to set a rune in your swords.", 6);
            }
        }
        Save();
    }

    // ================================================================ finale
    void Journey::UpdateFinale(WorldState& world, CombatSystem& combat, float dt)
    {
        auto& mountain = GetAmiraniMountain();
        const int last = static_cast<int>(mArenas.size()) - 1;
        switch (mFinale)
        {
        case Finale::None:
            if (mArenasCleared == last && mS > mArenas[last].S - mArenas[last].R * .5f && std::abs(mLateral) <= mSamples[mIndex].W && combat.PlayerActionsAllowed())
            {
                mFinale = Finale::Words; mFinaleTimer = 9.f;
                Announce(L"THE CAVE", L"FATHER AND DAUGHTER", L"The Eagle lifts his head from the wound.", 6);
                ReachEnd(1);
            }
            break;
        case Finale::Words:
            mFinaleTimer -= dt;
            if (mFinaleTimer <= 0 || mPilot)
            {
                mountain.SetEagleAway(true);
                const Arena& a = mArenas[last];
                Spawn(Eagle, {a.P.x, a.P.y, a.P.z + 8}, true, BossHealthScale * (1 + StageHealthGrowth * 11));
                mFighting = true; mFinale = Finale::Fight;
                Log("[JOURNEY] the Eagle fight begins at %.0f s played.\n", mPlaySeconds);
            }
            break;
        case Finale::Fight:
            if (AliveEncounterCount() == 0)
            {
                bool dying = false;
                for (const auto& m : mMonsters) if (m.Active && m.Kind == Eagle) dying = true;
                if (dying) break;
                mFighting = false; mArenasCleared = last + 1; mFinale = Finale::Chains;
                combat.RestorePlayerHealth(world, 100);
                Announce(L"", L"THE EAGLE FALLS", L"Climb to the ledge and break the two chain anchors.", 8);
                ReachEnd(2);
                for (const float side : {-1.f, 1.f})
                    Spawn(ChainKind, {MountainX + side * LedgeHalfWidth * .62f, LedgeHeight, LedgeWalkBackZ - 2.5f}, false, 1);
                Save();
            }
            break;
        case Finale::Chains:
        {
            int anchors = 0;
            for (const auto& m : mMonsters) if (m.Active && m.Kind == ChainKind) ++anchors;
            if (anchors == 0)
            {
                mFinale = Finale::Freed; mFinaleTimer = 26; mCompleted = true;
                mountain.SetFreed(true);
                GetNyxaraKit().Shake(.5f);
                Announce(L"", L"THE CHAIN OPENS", L"Amirani stands.", 8);
                if (mCollection.Links >= Collection::LinkCount) Announce(L"THE TRUE ENDING", L"THE THREE LINKS", L"He lays them on your father's wing. The Eagle breathes.", 9);
                Announce(L"CAUCASIAN EAGLE", L"THE ROAD IS WALKED", L"Thank you for playing. Press F1 to read the end.", 12);
                ReachEnd(3);
                if (mCollection.Links >= Collection::LinkCount) ReachEnd(4);
                Log("[JOURNEY] COMPLETE at %.0f s played: gold %d, feathers %d, lore %d, deaths %d.\n", mPlaySeconds, mGold, mFeathers, mLore, mDeaths);
                Save();
            }
            break;
        }
        case Finale::Freed:
            mFinaleTimer -= dt;
            if (mFinaleTimer <= 0) mFinale = Finale::Done;
            break;
        case Finale::Done: break;
        }
    }

    // ================================================================ unattended test pilot
    void Journey::UpdatePilot(WorldState& world, CombatSystem& combat, float realDt)
    {
        // Walks the road, fights everything and breaks every chest. It cannot die (it is a test of the
        // journey's logic and length, not of difficulty): health is refilled every frame.
        static const bool mortal = EnvFloat(MortalEnvironmentVariable, 0) > 0;
        static float deadFor = 0;
        auto& session = GameSession();
        if (!mortal) combat.RestorePlayerHealth(world, 100);
        else if (!combat.PlayerActionsAllowed())
        {   // mortal pilot: lies dead until the game wakes her at the saved point, as it does for a player
            session.ScriptedMove = 0; mPilotKeys = {};
            deadFor += realDt;
            if (deadFor > 2)
            {
                deadFor = 0;
                const bool asked = false;
                Log("[PILOT] dead at %.0f m (arenas %d, deaths %d): respawn requested %d\n", mS, mArenasCleared, mDeaths, asked ? 1 : 0);
            }
            return;
        }
        else deadFor = 0;
        mPilotClock += realDt * mTimeScale;
        if (static const bool fly = EnvFloat(FlyEnvironmentVariable, 0) > 0; fly)
        {   // a test of free flight: hold Space until she takes wing and climbs, let go and travel, then land as R does
            static float clock = 0, said = 0;
            clock += realDt;
            static int step = 0;   // R at 4 s (up), Space held 8..9 s (she climbs), R at 16 s (down)
            if ((step == 0 && clock > 4) || (step == 1 && clock > 16)) { mLandAsk = true; ++step; }
            session.ScriptedJump = clock > 8 && clock < 9; mPilotHold = EnvFloat("CAUCASIAN_EAGLE_FLY", 0) > 1;   // 2: the pilot stands still, to look at her in the air
            // 10..14 s: she is pushed down onto the ground (the sink key): she must stay in flight
            session.ScriptedDescend = clock > 10 && clock < 14;
            if ((said -= realDt) <= 0)
            {
                said = 1;
                const auto& pl = world.MainPlayer;
                Log("[FLY] t=%.0f y=%.2f vy=%.2f flight=%d grounded=%d jump=%d landing=%d charge=%.2f clip=%s\n", clock, pl.Position.y, pl.VerticalVelocity,
                    pl.TraversalMode == DoorwaysPlayerTraversalMode::Flight ? 1 : 0, pl.IsGrounded ? 1 : 0, session.ScriptedJump ? 1 : 0, mLanding ? 1 : 0, session.FreeFlightCharge, world.ImportedAnimatedCharacter.GetActiveClipName());
            }
        }
        const auto& enemies = GetNyxaraKit().Enemies();
        const XMFLOAT3 p = world.MainPlayer.Position;
        int target = -1; float best = 60;
        static const bool racing = EnvFloat("CAUCASIAN_EAGLE_GO", 0) > 1;   // testing a trap: it runs on and fights nothing
        for (int i = 0; i < static_cast<int>(mMonsters.size()) && !racing; ++i)
        {
            if (!mMonsters[i].Active || mMonsters[i].Dying || !enemies[i].Alive || mMonsters[i].Kind == LinkKind) continue;   // (the link hangs out of its reach)
            if (mFighting && mMonsters[i].Kind == ChestKind) continue;   // chests wait until the fight is won (one may stand beyond its wall)
            float d = LenXZ(Sub(enemies[i].Pos, p)) - enemies[i].Radius;
            if (d < 60 && Kinds[mMonsters[i].Kind].Boss) d = std::min(d, 5.f + d * .1f);   // like a player, it goes for the boss
            if (d < best) { best = d; target = i; }
        }
        XMFLOAT3 goal;
        mPilotKeys = {};
        if (target >= 0)
        {
            goal = enemies[target].Pos;
            // far targets are approached along the road, not through its edge
            const int at = Nearest(goal.x, goal.z, mIndex, 60);
            if (at > mIndex + 3) goal = mSamples[mIndex + 3].P; else if (at < mIndex - 3) goal = mSamples[mIndex - 3].P;
            session.ScriptedMove = best > 1.6f ? 'W' : 0; session.ScriptedFast = best > 12;
            const int beat = static_cast<int>(mPilotClock * 5);
            if (best < 3.2f) { mPilotKeys.Lmb = beat % 2 == 0; mPilotKeys.Rmb = beat % 9 == 4; }
            if (best < 9) { mPilotKeys.K1 = beat % 23 == 1; mPilotKeys.K3 = beat % 31 == 7; }
            if (best < 4) mPilotKeys.K2 = beat % 27 == 13;
        }
        else
        {
            int ahead = std::min(static_cast<int>(mSamples.size()) - 1, mIndex + 4);
            goal = mSamples[ahead].P;
            static const float roam = EnvFloat(RoamEnvironmentVariable, 0);
            // held by water or a cliff out on the land: back to the road for a while, as a player would turn
            static XMFLOAT3 heldAt{}; static float heldFor = 0, home = 0;
            if (LenXZ(Sub(p, heldAt)) > 1.5f) { heldAt = p; heldFor = 0; } else heldFor += realDt * mTimeScale;
            if (heldFor > 2.5f) { home = 12; heldFor = 0; }
            home = std::max(0.f, home - realDt * mTimeScale);
            if (roam > 0 && home <= 0)
            {   // weave over the land beside the road, as far as it lets her
                const Sample& s = mSamples[ahead];
                const float side = std::sin(static_cast<float>(ahead) * mStep / 45.f) * roam;
                goal.x += s.Nx * side; goal.z += s.Nz * side;
            }
            if (mFinale == Finale::Chains) goal = {MountainX, LedgeHeight, LedgeWalkBackZ - 4};
            session.ScriptedMove = 'W'; session.ScriptedFast = true;
            if (mCompleted) { goal = {MountainX, LedgeHeight, MountainZ}; session.ScriptedMove = 0; }   // the road is walked: stand and look at Amirani
        }
        world.MainCamera.Yaw = std::atan2(goal.x - p.x, goal.z - p.z);
        {   // walking and not getting anywhere (head-on against a tree, a statue, a wall): go aside for a while, as a player would turn
            static XMFLOAT3 stuckAt{}; static float stuckFor = 0, aside = 0, turn = 1.25f;
            if (session.ScriptedMove != 'W' || LenXZ(Sub(p, stuckAt)) > 1.f) { stuckAt = p; stuckFor = 0; } else stuckFor += realDt * mTimeScale;
            if (stuckFor > 4) { aside = 5; stuckFor = 0; turn = -turn; }
            aside = std::max(0.f, aside - realDt * mTimeScale);
            if (aside > 0) world.MainCamera.Yaw += turn;
            static const bool flyTest = EnvFloat(FlyEnvironmentVariable, 0) > 0;
            if (!flyTest) session.ScriptedJump = aside > 4.6f;   // and a hop: the rim of the road's level may be what holds her
        }
        if (mPilotHold) { session.ScriptedMove = 0; session.ScriptedFast = false; if (target < 0) world.MainCamera.Yaw = std::atan2(mSamples[mIndex].Tx, mSamples[mIndex].Tz) + EnvFloat("CAUCASIAN_EAGLE_LOOK", 0) * 3.14159265f / 180.f; }   // (testing: CAUCASIAN_EAGLE_LOOK turns the held view by so many degrees)
        if (mPilotHold)
        {   // testing, while the pilot stands: CAUCASIAN_EAGLE_VIEW=<m> brings the camera to that distance (to look at her),
            // CAUCASIAN_EAGLE_ARMS=1 takes the bow out, 2 takes it out and draws it, 3 exchanges the axes, 4 slashes, 5 takes the bow out and shoots
            static const float view = EnvFloat("CAUCASIAN_EAGLE_VIEW", 0); static const int arms = static_cast<int>(EnvFloat("CAUCASIAN_EAGLE_ARMS", 0));
            static float armsClock = 0; armsClock += realDt;
            if (view > 0) { world.MainCamera.FollowDistance = view; world.MainCamera.Pitch = EnvFloat("CAUCASIAN_EAGLE_PITCH", -7) * 3.14159265f / 180.f; world.MainCamera.Yaw = world.MainPlayer.Yaw + EnvFloat("CAUCASIAN_EAGLE_LOOK", 0) * 3.14159265f / 180.f; }
            const bool tap = armsClock > 3 && armsClock < 3.15f;
            if (arms == 1 || arms == 2) mPilotKeys.Q = tap;
            if (arms == 2) mPilotKeys.Rmb = armsClock > 5;
            if (arms == 3) mPilotKeys.G = tap;
            if (arms == 4) mPilotKeys.Lmb = armsClock > 3 && static_cast<int>(armsClock * 3) % 2 == 0;
            if (arms == 5) { mPilotKeys.Q = tap; mPilotKeys.Lmb = armsClock > 5 && static_cast<int>(armsClock * 4) % 2 == 0; }
            if (arms == 6) mPilotKeys.K1 = tap;   // 6, 7, 8: Talon Dash, Feather Cyclone, Moon Leap, once, 3 s in
            if (arms == 7) mPilotKeys.K2 = tap;
            if (arms == 8) mPilotKeys.K3 = tap;
        }
        static int frames = 0; static float span = 0;
        ++frames; span += realDt;
        mPilotLog -= realDt;
        if (mPilotLog <= 0)
        {
            mPilotLog = 20;
            Log("[PILOT] t=%.0f s played, road %.0f m, stage %d, arenas %d, fighting %d wave %d/%d, enemies %d, gold %d, feathers %d, fps %.0f\n",
                mPlaySeconds, mS, mStage, mArenasCleared, mFighting ? 1 : 0, mWave, mWaves, AliveEncounterCount(), mGold, mFeathers,
                span > 0 ? static_cast<float>(frames) / span : 0.f);
            Log("[PILOT]   at (%.1f %.1f %.1f) target %d kind %d distance %.1f goal (%.1f %.1f) grounded %d lateral %.1f land %.1f way %.1f (%.0f m) trouble %d\n", p.x, p.y, p.z, target,
                target >= 0 ? mMonsters[target].Kind : -1, best, goal.x, goal.z, world.MainPlayer.IsGrounded ? 1 : 0, mLateral, GetNature().Height(p.x, p.z), mWayShow, mWayDistance, mTroubleNear >= 0 ? mTroubles[mTroubleNear].Kind : -1);
            Log("[PILOT]   move %d fast %d busy %d hold %d speed %.1f yaw %.2f fighting %d index %d\n", static_cast<int>(session.ScriptedMove), session.ScriptedFast ? 1 : 0, GetNyxaraKit().Busy() ? 1 : 0, mPilotHold ? 1 : 0, world.MainPlayer.MoveSpeed, world.MainCamera.Yaw, mFighting ? 1 : 0, mIndex);
            frames = 0; span = 0;
        }
    }

    // A title shown small at the top of the screen for a few seconds (a region, a guardian, the finale).
    void Journey::Announce(const std::wstring& label, const std::wstring& title, const std::wstring& line, float seconds)
    {
        if (mBanners.size() < 4) mBanners.push_back({label, title, line, seconds});
    }

    // A small panel at the right edge: what a chest held, or that the journal has something new.
    void Journey::Notify(const HudArt::Sprite& icon, Color tint, const std::wstring& title, const std::wstring& text, float seconds)
    {
        if (mToasts.size() >= static_cast<size_t>(MaxToasts)) mToasts.erase(mToasts.begin());
        mToasts.push_back({&icon, tint, title, text, seconds});
    }

    void Journey::ReachEnd(int part)
    {
        { char line[32]; std::snprintf(line, sizeof line, "voice/end_%d", part); Sound::Narrate(line); }
        if (part <= mJournal.EndReached) return;
        mJournal.EndReached = part; mJournal.Unread |= 1u << Story::End;
    }

    // F1 opens and closes the story journal, M the world map (one at a time). While either is open the road
    // stands still; the journal's keys turn its pages.
    void Journey::UpdateJournal(float realDt, bool inputAllowed)
    {
        auto& session = GameSession();
        const bool focused = inputAllowed && !session.Unattended;
        const int keys[JournalKeyCount] = {VK_F1, 'A', VK_LEFT, 'D', VK_RIGHT, 'W', VK_UP, 'S', VK_DOWN, VK_PRIOR, VK_NEXT, 'M', 'I', VK_RETURN, VK_SPACE};
        bool down[JournalKeyCount] = {}, pressed[JournalKeyCount] = {};
        for (int i = 0; i < JournalKeyCount; ++i)
        {
            down[i] = focused && IsDoorwaysKeyDown(keys[i]);
            pressed[i] = down[i] && !mJournalKeys[i];
            mJournalKeys[i] = down[i];
        }
        bool journal = mJournalOpen, map = mMapOpen, growth = mGrowthOpen, pause = mPauseOpen, guide = mGuideOpen;
        if (session.GuideRequested && inputAllowed)
        {   // "Guide" on the start screen: play has started only to show it
            session.GuideRequested = false;
            guide = true; mGuideFromStart = true; mGuidePage = 0;
        }
        const bool escape = session.EscapePressed;             // Esc, or Start on a controller (the engine tells us)
        session.EscapePressed = false;
        const bool settings = Settings::IsOpen();              // her settings window is over her menu and has the keys
        mUiFocused = focused;
        {   // the pointer: while one of her windows is open it is free (FreeCursor); it chooses what it moves over, a click takes it
            float mx = -1, my = -1;
            bool button = false;
            if (focused && (mPauseOpen || mGrowthOpen))
            {
                POINT point{};
                if (GetCursorPos(&point) && ScreenToClient(GetForegroundWindow(), &point)) { mx = static_cast<float>(point.x); my = static_cast<float>(point.y); }
                button = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
            }
            const bool click = button && !mMouseWas, moved = std::abs(mx - mMouseX) + std::abs(my - mMouseY) > .5f;
            mMouseWas = button; mMouseX = mx; mMouseY = my;
            if (!settings && mx >= 0 && (moved || click))
            {
                const auto point = [&](int group, int& row)
                {
                    const int hit = Pointer::Hit(group, mx, my);
                    if (hit < 0) return;
                    if (hit != row) { row = hit; Sound::PlayUi("ui/move", .5f); }
                    if (click) pressed[13] = true;             // as Enter on that row
                };
                if (mPauseOpen) point(Pointer::PauseRow, mPauseRow);
                else if (mGrowthOpen)
                {
                    if (mGrowthPage == 0) point(Pointer::GrowthCard, mGrowthRow); else point(Pointer::RuneCard, mRuneRow);
                    if (click && Pointer::Hit(Pointer::PageKey, mx, my) >= 0) pressed[3] = true;   // the other page, as D
                    if (click && Pointer::Hit(Pointer::CloseKey, mx, my) >= 0) pressed[12] = true; // CLOSE, as I
                }
            }
        }
        if (settings)
        {
            if (escape) Settings::Back();
            for (bool& p : pressed) p = false;
        }
        else if (escape)
        {   // Esc closes whatever is open; with nothing open it opens her menu
            if (journal || map || growth || pause || guide) journal = map = growth = pause = guide = false;
            else { pause = true; mPauseRow = 0; }
        }
        else if (mPauseOpen)
        {   // her menu: W / S choose, Enter or Space takes the row
            const int move = (pressed[7] || pressed[8] ? 1 : 0) - (pressed[5] || pressed[6] ? 1 : 0);
            mPauseRow = (mPauseRow + move + PauseRows) % PauseRows;
            if (move != 0) Sound::PlayUi("ui/move", .5f);
            if (pressed[13] || pressed[14])
            {
                using Request = DoorwaysGameSession::Request;
                switch (mPauseRow)
                {
                case 0: pause = false; break;
                case 1: pause = false; growth = true; break;
                case 2: pause = false; journal = true; break;
                case 3: pause = false; map = true; break;
                case 4: Settings::Open(); break;                   // her own settings window; her menu is still open when it closes
                case 5: pause = false; guide = true; mGuideFromStart = false; mGuidePage = 0; break;
                case 6: pause = false; Save(); session.MenuRequest = Request::MainMenu; break;
                default: Save(); session.MenuRequest = Request::Exit; break;
                }
                pressed[13] = pressed[14] = false;                 // the same press must not also buy or set something
            }
            pressed[0] = pressed[11] = pressed[12] = false;        // F1, M and I wait while her menu is open
        }
        else if (mGuideOpen)
        {   // the guide: A / D turn the page
            const int turn = (pressed[3] || pressed[4] ? 1 : 0) - (pressed[1] || pressed[2] ? 1 : 0);
            const int page = std::clamp(mGuidePage + turn, 0, Guide::PageCount - 1);
            if (page != mGuidePage) { mGuidePage = page; Sound::PlayUi("ui/page", .6f); }
            pressed[0] = pressed[11] = pressed[12] = false;
        }
        if (pressed[0]) { journal = !journal; map = growth = false; }
        if (pressed[11]) { map = !map; journal = growth = false; }
        if (pressed[12]) { growth = !growth; journal = map = false; }
        // a menu or another window took over: everything closes
        if (!inputAllowed) journal = map = growth = guide = pause = false;
        if (journal || map || growth) guide = false;
        if (mJournalForced > 0) journal = mTime > 1.5f;        // capture modes
        if (mMapForced) map = mTime > 1.5f;
        if (mGrowthForced) growth = mTime > 1.5f;
        if (mPauseForced || (settings && session.Unattended)) pause = mTime > 1.5f;   // (the settings window held open for a capture stands over her menu)
        if (!pause && settings && !session.Unattended) Settings::Close();
        if (mGuideForced > 0) { guide = mTime > 1.5f; mGuidePage = std::clamp(mGuideForced - 1, 0, Guide::PageCount - 1); }
        const bool was = mJournalOpen || mMapOpen || mGrowthOpen || mPauseOpen || mGuideOpen, now = journal || map || growth || pause || guide;
        if (journal != mJournalOpen || map != mMapOpen || growth != mGrowthOpen || pause != mPauseOpen || guide != mGuideOpen) Sound::PlayUi(now ? "ui/open" : "ui/close", .7f);
        if (mGuideOpen && !guide && mGuideFromStart)
        {   // it came from the start screen and goes back there
            mGuideFromStart = false;
            session.MenuRequest = DoorwaysGameSession::Request::MainMenu;
        }
        if (mJournalOpen && !journal) Sound::StopNarration();
        if (now != was)
        {
            if (now) GetNyxaraKit().SetInputBlocked(true); else mKitRelease = true;
            if (now)
            {   // she cannot walk, jump or open the inventory behind the journal or the map
                mSuppressedInPlay = session.SuppressedActions;
                for (const auto action : {DoorwaysInputAction::MoveForward, DoorwaysInputAction::MoveBackward, DoorwaysInputAction::MoveLeft,
                         DoorwaysInputAction::MoveRight, DoorwaysInputAction::JumpOrAscend, DoorwaysInputAction::DescendFlight,
                         DoorwaysInputAction::Dodge, DoorwaysInputAction::ToggleInventory})
                    session.SuppressedActions.push_back(action);
            }
            else session.SuppressedActions = mSuppressedInPlay;
        }
        session.FreeCursor = now;                              // the pointer shows and the mouse leaves the camera alone
        if (now) mKitRelease = false;
        else if (mKitRelease && (GetAsyncKeyState(VK_LBUTTON) & 0x8000) == 0)
        {   // the click that closed a window must not also be a sword blow
            mKitRelease = false; GetNyxaraKit().SetInputBlocked(false);
        }
        if (journal && !mJournalOpen)
        {
            mJournal.Scroll = 0;
            if (mJournalForced > 0) mJournal.Page = std::clamp(mJournalForced - 1, 0, Story::PageCount - 1);
            else for (int page = Story::PageCount - 1; page >= 0; --page)
                if (mJournal.Unread & (1u << page)) mJournal.Page = page;   // open on what is new
        }
        mJournalOpen = journal; mMapOpen = map; mGrowthOpen = growth; mPauseOpen = pause; mGuideOpen = guide;
        mGuideFade = std::clamp(mGuideFade + (mGuideOpen ? 1.f : -1.f) * realDt / JournalFadeSeconds, 0.f, 1.f);
        mPauseFade = std::clamp(mPauseFade + (mPauseOpen ? 1.f : -1.f) * realDt / JournalFadeSeconds, 0.f, 1.f);
        mGrowthFade = std::clamp(mGrowthFade + (mGrowthOpen ? 1.f : -1.f) * realDt / JournalFadeSeconds, 0.f, 1.f);
        mGrowthFlash = std::max(0.f, mGrowthFlash - realDt * 2.5f);
        if (mGrowthOpen && (pressed[1] || pressed[2] || pressed[3] || pressed[4]))
        {   // A / D: the other page of her window
            mGrowthPage = 1 - mGrowthPage; Sound::PlayUi("ui/page", .6f);
        }
        if (mGrowthOpen && mGrowthPage == 1)
        {   // what she carries: W / S choose a rune, Enter or Space sets it in her blades (or takes it out)
            const int move = (pressed[7] || pressed[8] ? 1 : 0) - (pressed[5] || pressed[6] ? 1 : 0);
            mRuneRow = (mRuneRow + move + Collection::RuneCount) % Collection::RuneCount;
            if (move != 0) Sound::PlayUi("ui/move", .5f);
            if (pressed[13] || pressed[14])
            {
                if (mCollection.Runes[mRuneRow] > 0)
                {
                    mCollection.Set = mCollection.Set == mRuneRow ? -1 : mRuneRow;
                    mGrowthFlash = 1; Sound::PlayUi("ui/buy", .9f); Save();
                }
                else Sound::PlayUi("ui/deny", .7f);
            }
        }
        if (mGrowthOpen && mGrowthPage == 0)
        {   // W / S choose, Enter or Space spends crystals on the chosen row
            const int move = (pressed[7] || pressed[8] ? 1 : 0) - (pressed[5] || pressed[6] ? 1 : 0);
            mGrowthRow = (mGrowthRow + move + Growth::RowCount) % Growth::RowCount;
            if (move != 0) Sound::PlayUi("ui/move", .5f);
            if ((pressed[13] || pressed[14]) && !(Growth::Cost(mGrowth, mGrowthRow) > 0 && mGrowth.Crystals >= Growth::Cost(mGrowth, mGrowthRow))) Sound::PlayUi("ui/deny", .7f);
            const int cost = Growth::Cost(mGrowth, mGrowthRow);
            if ((pressed[13] || pressed[14]) && cost > 0 && mGrowth.Crystals >= cost)
            {
                mGrowth.Crystals -= cost; ++mGrowth.Level[mGrowthRow];
                mGrowthFlash = 1; mGrowthFlashRow = mGrowthRow; Sound::PlayUi("ui/buy", .9f);
                Log("[JOURNEY] growth: row %d to %d for %d crystals (%d left).\n", mGrowthRow, mGrowth.Level[mGrowthRow], cost, mGrowth.Crystals);
                Save();
            }
        }
        mJournal.Open = std::clamp(mJournal.Open + (mJournalOpen ? 1.f : -1.f) * realDt / JournalFadeSeconds, 0.f, 1.f);
        mMapFade = std::clamp(mMapFade + (mMapOpen ? 1.f : -1.f) * realDt / JournalFadeSeconds, 0.f, 1.f);
        mJournal.CurrentChapter = mStage;
        mJournal.MemoriesFound = mLore; mJournal.PlacesFound = PlaceBits();
        if (!mJournalOpen) return;
        const int turn = (pressed[3] || pressed[4] ? 1 : 0) - (pressed[1] || pressed[2] ? 1 : 0);
        if (turn != 0) { mJournal.Page = (mJournal.Page + turn + Story::PageCount) % Story::PageCount; mJournal.Scroll = 0; Sound::PlayUi("ui/page", .6f); Sound::StopNarration(); }
        // R: the storyteller reads the legend aloud (the other pages are told on the road, as they happen)
        if (mJournal.Page == Story::Legend && focused && IsDoorwaysKeyDown('R') && !Sound::Narrating()) Sound::Narrate("voice/legend");
        const float scroll = (down[7] || down[8] ? 1.f : 0.f) - (down[5] || down[6] ? 1.f : 0.f) + (pressed[10] ? 8.f : 0.f) - (pressed[9] ? 8.f : 0.f);
        mJournal.Scroll = std::clamp(mJournal.Scroll + scroll * JournalScrollSpeed * realDt, 0.f, mJournal.Overflow);
        mJournal.Unread &= ~(1u << mJournal.Page);
    }

    // Which city she is in. Entering one shows its name; the first time, it also heals her and gives its gift
    // (Story::Cities; the gifts take effect through Gift() where the numbers are used).
    void Journey::UpdateCities(WorldState& world, CombatSystem& combat)
    {
        int city = -1;
        if (!(mS <= 1 && mArenasCleared == 0))
            for (int i = 0; i < static_cast<int>(mCities.size()); ++i)
                if (mS >= mCities[i].S0 && mS <= mCities[i].S1 && std::abs(mLateral) <= mSamples[mIndex].W + CityReach) city = i;   // in its streets, not on the hill above it
        if (city == mCity) return;
        mCity = city;
        if (city < 0) return;
        const Story::City& words = Story::Cities[city];
        Announce(std::wstring(L"CITY ") + Ui::Roman(city + 1) + L" OF VII  -  " + Ui::Upper(words.Land), Ui::Upper(words.Name), words.Known, 5.5f);
        Sound::Play("world/bell", .8f, 0);
        if (mCities[city].Visited) return;
        mCities[city].Visited = true;
        { char line[32]; std::snprintf(line, sizeof line, "voice/city_%d", city + 1); Sound::Narrate(line); }
        Sound::Play("world/gift", .8f, 0);
        if (combat.PlayerActionsAllowed()) combat.RestorePlayerHealth(world, 100);
        if (city == 5) mFeathers += SeaWindFeathers;
        Notify(WorldMap::Emblem(city), Palette::GoldLight, Ui::Upper(words.Gift), std::wstring(words.GiftText) + L" Press M for the map.", 9);
        Notify(HudArt::IconBook, Palette::GoldLight, Ui::Upper(Collection::KeepsakeName(city)),
               L"A keepsake, and verse " + std::to_wstring(CitiesVisited()) + L" of 7 of the road song." + (CitiesVisited() >= 7 ? L" The song is whole: creatures leave more crystals." : L""), 8);
        GetNyxaraKit().RingEffect(Add(world.MainPlayer.Position, {0, .05f, 0}), 5.f, {1.f, .85f, .45f, 1}, 1.2f);
        Log("[JOURNEY] city %d reached at %.0f m: %ls.\n", city + 1, mS, words.Gift);
        Save();
    }

    // What the minimap and the world map show this frame.
    void Journey::FillMapView(const WorldState& world)
    {
        WorldMap::View& v = mMapView;
        v.Road = &mRoadPoints; v.Step = mStep; v.Walked = mS;
        v.Player = {world.MainPlayer.Position.x, world.MainPlayer.Position.z};
        v.Heading = world.MainPlayer.Yaw; v.Look = world.MainCamera.Yaw;
        v.Enemies.clear(); v.Chests.clear();
        const auto& enemies = GetNyxaraKit().Enemies();
        for (int i = 0; i < static_cast<int>(mMonsters.size()); ++i)
            if (mMonsters[i].Active && !mMonsters[i].Dying && mMonsters[i].Kind != ChestKind) v.Enemies.push_back({enemies[i].Pos.x, enemies[i].Pos.z});
        for (const auto& c : mChests)
            if (!c.Opened && !(c.Arena >= mArenasCleared && c.Tier > 0) && std::abs(c.P.x - v.Player.X) + std::abs(c.P.z - v.Player.Z) < MinimapRange * 2)
                v.Chests.push_back({c.P.x, c.P.z});
        if (v.Arenas.empty()) for (const auto& a : mArenas) v.Arenas.push_back({a.P.x, a.P.z});
        v.ArenasWon = mArenasCleared; v.Fighting = mFighting;
        v.City = mCity; v.NextCity = -1; v.NextCityDistance = 0;
        for (int i = 0; i < static_cast<int>(mCities.size()); ++i)
        {
            v.Cities[i] = {mCities[i].P.x, mCities[i].P.z}; v.Visited[i] = mCities[i].Visited;
            if (v.NextCity < 0 && mCities[i].S0 > mS) { v.NextCity = i; v.NextCityDistance = mCities[i].S0 - mS; }
        }
        v.MountainDistance = std::max(0.f, static_cast<float>(mSamples.size() - 1) * mStep - mS);
    }

    // Begins the journey again from the start of the road: every arena, chest, memory and the finale are as on the first day.
    void Journey::Restart(WorldState& world, CombatSystem& combat)
    {
        for (int i = 0; i < static_cast<int>(mMonsters.size()); ++i) Release(i);
        for (auto& c : mChests) { c.Opened = false; c.Open = 0; c.Slot = -1; }
        mArenasCleared = mGold = mFeathers = mLore = mDeaths = 0; mPlaySeconds = 0; mEmber = 0; mGrowth = {}; mCollection = {}; mFormShown = 0;
        mFighting = false; mCompleted = false; mWave = mWaves = 0; mWaveDelay = 0; mQueue.clear();
        mFinale = Finale::None; mShownStage = -1; mPatrolNext = 0; mPendingTeleport = false; mWasDead = false;
        GetAmiraniMountain().SetFreed(false); GetAmiraniMountain().SetEagleAway(false);
        Teleport(world, StartS); mStage = 0;
        for (auto& c : mCities) c.Visited = false;
        for (auto& site : mSites) site.Found = false;
        for (auto& t : mTraps) { t.Won = t.In = t.Entered = false; t.State = t.Count = 0; t.Slot = -1; t.Timer = t.Next = 0; }
        mStrikes.clear();
        mCity = -1; mWall = 0; mWallArena = -1;
        combat.RestorePlayerHealth(world, 100);
        GetNyxaraKit().ResetCooldowns();
        mBanners.clear(); mBannerTime = 0; mToasts.clear();
        mJournal.ChaptersReached = mJournal.EndReached = 0; mJournal.Unread = 0;
        Announce(L"", L"THE ROAD BEGINS AGAIN", L"Seven years lie ahead of you once more.", 5);
        mHere = world.MainPlayer.Position; mHasSavePoint = false; mAlive = true;
        Log("[JOURNEY] restarted: back at the start of the road, nothing won.\n");
        Save();
    }

    // ================================================================ update
    void Journey::Update(DoorwaysGameHost& host, float dt, float realDt, bool inputAllowed)
    {
        if (!mReady) return;
        auto& world = host.World; auto& combat = host.Combat;
        auto& kit = GetNyxaraKit();
        mTime += realDt;
        mPlaySeconds += dt;
        if (static bool placed = false; !placed && mPilot)
        {   // testing: stand her before a trouble (or beside it, off the road) for a capture
            placed = true;
            if (const float at = EnvFloat(AtEnvironmentVariable, -1); at >= 0)
            {   // testing: she stands at this many metres along the road
                Teleport(world, at); mPlaced = true; mPilotHold = EnvFloat("CAUCASIAN_EAGLE_GO", 0) <= 0;
                Log("[JOURNEY] test: at %.0f m.\n", at);
            }
            if (const int trap = static_cast<int>(EnvFloat(TrapEnvironmentVariable, 0)); trap != 0 && std::abs(trap) <= static_cast<int>(mTraps.size()))
            {   // testing: she stands before this trap, or in its middle
                const Trap& t = mTraps[std::abs(trap) - 1];
                Teleport(world, trap < 0 ? t.S - 1 : t.S - (t.Kind == TrapGate ? 16.f : t.Length * .5f + 14.f));
                mPlaced = true; mPilotHold = EnvFloat("CAUCASIAN_EAGLE_GO", 0) <= 0;
                Log("[JOURNEY] test: at trap %d, kind %d, %.0f m.\n", std::abs(trap), t.Kind, t.S);
            }
            const int which = static_cast<int>(EnvFloat(TroubleEnvironmentVariable, 0));
            if (which != 0 && std::abs(which) <= static_cast<int>(mTroubles.size()))
            {
                const Trouble& t = mTroubles[std::abs(which) - 1];
                Teleport(world, t.S - (t.Kind == 1 ? 6.f : 13.f));
                if (which < 0)
                {
                    auto& p = world.MainPlayer;
                    p.Position.x += mSamples[mIndex].Nx * 30; p.Position.z += mSamples[mIndex].Nz * 30;
                    p.Position.y = GetNature().Height(p.Position.x, p.Position.z) + .3f; p.GroundY = p.Position.y;
                }
                mPilotHold = true; mPlaced = true;
                Log("[JOURNEY] test: at trouble %d, kind %d, %.0f m.\n", std::abs(which), t.Kind, t.S);
            }
        }
        if (!mPlaced)
        {   // a new journey begins on the road, before its first gate (the engine's spawn point is the same place)
            mPlaced = true;
            if (mArenasCleared == 0 && !mPendingTeleport) Teleport(world, StartS);
        }
        if (mPendingTeleport)
        {
            mPendingTeleport = false;
            WakeAtSavePoint(world);
        }
        // death: the fight is undone; she lies where she fell for a moment, then wakes where the game was last saved.
        // The engine's panel is off (OwnDeath): the game asks for the respawn itself, and moves her when she is alive again.
        const bool alive = combat.PlayerActionsAllowed();
        mAlive = alive; mHere = world.MainPlayer.Position;
        const auto undoFight = [&]
        {
            for (int i = 0; i < static_cast<int>(mMonsters.size()); ++i)
                if (mMonsters[i].Active && mMonsters[i].Kind < ChestKind) Release(i);
            mFighting = false; mQueue.clear();
            if (mFinale == Finale::Fight || mFinale == Finale::Words) { mFinale = Finale::None; GetAmiraniMountain().SetEagleAway(false); }
        };
        const auto toCheckpoint = [&]
        { WakeAtSavePoint(world); };
        if (!alive)
        {
            if (!mWasDead) { mDeadFor = 0; mRespawnAsk = 0; Announce(L"", L"NYXARA HAS FALLEN", L"She wakes where the road was last saved.", DeathSeconds + 1.5f); }
            mDeadFor += realDt;
            if (mDeadFor >= DeathSeconds && (mRespawnAsk -= realDt) <= 0)
            {   // (the engine refuses until its own delay has passed: asked again twice a second)
                mRespawnAsk = .5f;
                // the engine wakes her on the road beside the saved point (ground it is sure of); WakeAtSavePoint then puts her on the point itself
                const int beside = mHasSavePoint ? Nearest(mSavePoint.x, mSavePoint.z, -1, 0)
                                                 : std::clamp(static_cast<int>((mArenasCleared > 0 ? mArenas[std::min(mArenasCleared, static_cast<int>(mArenas.size())) - 1].S : StartS) / mStep), 0, static_cast<int>(mSamples.size()) - 1);
                GameSession().SpawnPosition = mSamples[beside].P; GameSession().SpawnYaw = std::atan2(mSamples[beside].Tx, mSamples[beside].Tz);
                const auto& life = combat.PlayerLife();
                const bool taken = combat.RequestRespawn({life.Life, life.Death.Event, life.Death.Destination});
                if (taken) Log("[JOURNEY] she has lain %.1f s: she wakes." "\n", mDeadFor);
            }
        }
        if (!alive && !mWasDead)
        {
            mWasDead = true; ++mDeaths; undoFight();
            Sound::Play("nyxara/death", 1, 0); Sound::StopNarration();
            Log("[JOURNEY] death %d at %.0f m, %.0f s played (arenas won %d).\n", mDeaths, mS, mPlaySeconds, mArenasCleared);
        }
        else if (alive && mWasDead)
        {
            mWasDead = false; toCheckpoint();
            GameSession().SpawnPosition = StartPoint(); GameSession().SpawnYaw = 0;   // (as it was: where a session begins)
            Log("[JOURNEY] respawned: back at %.0f m.\n", mS);
        }

        const float before = mS;
        if (static const int roof = static_cast<int>(EnvFloat(RoofEnvironmentVariable, 0)); roof > 0 && roof <= static_cast<int>(mBuildings.size()))
        {   // a test of roofs: she is dropped from 4 m over the middle of building roof-1 and must come to rest on it
            static float clock = 0, said = 0; static bool dropped = false;
            clock += realDt;
            const Building& b = mBuildings[roof - 1];
            auto& pl = world.MainPlayer;
            if (!dropped && clock > 10)
            {
                dropped = true; mPilotHold = true;
                pl.Position = {b.P.x, TopAt(b.P.x, b.P.z) + 4.f, b.P.z}; pl.VerticalVelocity = 0; pl.IsGrounded = false;
            }
            if ((said -= realDt) <= 0)
            {
                said = clock > 10 && clock < 12 ? .1f : 1.f;
                Log("[ROOF] t=%.1f building %d model %d x=%.2f z=%.2f y=%.2f top=%.2f land=%.2f grounded=%d flight=%d support=%.2f\n", clock, roof - 1, b.Model, pl.Position.x, pl.Position.z, pl.Position.y,
                    TopAt(pl.Position.x, pl.Position.z), GetNature().Height(pl.Position.x, pl.Position.z), pl.IsGrounded ? 1 : 0,
                    pl.TraversalMode == DoorwaysPlayerTraversalMode::Flight ? 1 : 0, GameSession().SupportY);
            }
        }
        if (!mShowcase) Leash(world);
        UpdateWay(world, realDt);
        if (!mShowcase && alive && mS < 20 && before > 150 && mArenasCleared > 0)
        {   // she was far down the road and is suddenly back at its start: the engine respawned her there.
            // (Second net for the death handling above, in case the game is not updated while the death screen shows.)
            // The engine can hold her there for several frames: that is one death, counted and reported once.
            const bool first = mTime - mRespawnSeen > 3.f;
            mRespawnSeen = mTime;
            if (!mWasDead && first) ++mDeaths;
            mWasDead = false; undoFight(); toCheckpoint();
            if (first) Log("[JOURNEY] respawn seen at the start of the road: back at %.0f m.\n", mS);
        }
        if (mStage != mShownStage && !mShowcase && mS > 1)
        {
            mShownStage = mStage;
            Announce(std::wstring(L"CHAPTER ") + Ui::Roman(mStage + 1), Ui::Upper(Story::Chapters[mStage].Title), L"", 5);
            { char line[32]; std::snprintf(line, sizeof line, "voice/chapter_%02d", mStage + 1); Sound::Narrate(line); }
            if (mStage + 1 > mJournal.ChaptersReached) { mJournal.ChaptersReached = mStage + 1; mJournal.Unread |= 1u << Story::Road; }
        }
        for (int i = 0; i < 12; ++i)
        {
            const float want = i == mStage ? 1.f : 0.f;
            mEnv[i] += (want - mEnv[i]) * std::min(1.f, realDt * .6f);
        }

        if (!mShowcase)
        {
            UpdatePatrols(world, combat);
            UpdateEncounter(world, combat, dt);
            UpdateFinale(world, combat, dt);
            UpdateChests(world);
            UpdateCities(world, combat);
            if (!mShowcase) UpdatePlaces(world);
            UpdateTroubles(world, combat, dt);
            UpdateTraps(world, combat, dt);
        }
        UpdateMonsters(world, combat, dt);

        // feathers and embers sharpen her blades (health never comes back by itself: only creatures, chests and won fights give it)
        mEmber = std::max(0.f, mEmber - dt);
        kit.SetDamageScale((1 + FeatherDamageBonus * static_cast<float>(mFeathers)) * (mEmber > 0 ? EmberDamage : 1.f) * (Gift(6) ? SvanSteelDamage : 1.f) * Growth::Damage(mGrowth) * Collection::Damage(mCollection, CitiesVisited()));
        kit.SetCooldownScale(Growth::Cooldown(mGrowth));
        GameSession().FastMultiplier = WingBoostMultiplier * Growth::Boost(mGrowth) * Collection::Boost(mCollection);
        if (!mShowcase && alive) UpdateFatherFeathers(world);
        const int form = Growth::Form(mGrowth);
        {
            const float tall = 1 + FormScale * static_cast<float>(form);
            world.AnimatedPlayerVisual.Scale = {tall, tall, tall};
        }
        if (form > mFormShown && alive)
        {   // all three of her things reached a new tier: she herself changes
            mFormShown = form;
            combat.RestorePlayerHealth(world, 100);
            const XMFLOAT4 light = form == 1 ? XMFLOAT4{.55f, .82f, 1.f, 1} : form == 2 ? XMFLOAT4{.35f, 1.f, .62f, 1} : XMFLOAT4{1.f, .86f, .45f, 1};
            kit.Effect(Add(world.MainPlayer.Position, {0, 1.3f, 0}), light, 120, 9.f, .34f);
            kit.RingEffect(Add(world.MainPlayer.Position, {0, .05f, 0}), 7.f, light, 1.6f);
            kit.Shake(.3f); Sound::Play("nyxara/evolve", 1, 0); Sound::Play("nyxara/say_evolve", 1, 0);
            Announce(L"NYXARA EVOLVES", Ui::Upper(Growth::FormName(form)), L"Wings, swords and armour answer her as one. Her wounds close.", 6);
            Log("[JOURNEY] form %d reached at %.0f s played.\n", form, mPlaySeconds);
        }
        else if (form < mFormShown) mFormShown = form;
        {   // a potion
            const bool key = inputAllowed && !GameSession().Unattended && !mJournalOpen && !mMapOpen && !mGrowthOpen && !mPauseOpen && !mGuideOpen && IsDoorwaysKeyDown(PotionKey);
            if (key && !mPotionKey && alive)
            {
                if (mGrowth.Potions <= 0) kit.Notice(L"No potions. Old gold chests hold them.", 2.2f);
                else if (combat.RestorePlayerHealth(world, PotionHealth()) > 0)
                {
                    --mGrowth.Potions; Sound::Play("nyxara/potion", .9f, 0);
                    kit.Effect(Add(world.MainPlayer.Position, {0, 1.2f, 0}), {1.f, .35f, .4f, 1}, 26, 3.5f, .24f);
                    Save();
                }
                else kit.Notice(L"She is not wounded.", 1.8f);
            }
            mPotionKey = key;
        }

        // arena walls: up while the fight lasts, then back into the ground
        if (mFighting && mArenasCleared < static_cast<int>(mArenas.size()) && mArenas[mArenasCleared].Kind != 2)
        {
            if (mWallArena != mArenasCleared || mWall <= 0) { mWallArena = mArenasCleared; kit.Shake(.35f); Sound::Play("combat/walls", 1, 0); }
            mWall = std::min(1.f, mWall + dt / WallRiseSeconds);
        }
        else mWall = std::max(0.f, mWall - dt / WallSinkSeconds);

        {   // what is heard all the time, and her feet and wings
            const bool boss = mFinale == Finale::Fight || (mFighting && mArenasCleared < static_cast<int>(mArenas.size()) && mArenas[mArenasCleared].Kind == 1);
            Sound::Scene scene;
            scene.Music = boss ? "music/boss" : mFighting ? "music/battle" : mCity >= 0 ? "music/city" : "music/road";
            scene.Wind = mCity >= 0 ? .3f : 1.f;
            scene.City = mCity >= 0 ? 1.f : 0.f;
            scene.Fire = mWall;
            const bool air = alive && kit.Airborne();
            scene.Flight = air ? 1.f : 0.f;
            if (air && !mSoundAir) Sound::Play("nyxara/wing", .8f);
            const float moved = LenXZ(Sub(world.MainPlayer.Position, mSoundAt));
            Sound::Walk(alive && !air && moved < 2.f ? moved : 0.f);
            if (!air && mSoundAir && alive) Sound::Play("nyxara/land", .6f);
            mSoundAir = air; mSoundAt = world.MainPlayer.Position;
            Sound::Update(realDt, scene);
        }
        UpdateJournal(realDt, inputAllowed);
        if (!mBanners.empty())
        {
            mBannerTime += realDt;
            if (mBannerTime >= mBanners.front().Seconds) { mBanners.erase(mBanners.begin()); mBannerTime = 0; }
        }
        for (auto& toast : mToasts) toast.Age += realDt;
        std::erase_if(mToasts, [](const Toast& toast) { return toast.Age >= toast.Seconds; });
        {   // F8: the game is saved here. If she falls, she wakes at this place.
            static const float testAt = EnvFloat(SaveKeyEnvironmentVariable, 0);
            const bool saveKey = GameSession().Unattended ? testAt > 0 && mTime > testAt && mTime < testAt + .3f
                                                          : inputAllowed && (GetAsyncKeyState(VK_F8) & 0x8000) != 0;
            if (saveKey && !mSaveKey && !mJournalOpen && !mMapOpen && !mPauseOpen && !mGuideOpen)
            {
                if (CanMark())
                {
                    Save(); Sound::PlayUi("ui/buy", .9f);
                    Notify(HudArt::IconBook, Palette::GoldLight, L"GAME SAVED", L"If you fall, you wake here.", 4);
                    Log("[JOURNEY] saved by key at %.0f m (%.1f %.1f %.1f)." "\n", mS, mHere.x, mHere.y, mHere.z);
                }
                else Notify(HudArt::IconBook, Palette::Silver, L"NOT NOW", mFighting ? L"You cannot save in the middle of a fight." : L"You cannot save here.", 3);
            }
            mSaveKey = saveKey;
        }
        // hold F9: begin the journey again (shown on screen while held; not while she is dead)
        const bool restartKey = GameSession().Unattended
            ? mRestartTest > 0 && mTime > mRestartTest && mTime < mRestartTest + RestartHoldSeconds + 1
            : inputAllowed && (GetAsyncKeyState(VK_F9) & 0x8000) != 0;
        if (restartKey && alive && !mJournalOpen && !mMapOpen && !mPauseOpen && !mGuideOpen)
        {
            mRestartHold += realDt;
            if (mRestartHold >= RestartHoldSeconds) { mRestartHold = 0; mRestartTest = 0; Restart(world, combat); }
        }
        else mRestartHold = 0;

        {   // Walking and flying are two ways of going, and only R changes one into the other; each change takes three
            // seconds. Walking: Shift runs, Space jumps. Flying (engine: DoorwaysGameSession::FreeFlight with
            // FreeFlightKeepAloft): W goes where the camera looks, Space held climbs, X held sinks, and touching the ground, fighting or
            // opening a window never puts her on foot. R in flight, close to the ground, lands her.
            auto& session = GameSession();
            const auto& pl = world.MainPlayer;
            const bool flying = pl.TraversalMode == DoorwaysPlayerTraversalMode::Flight;
            const bool windows = mJournalOpen || mMapOpen || mPauseOpen || mGuideOpen || mGrowthOpen;
            int index = mIndex;
            // her height over what she would land on: the ground, or a building's top under her
            const float height = (std::max)(0.f, pl.Position.y - (std::max)(GroundAt(pl.Position.x, pl.Position.z, index), TopAt(pl.Position.x, pl.Position.z)));
            // Her ceiling is over the ground under her, not over where she took off: the road climbs 60 m on its way to
            // the mountain, and a ceiling fixed at the take-off would come down to the ground. (The engine measures it
            // from the take-off height, so it is given the difference every frame.)
            session.FreeFlightCeiling = (std::max)(.1f, (std::max)(GetNature().Height(pl.Position.x, pl.Position.z), TopAt(pl.Position.x, pl.Position.z)) + FlightCeiling - pl.JumpFlightLaunchY);
            const bool key = !windows && mUiFocused && alive && !mPilot && IsDoorwaysKeyDown('R');
            const bool asked = mLandAsk;
            const bool pressed = (key && !mModeKey) || asked;
            mModeKey = key; mLandAsk = false;
            if (flying && !mFlying) Notify(HudArt::IconWings, Palette::Silver, L"IN FREE FLIGHT", L"W flies where you look. Her wings last 30 seconds. Come down low, then R lands.", 5);
            // (R no longer takes her up: Space held 1 s does (3 s until 2026-11-19, 1.5 s until 2026-11-21), and her flying energy lasts 30 s: NyxaraKit. Owner, 2026-11-18.)
            if (pressed && flying && !mLanding)
            {
                if (height <= FlightLandReach || asked) { mLanding = true; mLandTime = FlightLandSeconds; Sound::Play("nyxara/wing", .8f); }
                else Notify(HudArt::IconWings, Palette::Silver, L"TOO HIGH TO LAND", L"Fly down close to the ground, then press R.", 3);
            }
            if (!flying)
            {
                session.FreeFlightEnd = false;
                if (mFlying) { Sound::Play("nyxara/land", .6f); Notify(HudArt::IconWings, Palette::Silver, L"ON FOOT", L"Shift runs; Ctrl walks; Space jumps. Hold Space 1 second to fly.", 4); }
                mLanding = false; session.FreeFlightLandSpeed = 0;
            }
            else if (mLanding)
            {
                // the change to walking takes FlightLandSeconds whatever her height: she sinks at height / time left,
                // and only when the time is up does the engine end the flight (FreeFlightEnd), on the ground
                mLandTime -= realDt;
                session.FreeFlightLandSpeed = mLandTime > 0 ? (std::max)(FlightLandMinSpeed, height / (std::max)(mLandTime, .05f)) : 4.f;
                session.FreeFlightEnd = mLandTime <= 0;
            }
            mFlying = flying;
            // on the ground she is on foot (the autopilot of the tests still soars low, as the game was balanced)
            mOnFoot = !flying && !mPilot;
            if (mWingSpeed <= 0) mWingSpeed = world.MainPlayer.MoveSpeed;
            // (times the kit's scale: 0 while one of her moves carries her, slower when she steps back)
            world.MainPlayer.MoveSpeed = (mOnFoot ? FootSpeed : mWingSpeed) * GetNyxaraKit().SpeedScale();
            if (mOnFoot) session.FastMultiplier = FootRunSpeed / FootSpeed;          // Shift runs (in the air it is set with her growth, above)
            GetNyxaraKit().SetOnFoot(mOnFoot);
            GetNyxaraKit().SetHeightOverGround(height);                              // her landing reaches for the ground
        }
        if (mPilot) UpdatePilot(world, combat, realDt);
    }

    // ================================================================ atmosphere
    void Journey::StyleEnvironment(EnvironmentSettings& e) const
    {
        if (!mReady) return;
        XMFLOAT3 fog{}, ambient{}, light{}; float end = 0, strength = 0, total = 0;
        for (int i = 0; i < 12; ++i)
        {
            const float w = mEnv[i]; total += w;
            fog = Add(fog, Mul(Air[i].Fog, w)); ambient = Add(ambient, Mul(Air[i].Ambient, w)); light = Add(light, Mul(Air[i].Light, w));
            end += Air[i].FogEnd * w; strength += Air[i].FogStrength * w;
        }
        if (total < 1e-3f) return;
        const float inv = 1 / total;
        e.Fog.Color = {fog.x * inv, fog.y * inv, fog.z * inv, 1};
        e.Fog.EndDistance = end * inv;
        e.Fog.Strength = strength * inv;
        e.Lighting.AmbientLight.Color = {ambient.x * inv, ambient.y * inv, ambient.z * inv, 1};
        e.Lighting.DirectionalLight.Color = {light.x * inv, light.y * inv, light.z * inv, 1};
    }

    // ================================================================ draw
    // The creatures as they are now, the road's or the mountain's: their bodies on their joints, and their health
    // over their heads (a boss's is on the screen).
    // No health bar over a creature or a link of the Kaji chain since 2026-11-20 (the owner: "in game, just hide all
    // monster's health bar"; they were boxes turned to the camera over its head, as the Character Lab's stations still
    // have them, DrawCreatureStations). A boss's health is still at the top of the screen (DrawHud; the Eagle's Ascent's
    // MountainBoss).
    void Journey::DrawMonsters(Renderer& renderer, const WorldState&, const XMMATRIX& viewProjection)
    {
        const auto& enemies = GetNyxaraKit().Enemies();
        ID3D11ShaderResourceView* white = renderer.mWhiteTextureView.Get();
        for (int i = 0; i < static_cast<int>(mMonsters.size()); ++i)
        {
            const Monster& m = mMonsters[i];
            if (!m.Active || m.Kind == ChestKind) continue;
            const auto& e = enemies[i];
            const KindDef& def = Kinds[m.Kind];
            const float fade = m.Dying ? std::clamp(m.Death / .55f, 0.f, 1.f) : Smooth(m.Spawn, 0, 1);   // (a body she finished lies first: Linger)
            const XMFLOAT3 feet{e.Pos.x, e.Pos.y - 1.3f + e.Lift, e.Pos.z};
            const bool flash = e.Flash > 0 && !m.Dying;
            if (m.Kind == LinkKind)
            {   // a link of the Kaji chain over their press: dark iron, white-hot while her blows bite
                const bool open = m.Stage != 0;
                const Material iron = Surface(mPropModels[3].Texture.Get(), flash ? XMFLOAT4{3, 3, 3, 1} : open ? XMFLOAT4{1.8f, .8f, .25f, 1} : XMFLOAT4{.26f, .25f, .28f, 1}, flash || open ? 1.f : .04f);
                const XMMATRIX turn = XMMatrixRotationY(e.Yaw), where = XMMatrixTranslation(e.Pos.x, e.Pos.y, e.Pos.z);
                for (const float s : {-1.f, 1.f})
                {
                    renderer.DrawBox(XMMatrixScaling(.55f, 3.4f * fade, .55f) * XMMatrixTranslation(s * 1.05f, 0, 0) * turn * where, viewProjection, iron);
                    renderer.DrawBox(XMMatrixScaling(2.65f * fade, .55f, .55f) * XMMatrixTranslation(0, s * 1.45f, 0) * turn * where, viewProjection, iron);
                }
                continue;
            }
            if (m.Kind == ChainKind)
            {   // an iron anchor block wound with chain
                const Material iron = Surface(white, flash ? XMFLOAT4{.42f, .46f, .52f, 1} : XMFLOAT4{.10f, .11f, .13f, 1}, flash ? .35f : .08f);
                renderer.DrawBox(XMMatrixScaling(3.2f * fade, 3.0f * fade, 3.2f * fade) * XMMatrixRotationY(.4f) * XMMatrixTranslation(feet.x, feet.y + 1.5f, feet.z), viewProjection, iron);
                renderer.DrawBox(XMMatrixScaling(4.0f * fade, .6f, 4.0f * fade) * XMMatrixTranslation(feet.x, feet.y + .3f, feet.z), viewProjection, iron);
                continue;
            }
            const Model& model = mModels[m.Kind];
            const bool rigged = model.Rig.Kind != CreatureRig::Type::None, legs = model.Rig.Kind == CreatureRig::Type::Biped;
            const Look look = LookOf(i);
            if (look.Hidden) continue;   // (a Kaji in the middle of its step through fire)
            const float walk = look.Pose.Walk;
            float pitch = .10f * walk * std::cos(look.Pose.Heading), roll = .05f * walk * std::sin(m.Stride);
            // its body rises and falls with its steps (two-legged: its feet keep it on the ground, BuildCreaturePalette)
            float lift = legs ? 0.f : std::abs(std::sin(m.Stride)) * .07f * def.Height * walk * (def.Hover > 0 ? 0.f : 1.f);
            float forward = 0;
            if (m.Windup >= 0) { const float t = look.Pose.Windup; pitch = -.32f * std::sin(t * Pi * .5f); if (!legs) lift += .04f * def.Height * t; }
            if (m.Lunge > 0) { const float t = look.Pose.Strike; pitch = .45f * t; forward = (.5f * def.Radius * t + .3f * t) * look.Forward; }
            if (rigged) { pitch *= .25f; roll *= .4f; }   // the joints do the leaning; the whole body only follows a little
            if (m.Hover < 0) pitch += .25f;
            pitch += look.Pitch; roll += look.Roll; lift += look.Lift;
            // (doomed, dazed, it comes down onto the ground for her finishing kill, and lies there dead)
            const float landed = m.Dying || !e.Alive ? 0.f : 1 - std::clamp(e.Daze, 0.f, 1.f);
            const float hover = std::max(0.f, def.Hover) * (1 + .25f * std::sin(m.Phase * 2.2f)) * look.Hover * landed + look.Rise;
            // (dying it sinks away; on its knees, doomed, it is let down onto them: NyxaraKit::Wraith::KneelDrop)
            const float sink = m.Dying ? (1 - fade) * def.Height * .3f : 0.f;
            const XMFLOAT3 at{feet.x + std::sin(e.Yaw) * forward, feet.y + lift + hover - sink - NyxaraKit::Wraith::KneelDrop(e.Knee, e.Kneel), feet.z + std::cos(e.Yaw) * forward};
            const float height = def.Height * (m.Dying ? .35f + .65f * fade : .25f + .75f * fade);
            const XMFLOAT4 tint = flash ? XMFLOAT4{3, 3, 3, 1} : XMFLOAT4{MonsterTint, MonsterTint, MonsterTint, 1};
            const XMFLOAT3 heldNeck{e.HeldNeck.x, e.HeldNeck.y - sink, e.HeldNeck.z}, heldFeet{e.HeldFeet.x, e.HeldFeet.y - sink, e.HeldFeet.z};
            const XMMATRIX place = e.Hold > 0 ? HeldPlace(model.Min, model.Max, model.Rig, def.Height, e.Yaw, feet, e.Hold, heldNeck, heldFeet)   // in her hold, or fallen
                                              : Place(model.Min, model.Max, height, e.Yaw + look.Yaw, at, pitch + (m.Dying ? (1 - fade) * -1.2f : 0.f), roll);
            const Material skin = Surface(model.Texture.Get(), tint, flash ? 1.f : MonsterEmission, false, model.Normal.Get());
            if (rigged)
            {   // limbs, spine and head move on their own joints
                CreaturePose pose = look.Pose;
                pose.Death = m.Dying ? 1 - fade : 0.f;
                if (e.Hold > 0)
                {   // limp in her hold
                    pose.Walk = 0; pose.Windup = 0; pose.Strike = 0; pose.Action = 0; pose.Ready = 0; pose.Evade = 0;
                    pose.Death = e.Limp >= 0 ? e.Limp : std::max(pose.Death, .8f * e.Hold);
                }
                else if (e.Limp >= 0) pose.Death = e.Limp;
                pose.Daze = e.Daze; pose.Kneel = e.Kneel;   // (doomed: her finishing kills)
                if (e.Doom > 0) { pose.Walk = 0; pose.Windup = 0; pose.Strike = 0; pose.Action = 0; pose.Ready = 0; pose.Evade = 0; }
                static Doorways::DoorwaysGpuSkinningPalette palette;   // 128 matrices: too large to build on the stack every creature
                BuildCreaturePalette(model.Rig, pose, palette);
                renderer.DrawDoorwaysGpuMeshSkinned(model.Mesh, place, viewProjection, palette, skin);
            }
            else renderer.DrawDoorwaysGpuMesh(model.Mesh, place, viewProjection, skin);
        }
    }

    void Journey::Draw(Renderer& renderer, const WorldState& world, const XMMATRIX& viewProjection)
    {
        if (!mReady) return;
        renderer.ResetDefaultWorldRenderState();
        renderer.BindDoorwaysSkinningDisabled();
        const XMFLOAT3 eye = world.MainCamera.Position;
        auto& kit = GetNyxaraKit();
        const auto& enemies = kit.Enemies();

        // ---- scenery props (Meshy models placed by the world builder)
        for (const auto& prop : mProps)
        {
            const float limit = prop.Type == 2 ? TowerDrawDistance : PropDrawDistance;
            const float dx = prop.P.x - eye.x, dz = prop.P.z - eye.z, d = std::sqrt(dx * dx + dz * dz);
            if (d > limit) continue;
            const Model& model = mPropModels[prop.Type];
            const float grow = Smooth(limit - d, 0, 30);
            renderer.DrawDoorwaysGpuMesh(model.Mesh, Place(model.Min, model.Max, prop.Height * grow, prop.Yaw, prop.P), viewProjection,
                                         Surface(model.Texture.Get(), {PropTint, PropTint, PropTint, 1}, .03f, false, model.Normal.Get()));
        }

        // ---- the cities (models and placement: art/cities/build_cities.py)
        for (const auto& b : mBuildings)
        {
            const float dx = b.P.x - eye.x, dz = b.P.z - eye.z, d = std::sqrt(dx * dx + dz * dz);
            if (d > b.Far) continue;
            const Model& model = mCityModels[b.Model];
            const float fade = Smooth(b.Far - d, 0, std::min(60.f, b.Far * .25f));                 // far buildings come out of the dark
            const bool distant = model.HasFar && d > b.Height * FarModelHeights;                          // a quarter of the triangles where it is small on the screen
            renderer.DrawDoorwaysGpuMesh(distant ? model.Far : model.Mesh, Place(model.Min, model.Max, b.Height, b.Yaw, b.P), viewProjection,
                                         Surface(model.Texture.Get(), {CityTint * fade, CityTint * fade, CityTint * fade, 1}, CityEmission * fade, false, model.Normal.Get()));
        }

        // ---- arena walls: rough stone blocks across the road at both ends, each rising a moment after its neighbour
        if (mWall > 0 && mWallArena >= 0 && mWallArena < static_cast<int>(mArenas.size()))
        {
            const Arena& a = mArenas[mWallArena];
            const Model& rock = mPropModels[3];
            for (const float end : {1.f, -1.f})
            {
                const Sample& s = mSamples[std::clamp(static_cast<int>((CageEnd(a, end) + end * WallStandOff) / mStep), 0, static_cast<int>(mSamples.size()) - 1)];
                if (LenXZ(Sub(s.P, eye)) > 220) continue;
                // the line of sight from the camera to her as she is drawn (Player::DrawnOffset), stopping a little short of her
                const XMFLOAT3 her = Doorways::DoorwaysPlayerDrawnPosition(world.MainPlayer);
                XMFLOAT3 sight = Sub(her, eye); sight.y = 0;
                const float sightLength = std::max(.01f, LenXZ(sight) - 1.2f);
                sight = Norm(sight);
                const float yaw = std::atan2(s.Tx, s.Tz), half = s.W + 1.5f;
                const int blocks = std::max(2, static_cast<int>(2 * half / WallBlockWidth) + 1);
                for (int i = 0; i < blocks; ++i)
                {
                    const float l = -half + 2 * half * (static_cast<float>(i) + .5f) / static_cast<float>(blocks);
                    const float jitter = std::sin(static_cast<float>(i) * 12.9898f + end * 4.1f) * .5f + .5f;        // 0..1, fixed per block
                    const float delay = std::abs(l) / half * .45f;                                                 // the middle comes up first
                    float rise = Smooth(mWall * 1.45f - delay, 0, 1);
                    {   // a block that stands between the camera and her sinks, so the wall never hides her
                        const float bx = s.P.x + s.Nx * l - eye.x, bz = s.P.z + s.Nz * l - eye.z;
                        const float along = std::clamp(bx * sight.x + bz * sight.z, 0.f, sightLength);
                        const float off = std::sqrt((bx - sight.x * along) * (bx - sight.x * along) + (bz - sight.z * along) * (bz - sight.z * along));
                        // ...and so does a block the camera stands next to, so it never fills the screen
                        const float beside = Smooth(std::sqrt(bx * bx + bz * bz), WallCameraNear, WallCameraFar);
                        rise *= .06f + .94f * std::min(Smooth(off, WallSightNear, WallSightFar), beside);
                    }
                    if (rise <= 0) continue;
                    const float height = WallHeight * (.78f + .22f * jitter), width = 2 * half / static_cast<float>(blocks) * 1.06f;
                    const float y = s.P.y - height + height * rise + .15f * std::sin(mTime * 40 + static_cast<float>(i)) * (rise < 1 ? 1.f - rise : 0.f);
                    const float shade = .34f + .16f * jitter;
                    renderer.DrawBox(XMMatrixScaling(width, height, WallBlockDepth * (.85f + .3f * jitter)) * XMMatrixRotationY(yaw + (jitter - .5f) * .12f) *
                                     XMMatrixTranslation(s.P.x + s.Nx * l, y + height * .5f, s.P.z + s.Nz * l), viewProjection,
                                     Surface(rock.Texture.Get(), {shade, shade, shade * 1.08f, 1}, .03f));
                }
            }
        }

        // ---- traps: what stands of them (their fire and light are drawn with the other lights, below)
        for (const Trap& t : mTraps)
        {
            if (LenXZ(Sub(t.P, eye)) > 320) continue;
            const float yaw = std::atan2(t.Tx, t.Tz);
            const auto at = [&](float along, float lateral, float up) { return XMFLOAT3{t.P.x + t.Tx * along + t.Nx * lateral, t.P.y + up, t.P.z + t.Tz * along + t.Nz * lateral}; };
            const auto box = [&](XMFLOAT3 size, float turn, XMFLOAT3 centre, const Material& material)
            { renderer.DrawBox(XMMatrixScaling(size.x, size.y, size.z) * XMMatrixRotationY(turn) * XMMatrixTranslation(centre.x, centre.y, centre.z), viewProjection, material); };
            if (t.Kind == TrapPress)
            {   // the Kaji press: two iron pillars, a beam, and the hammer on its chains
                ID3D11ShaderResourceView* rough = mPropModels[3].Texture.Get();   // the rock of the arena walls, nearly black: old iron
                const Material iron = Surface(rough, {.20f, .19f, .21f, 1}, .03f);
                const float reach = t.W + PressPillarOut;
                for (const float side : {-1.f, 1.f}) box({2.2f, PressTall, 2.8f}, yaw, at(0, side * reach, PressTall * .5f), iron);
                box({2 * reach + 2.2f, 1.6f, 3.2f}, yaw, at(0, 0, PressTall + .8f), iron);
                const float phase = std::fmod(t.Clock, PressEvery);
                const float hang = t.Won ? 0.f : PressHammerAt(phase);
                const bool hot = !t.Won && hang < .05f;
                const float shake = !t.Won && phase < PressWarn && phase > .35f ? .07f * std::sin(mTime * 55) : 0.f;
                const float low = PressHead * .5f + hang * (PressTall - PressHead);
                box({2 * t.W, PressHead, PressDepth}, yaw + (t.Won ? .22f : 0.f), at(shake, shake, low),
                    Surface(rough, hot ? XMFLOAT4{1.6f, .62f, .2f, 1} : XMFLOAT4{.30f, .27f, .26f, 1}, hot ? .8f : .04f));
                if (!t.Won)
                    for (const float side : {-1.f, 1.f})
                    {
                        const float length = PressTall - (low + PressHead * .5f);
                        if (length > .05f) box({.28f, length, .28f}, yaw, at(0, side * t.W * .6f, low + PressHead * .5f + length * .5f), iron);
                    }
            }
            else if (t.Kind == TrapWind)
            {   // the teeth: tall pale rocks along both sides of the way
                const auto crag = mPlaceModel.find("Crag");
                if (crag == mPlaceModel.end()) continue;
                const Model& model = mCityModels[crag->second];
                const Material ice = Surface(model.Texture.Get(), t.Won ? XMFLOAT4{.45f, .5f, .55f, 1} : XMFLOAT4{.62f, .86f, 1.1f, 1}, t.Won ? .03f : .2f);
                for (const float side : {-1.f, 1.f})
                    for (int j = 0; j < 6; ++j)
                    {
                        const float jitter = std::sin(static_cast<float>(j) * 12.9898f + side * 4.1f) * .5f + .5f;
                        XMFLOAT3 foot = at(-t.Length * .5f + t.Length * (static_cast<float>(j) + .5f) / 6, side * (t.W + WindEdge + 3.f + 2 * jitter), 0);
                        foot.y = std::min(foot.y, GetNature().Height(foot.x, foot.z)) - .6f;
                        renderer.DrawDoorwaysGpuMesh(model.Mesh, Place(model.Min, model.Max, 9.f + 6 * jitter, yaw + static_cast<float>(j) * 1.3f, foot), viewProjection, ice);
                    }
            }
        }

        // ---- chests
        const Model& chestModel = mModels[ChestKind];
        for (const auto& c : mChests)
        {
            if (c.Arena >= mArenasCleared && c.Tier > 0) continue;
            if (LenXZ(Sub(c.P, eye)) > 160) continue;
            const float size = c.Tier == 2 ? 1.7f : c.Tier == 1 ? 1.25f : 1.0f;
            if (!c.Opened)
            {
                const bool flash = c.Slot >= 0 && enemies[c.Slot].Flash > 0;
                const float pulse = .28f + .10f * std::sin(mTime * 3 + c.P.x);
                renderer.DrawDoorwaysGpuMesh(chestModel.Mesh, Place(chestModel.Min, chestModel.Max, size, c.Yaw, c.P), viewProjection,
                                             Surface(chestModel.Texture.Get(), flash ? XMFLOAT4{3, 3, 3, 1} : XMFLOAT4{1.3f, 1.2f, 1.f, 1}, flash ? 1.f : pulse, false, chestModel.Normal.Get()));
            }
            else // broken open: it lies tipped over, dark
                renderer.DrawDoorwaysGpuMesh(chestModel.Mesh, Place(chestModel.Min, chestModel.Max, size * .9f, c.Yaw, Add(c.P, {0, -.12f, 0}), .0f, 1.1f * c.Open),
                                             viewProjection, Surface(chestModel.Texture.Get(), {.35f, .33f, .30f, 1}, .02f, false, chestModel.Normal.Get()));
        }

        // ---- monsters
        DrawMonsters(renderer, world, viewProjection);

        // ---- translucent: the light on the arena walls, lanterns and chest glows, far to near
        struct Item { XMFLOAT4X4 M; Material Mat; float Depth; };
        std::vector<Item> items;
        const auto push = [&](const XMMATRIX& m, const Material& mat)
        {
            const XMVECTOR c = XMVector4Transform(XMVector4Transform(XMVectorSet(0, 0, 0, 1), m), viewProjection);
            Item item; XMStoreFloat4x4(&item.M, m); item.Mat = mat; item.Depth = XMVectorGetW(c);
            if (std::isfinite(item.Depth)) items.push_back(item);
        };
        // glowing card: centre, half-extent axes across and up
        const auto card = [&](XMFLOAT3 at, XMFLOAT3 across, XMFLOAT3 up, XMFLOAT4 color)
        {
            XMMATRIX m = XMMatrixIdentity();
            m.r[0] = XMVectorSet(across.x, across.y, across.z, 0); m.r[1] = XMVectorSet(up.x, up.y, up.z, 0);
            m.r[2] = XMVector3Normalize(XMVector3Cross(m.r[0], m.r[1])); m.r[3] = XMVectorSet(at.x, at.y, at.z, 1);
            push(m, Surface(kit.GlowTexture(), color, 1, true));
        };
        const auto glow = [&](XMFLOAT3 at, float size, XMFLOAT4 color)
        {
            const XMFLOAT3 n = Norm(Sub(eye, at));
            XMVECTOR x = XMVector3Cross(XMVectorSet(0, 1, 0, 0), XMLoadFloat3(&n));
            x = XMVectorGetX(XMVector3Length(x)) < 1e-3f ? XMVectorSet(1, 0, 0, 0) : XMVector3Normalize(x);
            const XMVECTOR y = XMVector3Cross(XMLoadFloat3(&n), x);
            XMMATRIX m = XMMatrixIdentity();
            m.r[0] = x * size; m.r[1] = y * size; m.r[2] = XMLoadFloat3(&n); m.r[3] = XMVectorSet(at.x, at.y, at.z, 1);
            push(m, Surface(kit.GlowTexture(), color, 1, true));
        };
        // a line of light from one point to another, 'thick' m up and down: short cards end to end (one long thin card
        // of the soft glow texture washes out to nothing)
        const auto beam = [&](XMFLOAT3 from, XMFLOAT3 to, float thick, XMFLOAT4 color)
        {
            const XMFLOAT3 span = Sub(to, from);
            const int parts = std::max(1, static_cast<int>(Len(span) / std::max(thick * 5, 1.f)));
            const XMFLOAT3 piece = Mul(span, .5f / static_cast<float>(parts));
            for (int k = 0; k < parts; ++k)
                card(Add(from, Mul(piece, static_cast<float>(2 * k + 1))), Mul(piece, 1.5f), {0, thick, 0}, color);
        };
        for (const auto& l : mLights)
        {
            const float d = Len(Sub(l.P, eye));
            if (d > LightDrawDistance) continue;
            const float flicker = .85f + .15f * std::sin(mTime * 5.3f + l.P.x * .7f + l.P.z * .3f);
            // fades in the distance, and close to the camera so a lantern beside her does not wash the view out
            const float fade = Smooth(LightDrawDistance - d, 0, 25) * (.25f + .75f * Smooth(d, 4, 16));
            glow(l.P, l.Size * 1.25f, {l.Color.x, l.Color.y, l.Color.z, .60f * flicker * fade});
            glow(l.P, l.Size * .40f, {1, 1, 1, .85f * flicker * fade});
        }
        for (int i = 0; i < static_cast<int>(mFatherFeathers.size()); ++i)
        {   // her father's feathers: a pale light that rises and falls at the road's edge
            if (mCollection.Feathers >> i & 1u) continue;
            const float d = Len(Sub(mFatherFeathers[i], eye));
            if (d > FatherFeatherSight) continue;
            const float fade = Smooth(FatherFeatherSight - d, 0, 30), bob = .25f * std::sin(mTime * 1.7f + static_cast<float>(i));
            const XMFLOAT3 at = Add(mFatherFeathers[i], {0, bob, 0});
            glow(at, 2.4f + .3f * std::sin(mTime * 3.1f), {.6f, .85f, 1.f, .5f * fade});
            glow(at, .7f, {1, 1, 1, .9f * fade});
        }
        for (const auto& c : mChests)
            if (!c.Opened && !(c.Arena >= mArenasCleared && c.Tier > 0) && LenXZ(Sub(c.P, eye)) < 70)
                glow(Add(c.P, {0, .8f, 0}), 2.2f + .3f * std::sin(mTime * 2.4f + c.P.z), {1.f, .78f, .3f, .38f});
        {   // her evolutions: light on her wings, at her blades and at her feet, in the colour of each tier
            const XMFLOAT4 tierLight[4] = {{0, 0, 0, 0}, {.50f, .78f, 1.f, 1}, {.30f, 1.f, .60f, 1}, {1.f, .84f, .42f, 1}};
            const auto& her = world.MainPlayer;
            const float tall = 1 + FormScale * static_cast<float>(Growth::Form(mGrowth));
            const XMFLOAT3 forward{std::sin(her.Yaw), 0, std::cos(her.Yaw)}, side{std::cos(her.Yaw), 0, -std::sin(her.Yaw)};
            const auto light = [&](int tier, XMFLOAT3 local, float size, float alpha)
            {   // local: x to her right, y up, z ahead
                XMFLOAT4 color = tierLight[tier]; color.w = alpha * (.8f + .2f * std::sin(mTime * 2.6f + local.x * 3));
                glow({her.Position.x + side.x * local.x + forward.x * local.z, her.Position.y + local.y * tall, her.Position.z + side.z * local.x + forward.z * local.z},
                     size * (1 + .12f * static_cast<float>(tier)), color);
            };
            if (const int tier = mGrowth.Level[Growth::Wings])
                for (const float x : {-1.f, 1.f})
                {
                    light(tier, {x * .75f, 1.75f, -.45f}, .55f, .10f + .05f * static_cast<float>(tier));
                    light(tier, {x * 1.45f, 2.15f, -.55f}, .40f, .08f + .04f * static_cast<float>(tier));
                }
            if (const int tier = mGrowth.Level[Growth::Swords])
                for (const float x : {-1.f, 1.f}) light(tier, {x * .42f, .95f, .30f}, .26f, .10f + .05f * static_cast<float>(tier));
            if (const int tier = mGrowth.Level[Growth::Armour]) light(tier, {0, 1.2f, 0}, .60f, .04f + .025f * static_cast<float>(tier));
            if (const int tier = Growth::Form(mGrowth)) light(tier, {0, .12f, 0}, .85f, .08f + .04f * static_cast<float>(tier));
        }
        for (const Trouble& t : mTroubles)
        {   // trouble on the road: seen from far enough to choose a way round
            const XMFLOAT3 her = world.MainPlayer.Position;
            if (LenXZ(Sub(her, t.P)) > 130) continue;
            const float lit = mFighting ? .35f : 1.f;
            if (t.Kind == 0)
            {
                for (int k = 0; k < 14; ++k)
                {
                    const float a = static_cast<float>(k) * 2 * Pi / 14 + mTime * .3f;
                    glow({t.P.x + std::sin(a) * t.R, t.P.y + .3f, t.P.z + std::cos(a) * t.R}, .5f, {.62f, .3f, .95f, .75f * lit});
                }
                for (int k = 0; k < 7; ++k)
                {
                    const float a = static_cast<float>(k) * 2.4f - mTime * .5f, r = t.R * (.15f + .11f * static_cast<float>(k));
                    glow({t.P.x + std::sin(a) * r, t.P.y + .35f + .25f * std::sin(mTime * 1.7f + static_cast<float>(k)), t.P.z + std::cos(a) * r},
                         1.1f, {.45f, .16f, .75f, (.35f + .2f * std::sin(mTime * 2 + static_cast<float>(k) * 1.3f)) * lit});
                }
            }
            else if (t.Kind == 1)
            {   // grit sifts down over the stretch, and an ember stands at each end of it
                for (int k = 0; k < 8; ++k)
                {
                    const float along = (static_cast<float>(k) - 3.5f) * (t.R / 4), across = std::sin(static_cast<float>(k) * 1.7f + t.Phase) * 4;
                    const float fall = std::fmod(mTime * 2.2f + static_cast<float>(k) * 1.3f, 7.f);
                    glow({t.P.x + t.Tx * along + t.Nx * across, t.P.y + 7 - fall, t.P.z + t.Tz * along + t.Nz * across}, .28f, {.8f, .72f, .62f, .5f * lit});
                }
                for (const float end : {-1.f, 1.f})
                    glow({t.P.x + t.Tx * t.R * end, t.P.y + .5f, t.P.z + t.Tz * t.R * end}, .8f, {1.f, .5f, .2f, (.5f + .3f * std::sin(mTime * 3)) * lit});
            }
            else
                for (int k = 0; k < WispCount; ++k)
                {
                    const XMFLOAT3 wisp = WispAt(t, k);
                    glow(wisp, .8f, {.6f, .88f, 1.f, .95f * lit});
                    glow(wisp, 2.2f, {.35f, .65f, 1.f, .28f * lit});
                }
        }
        for (const Trap& t : mTraps)
        {   // traps: their fire and light
            const XMFLOAT3 her = world.MainPlayer.Position;
            if (std::min(LenXZ(Sub(her, t.P)), t.Kind == TrapGate ? LenXZ(Sub(her, t.End)) : 1.0e9f) > 280) continue;
            const auto at = [&](float along, float lateral, float up) { return XMFLOAT3{t.P.x + t.Tx * along + t.Nx * lateral, t.P.y + up, t.P.z + t.Tz * along + t.Nz * lateral}; };
            const float half = t.Length * .5f;
            switch (t.Kind)
            {
            case TrapGate:
            {
                if (!t.Won)
                {   // the switch: a light over the road, a ring turning round it, a thread of light down to the stones
                    const bool awake = t.State == 0 && t.Next <= 0;
                    const XMFLOAT3 light = at(0, 0, GateSwitchHeight);
                    const float beat = awake ? 1 + .15f * std::sin(mTime * 4) : .45f;
                    glow(light, 3.6f * beat, {.45f, 1.f, .7f, .45f}); glow(light, 1.2f * beat, {1, 1, 1, .95f});
                    for (int k = 0; k < 10; ++k)
                    {
                        const float a = static_cast<float>(k) * 2 * Pi / 10 + mTime * 1.4f;
                        glow({light.x + t.Nx * std::sin(a) * 2.3f, light.y + std::cos(a) * 2.3f, light.z + t.Nz * std::sin(a) * 2.3f}, .45f, {.6f, 1.f, .8f, awake ? .9f : .3f});
                    }
                    card(at(0, 0, GateSwitchHeight * .5f), {t.Nx * .3f, 0, t.Nz * .3f}, {0, GateSwitchHeight * .5f, 0}, {.5f, 1.f, .75f, awake ? .4f : .12f});
                }
                // the door: fire in the arch. Shut, it fills it; in a run it comes down from the top as the time runs out.
                const float open = t.Won ? 1.f : t.State == 1 ? std::clamp(t.Timer / std::max(t.Full, .1f), 0.f, 1.f) : 0.f;
                for (float h = GateTall - .6f; h > GateTall * open; h -= 1.05f)
                    card({t.End.x, t.End.y + h, t.End.z}, {t.Ez * GateHalf * 1.15f, 0, -t.Ex * GateHalf * 1.15f}, {0, 1.25f + .12f * std::sin(mTime * 5 + h), 0},
                         {1.f, .42f, .2f, .62f * (.8f + .2f * std::sin(mTime * 7 + h * 1.3f))});
                if (t.State == 1)
                    for (int k = 0; k < GateBars; ++k)
                    {   // the bars of fire across the course
                        const Sample& bar = mSamples[std::clamp(static_cast<int>((t.S + t.Length * static_cast<float>(k + 1) / static_cast<float>(GateBars + 1)) / mStep), 0, static_cast<int>(mSamples.size()) - 1)];
                        const float reach = bar.W + GateBarOut, y = bar.P.y + GateBarAt(t.Clock, k);
                        const XMFLOAT3 left{bar.P.x - bar.Nx * reach, y, bar.P.z - bar.Nz * reach}, right{bar.P.x + bar.Nx * reach, y, bar.P.z + bar.Nz * reach};
                        beam(left, right, .5f, {1.f, .34f, .12f, .95f});
                        beam(left, right, 1.3f, {1.f, .45f, .15f, .3f});
                        for (const float side : {-1.f, 1.f}) glow({bar.P.x + bar.Nx * reach * side, y, bar.P.z + bar.Nz * reach * side}, 1.5f, {1.f, .6f, .3f, .8f});
                    }
                break;
            }
            case TrapWind:
            {
                if (t.Won) break;
                const float edge = t.W + WindEdge, cycle = WindCalm + WindBlow;
                for (const float side : {-1.f, 1.f})
                    for (int j = 0; j < 7; ++j)
                        for (int level = 0; level < 5; ++level)   // the walls of ice wind, as high as the sky
                            glow(at(-half + t.Length * (static_cast<float>(j) + .5f) / 7, side * edge, 3 + 11.f * static_cast<float>(level) + 2 * std::sin(mTime * .8f + static_cast<float>(j + level * 2))),
                                 7.f, {.35f, .7f, 1.f, .3f});
                const bool blowing = std::fmod(t.Clock, cycle) > WindCalm;
                const float dir = static_cast<int>(t.Clock / cycle) % 2 == 0 ? 1.f : -1.f;
                for (int k = 0; k < 16; ++k)
                {   // the wind itself: streaks that cross the way at her own height (slow and faint while it gathers)
                    const float run = std::fmod(mTime * (blowing ? 24.f : 5.f) + static_cast<float>(k) * 3.7f, 2 * edge) - edge;
                    const float length = blowing ? 2.6f : 1.1f;
                    card(at(-half + t.Length * (static_cast<float>(k) + .5f) / 16, run * dir, her.y - t.P.y + 1 + 3.5f * std::sin(static_cast<float>(k) * 2.3f)),
                         {t.Nx * length, 0, t.Nz * length}, {0, .22f, 0}, {.8f, .93f, 1.f, blowing ? .9f : .4f});
                }
                break;
            }
            case TrapRunes:
                if (t.Won) break;
                for (int k = 0; k < 3; ++k)
                {   // the rune on each stone burns brighter until it throws
                    const XMFLOAT3 rune = Add(t.Post[k], {0, LauncherTall * .85f, 0});
                    const float charge = t.In ? 1 - std::clamp(t.Fire[k] / .9f, 0.f, 1.f) : .1f;
                    glow(rune, 1.3f + 2.4f * charge, {1.f, .35f, .85f, .35f + .5f * charge}); glow(rune, .5f, {1, 1, 1, .5f + .5f * charge});
                }
                break;
            case TrapWatch:
                if (t.Won) break;
                for (int k = 0; k < 2; ++k)
                {
                    const float angle = t.Fire[k] + t.Clock * WatchTurn * (k ? -1.f : 1.f);
                    const XMFLOAT3 reach{std::sin(angle) * WatchReach * .5f, 0, std::cos(angle) * WatchReach * .5f};
                    const XMFLOAT3 middle{t.Post[k].x + reach.x, 0, t.Post[k].z + reach.z}, look = Add(t.Post[k], {0, WatchTall * .82f, 0});
                    const XMFLOAT4 c = t.Look ? XMFLOAT4{.75f, .45f, 1.f, 1} : XMFLOAT4{1.f, .7f, .25f, 1};
                    const XMFLOAT3 tip{t.Post[k].x + 2 * reach.x, 0, t.Post[k].z + 2 * reach.z};
                    card({middle.x, t.P.y + 26, middle.z}, reach, {0, 28, 0}, {c.x, c.y, c.z, .2f});            // the sheet, from the ground to past her ceiling
                    beam({t.Post[k].x, her.y + 1.2f, t.Post[k].z}, {tip.x, her.y + 1.2f, tip.z}, .4f, {c.x, c.y, c.z, .9f});     // a hard line of it at her own height
                    beam({t.Post[k].x, t.P.y + .4f, t.Post[k].z}, {tip.x, t.P.y + .4f, tip.z}, .3f, {c.x, c.y, c.z, .7f});       // and where it crosses the ground
                    beam(look, {tip.x, her.y + 1.2f, tip.z}, .3f, {1, 1, 1, .35f});                                             // from its eyes
                    glow(look, 2.4f, {c.x, c.y, c.z, .7f}); glow(look, .7f, {1, 1, 1, .9f});
                }
                break;
            case TrapSeal:
            {
                if (t.Won) break;
                const float whole = 1 - static_cast<float>(t.Count) / static_cast<float>(SealCracks);
                for (int k = 0; k < 14; ++k)
                {
                    const float a = static_cast<float>(k) * 2 * Pi / 14 + mTime * .25f;
                    glow(at(std::cos(a) * SealRadius, std::sin(a) * SealRadius, .4f), .75f, {1.f, .6f, .2f, .45f + .45f * whole});
                }
                glow(at(0, 0, 1.2f), 4.6f, {1.f, .5f, .15f, .22f + .14f * std::sin(mTime * 2.2f)});
                card(at(0, 0, 24), {t.Nx * .7f, 0, t.Nz * .7f}, {0, 24, 0}, {1.f, .6f, .25f, .2f});   // a pillar of light: she finds the seal from the air
                break;
            }
            case TrapPress:
                if (!t.Won && PressHammerAt(std::fmod(t.Clock, PressEvery)) < .05f) glow(at(0, 0, 1.f), 9.f, {1.f, .45f, .12f, .4f});
                break;
            default: break;
            }
        }
        for (const Strike& strike : mStrikes)   // the stone on its way down
            glow({strike.P.x, strike.P.y + .6f + strike.Drop * std::max(0.f, strike.T) / RockfallWarn, strike.P.z}, strike.Trap >= 0 ? 1.6f : 1.1f, {.8f, .66f, .52f, .95f});
        if (mWayShow > .01f)
        {   // the way: lights run along the ground from her feet toward the road
            const XMFLOAT3 from = world.MainPlayer.Position;
            XMFLOAT3 to = Sub(mWayTarget, from); to.y = 0;
            const float distance = LenXZ(to);
            if (distance > 3)
            {
                const XMFLOAT3 dir = Norm(to);
                for (int k = 0; k < 10; ++k)
                {
                    const float d = 2 + std::fmod(static_cast<float>(k) * (WayTrail / 10) + mTime * 5, WayTrail);
                    if (d > distance) continue;
                    const float px = from.x + dir.x * d, pz = from.z + dir.z * d;
                    const float fade = mWayShow * Smooth(d, 2, 5) * (1 - Smooth(d, WayTrail * .6f, WayTrail));
                    glow({px, std::max(GetNature().Height(px, pz), from.y - 1.5f) + .8f, pz}, .55f, {1.f, .82f, .40f, .85f * fade});
                }
            }
        }
        if (mWall > 0 && mWallArena >= 0 && mWallArena < static_cast<int>(mArenas.size()))
        {   // a band of light burns along each arena wall, and dust lies at its foot while it moves
            const Arena& a = mArenas[mWallArena];
            const float lit = Smooth(mWall, .5f, 1);
            for (const float end : {1.f, -1.f})
            {
                const Sample& s = mSamples[std::clamp(static_cast<int>((CageEnd(a, end) + end * WallStandOff) / mStep), 0, static_cast<int>(mSamples.size()) - 1)];
                if (LenXZ(Sub(s.P, eye)) > 150) continue;
                if (((eye.x - s.P.x) * s.Tx + (eye.z - s.P.z) * s.Tz) * end > -WallBlockDepth) continue;   // the camera is at or behind this wall: no band of fire in its face
                const float half = s.W + 1.5f, face = -end * (WallBlockDepth * .5f + .12f);     // on the side that faces the arena
                const XMFLOAT3 at{s.P.x + s.Tx * face, s.P.y, s.P.z + s.Tz * face};
                if (lit > 0)
                    for (const float h : {1.5f, 3.1f})
                        card({at.x, at.y + h, at.z}, {s.Nx * half, 0, s.Nz * half}, {0, .16f + .05f * std::sin(mTime * 3 + h), 0},
                             {1.f, .42f, .25f, .75f * lit * (.8f + .2f * std::sin(mTime * 6 + h))});
                if (mWall < 1)
                    for (float l = -half; l <= half; l += 2.4f)
                        glow({s.P.x + s.Nx * l, s.P.y + .5f, s.P.z + s.Nz * l}, 2.6f, {.62f, .58f, .52f, .30f * std::sin(mWall * Pi)});
            }
        }
        std::sort(items.begin(), items.end(), [](const Item& a, const Item& b) { return a.Depth > b.Depth; });
        for (const auto& item : items)
        {
            renderer.BindDoorwaysMaterialTexture(item.Mat);
            renderer.SetAlphaBlendingEnabled(true);
            renderer.SetDepthWriteEnabled(false);
            const XMMATRIX m = XMLoadFloat4x4(&item.M);
            for (const auto& submesh : kit.QuadMesh().Submeshes)
                renderer.DrawDoorwaysGpuSubmesh(kit.QuadMesh(), submesh, m, viewProjection, item.Mat, false, true);
        }
        renderer.ResetDefaultWorldRenderState();
        renderer.BindDoorwaysSkinningDisabled();
    }

    // ================================================================ HUD
    // The journey's part of the HUD (the hero's own part is NyxaraHud.cpp):
    //   top left      where she is: chapter, region, the road walked, what she carries, what to do now
    //   top centre    a guardian's health; under it the title of a new region or story beat, small and brief
    //   top right     the minimap (WorldMap.cpp); under it what a chest or a city gave
    //   bottom right  the keys of the journal and the inventory
    //   over all      the world map (M, WorldMap.cpp) or the story journal (F1, Story.cpp)
    void Journey::DrawHud(Ui& ui, const WorldState& world)
    {
        if (!mReady) return;
        FillMapView(world);
        using namespace Palette;
        const float W = ui.W, H = ui.H, S = ui.S;
        // layout, in layout units
        constexpr float Margin = 22, Emblem = 66, RoadWidth = 236, RoadHeight = 11, Tiny = 1.55f, Small = 1.9f, Name = 2.55f;
        constexpr float BossTop = 50, BossHeight = 17, BossMaxWidth = 520, BossSide = 392, BossTrailPerSecond = .25f;
        constexpr float ToastWidth = 300, ToastGap = 8, MaxEnemyPips = 14;
        const float ToastTop = WorldMap::MinimapBottom() + 10;   // under the minimap
        const float overlay = std::max({mJournal.Open, mMapFade, mGrowthFade});  // 0..1: the journal, the map or her window is open

        ui.Sprite(HudArt::GradV, 0, 0, W, 150 * S, Black.Fade(.5f), Pi);   // shade behind the top of the HUD

        // ---- where she is
        const float ex = Margin * S, ey = 16 * S, es = Emblem * S;
        ui.Sprite(HudArt::Medallion, ex, ey, es, es);
        ui.Centered(Ui::Roman(mStage + 1), ex + es * .5f, ey + (es - ui.Height(2.6f * S)) * .5f, 2.6f * S, GoldLight);
        const float tx = ex + es + 12 * S;
        const bool inCity = mCity >= 0;
        ui.Spaced(inCity ? std::wstring(L"CITY ") + Ui::Roman(mCity + 1) + L" OF VII"
                : std::wstring(L"CHAPTER ") + Ui::Roman(mStage + 1) + L" OF XII", tx, ey + 1 * S, Tiny * S, 2.5f * S, Gold);
        ui.Text(inCity ? Story::Cities[mCity].Name : Story::Chapters[mStage].Title, tx, ey + 15 * S, Name * S, Ink);
        const float total = static_cast<float>(mSamples.size() - 1) * mStep;
        const float walked = mCompleted ? 1.f : std::clamp(mS / total, 0.f, 1.f);
        const float bx = tx, by = ey + 43 * S, bw = RoadWidth * S, bh = RoadHeight * S;
        ui.Bar(bx, by, bw, bh, walked, Gold, 0, true);
        for (int i = 1; i < 12; ++i) ui.Rect(bx + bw * static_cast<float>(i) / 12.f, by + 2 * S, 1 * S, bh - 4 * S, Black.Fade(.55f));
        ui.Icon(HudArt::Marker, bx + 3 * S + (bw - 6 * S) * walked, by + bh * .5f, 20 * S);
        ui.Icon(HudArt::IconMountain, bx + bw + 15 * S, by + bh * .5f - 1 * S, 20 * S, Silver);
        // what she carries
        float rx = tx; const float ry = by + bh + 8 * S, icon = 17 * S;
        const auto carried = [&](const HudArt::Sprite& art, Color tint, const std::wstring& value)
        {
            ui.Icon(art, rx + icon * .5f, ry + ui.Height(Small * S) * .5f, icon, tint);
            ui.Text(value, rx + icon + 4 * S, ry, Small * S, Ink);
            rx += icon + 4 * S + ui.Width(value, Small * S) + 16 * S;
        };
        carried(HudArt::IconCoin, GoldLight, std::to_wstring(mGold));
        carried(HudArt::IconCrystal, Violet, std::to_wstring(mGrowth.Crystals));
        carried(HudArt::IconFeather, Silver, std::to_wstring(mFeathers));
        carried(HudArt::IconEye, Moon, std::to_wstring(mLore) + L"/12");

        // ---- what to do now
        {
            const float oy = ey + es + 22 * S, ox = Margin * S, middle = oy + ui.Height(Small * S) * .5f;
            std::wstring objective;
            if (mFinale == Finale::Chains) objective = L"Break the two chain anchors on the ledge";
            else if (mFinale == Finale::Freed || mFinale == Finale::Done) objective = L"Amirani is free. Hold F9 to walk the road again";
            else if (mFinale == Finale::Fight || mFinale == Finale::Words) objective = L"Defeat the Eagle";
            else if (mFighting) objective = L"Wave " + std::to_wstring(std::max(1, mWave)) + L" of " + std::to_wstring(mWaves);
            else if (mTrapNear >= 0)
            {
                const Trap& t = mTraps[mTrapNear];
                switch (t.Kind)
                {
                case TrapGate:
                    if (t.State == 1) objective = L"The gate closes in " + std::to_wstring(static_cast<int>(std::ceil(std::max(0.f, t.Timer)))) + L" s. Fly through it";
                    else if (LenXZ(Sub(world.MainPlayer.Position, t.P)) < 60) objective = L"A switch-light. Touch it: the gate far ahead opens, but not for long";
                    else objective = L"The gate is shut. Its switch-light hangs over the road, back the way you came";
                    break;
                case TrapWind: objective = L"The Wind Teeth. Fly between the ice and steer against the gusts"; break;
                case TrapRunes: objective = L"Rune stones throw fire at you. Weave between it, or raise your guard"; break;
                case TrapWatch: objective = L"The Watchers. Do not let their light touch you"; break;
                case TrapSeal: objective = L"Stones fall on you here. Wait over the seal, then get away: cracks " + std::to_wstring(t.Count) + L" of " + std::to_wstring(SealCracks); break;
                default: objective = L"The Kaji press. Break the link over it while it glows, just after the hammer falls"; break;
                }
            }
            else if (mTroubleNear >= 0 && mTroubles[mTroubleNear].Kind == 0) objective = L"Cursed ground. Walk round it";
            else if (mTroubleNear >= 0 && mTroubles[mTroubleNear].Kind == 1) objective = L"Stones fall here. Keep moving, leave the rings";
            else if (mTroubleNear >= 0) objective = L"Wisps cross the road. Slip between them";
            else if (mWayShow > .5f && mWayBack) objective = L"A fight waits behind you. Go back along the road";
            else if (mWayShow > .5f) objective = L"The land is yours. The lights lead back to the road";
            else if (mMapView.NextCity >= 0 && mCity < 0) objective = std::wstring(L"Follow the road to ") + Story::Cities[mMapView.NextCity].Name;
            else objective = L"Follow the road to the mountain";
            if (mFighting && mFinale == Finale::None)
            {
                ui.Icon(HudArt::IconSkull, ox + 9 * S, middle, 18 * S, Red);
                ui.Text(objective, ox + 24 * S, oy, Small * S, Ink);
                const int left = AliveEncounterCount() + static_cast<int>(mQueue.size());
                float px = ox + 24 * S + ui.Width(objective, Small * S) + 16 * S;
                for (int i = 0; i < std::min(left, static_cast<int>(MaxEnemyPips)); ++i, px += 11 * S) ui.Icon(HudArt::Pip, px, middle, 11 * S, Red);
                if (left > static_cast<int>(MaxEnemyPips)) ui.Text(L"+" + std::to_wstring(left - static_cast<int>(MaxEnemyPips)), px, oy, Tiny * S, Dim);
            }
            else
            {
                ui.Icon(HudArt::Diamond, ox + 9 * S, middle, 13 * S);
                ui.Text(objective, ox + 24 * S, oy, Small * S, GoldLight);
            }
            if (mEmber > 0)
            {
                const float y2 = oy + ui.Height(Small * S) + 8 * S;
                ui.Icon(HudArt::IconEmber, ox + 9 * S, y2 + ui.Height(Tiny * S) * .5f, 18 * S, Soul);
                ui.Spaced(L"SOUL EMBER", ox + 24 * S, y2, Tiny * S, 2 * S, Soul);
                ui.Bar(ox + 24 * S + ui.SpacedWidth(L"SOUL EMBER", Tiny * S, 2 * S) + 10 * S, y2 + 2 * S, 90 * S, 9 * S, mEmber / EmberSeconds, Soul, 0, true);
            }
        }

        // ---- a guardian's health
        bool boss = false;
        const auto& enemies = GetNyxaraKit().Enemies();
        for (int i = 0; i < static_cast<int>(mMonsters.size()); ++i)
        {
            const Monster& monster = mMonsters[i];
            if (!monster.Active || monster.Dying || !(Kinds[monster.Kind].Boss || monster.Kind == ChainKind)) continue;
            if (monster.Kind == ChainKind && i > 0 && mMonsters[i - 1].Active && mMonsters[i - 1].Kind == ChainKind) continue;
            const float bossWidth = std::clamp(W - 2 * BossSide * S, 200 * S, BossMaxWidth * S), x0 = (W - bossWidth) * .5f, y0 = BossTop * S;
            const float f = std::clamp(static_cast<float>(enemies[i].Health) / static_cast<float>(enemies[i].MaxHealth), 0.f, 1.f);
            if (mBossSlot != i) { mBossSlot = i; mBossTrail = f; }
            mBossTrail = f > mBossTrail ? f : std::max(f, mBossTrail - BossTrailPerSecond * ui.Delta);
            ui.SpacedCentered(Kinds[monster.Kind].Name, W * .5f, y0 - ui.Height(Small * S) - 8 * S, Small * S, 3 * S, GoldLight);
            ui.Bar(x0, y0, bossWidth, BossHeight * S, f, enemies[i].Flash > 0 ? White : Red, mBossTrail);
            ui.Icon(HudArt::Diamond, x0, y0 + BossHeight * S * .5f, 22 * S);
            ui.Icon(HudArt::Diamond, x0 + bossWidth, y0 + BossHeight * S * .5f, 22 * S);
            boss = true;
            break;
        }
        if (!boss) mBossSlot = -1;

        // ---- the way: a small compass at the top, turned with the camera, with the mark where the road is
        if (mWayShow > .02f && overlay < 1 && mBanners.empty() && !boss)
        {
            const float fade = mWayShow * (1 - overlay), cx = W * .5f, cy = 86 * S, r = 34 * S;
            const XMFLOAT3 her = world.MainPlayer.Position;
            const float rel = std::atan2(mWayTarget.x - her.x, mWayTarget.z - her.z) - world.MainCamera.Yaw;
            ui.Sprite(HudArt::Glow, cx - 170 * S, cy - 64 * S, 340 * S, 190 * S, Black.Fade(.75f * fade));
            for (int k = 0; k < 24; ++k)
            {
                const float a = static_cast<float>(k) * 2 * Pi / 24;
                ui.Icon(HudArt::Pip, cx + std::sin(a) * r, cy - std::cos(a) * r, (k % 6 == 0 ? 10 : 6) * S, (k % 6 == 0 ? GoldLight : Silver).Fade(fade));
            }
            ui.Icon(HudArt::IconWings, cx, cy, 26 * S, Silver.Fade(fade));
            ui.Icon(HudArt::Diamond, cx + std::sin(rel) * r, cy - std::cos(rel) * r, 22 * S, GoldLight.Fade(fade));
            const std::wstring line = std::wstring(mWayBack ? L"A FIGHT WAITS BEHIND YOU" : L"THE ROAD") + L"   " + std::to_wstring(static_cast<int>(mWayDistance)) + L" m";
            ui.SpacedCentered(line, cx, cy + r + 14 * S, Tiny * S, 2.5f * S, GoldLight.Fade(fade));
        }

        // ---- title of a new region or story beat: small, at the top, gone in a few seconds
        if (!mBanners.empty() && overlay < 1)
        {
            const Banner& banner = mBanners.front();
            const float fade = std::min({1.f, mBannerTime / .5f, (banner.Seconds - mBannerTime) / .7f}) * (1 - overlay);
            if (fade > .02f)
            {
                const float cx = W * .5f, titlePixels = 3.f * S, tracking = 5 * S;
                float y = (boss ? BossTop + BossHeight + 18 : 46) * S - (1 - std::min(1.f, mBannerTime / .5f)) * 8 * S;
                const float span = std::max(ui.SpacedWidth(banner.Title, titlePixels, tracking), ui.Width(banner.Line, Small * S)) + 240 * S;
                ui.Sprite(HudArt::Glow, cx - span * .5f, y - 34 * S, span, 150 * S, Black.Fade(.55f * fade));
                if (!banner.Label.empty()) ui.SpacedCentered(banner.Label, cx, y, Tiny * S, 4 * S, Gold.Fade(fade));
                y += ui.Height(Tiny * S) + 5 * S;
                ui.SpacedCentered(banner.Title, cx, y, titlePixels, tracking, Ink.Fade(fade));
                y += ui.Height(titlePixels) + 2 * S;
                ui.Sprite(HudArt::Divider, cx - 190 * S, y, 380 * S, 24 * S, White.Fade(fade));
                if (!banner.Line.empty()) ui.Centered(banner.Line, cx, y + 26 * S, Small * S, Dim.Fade(fade));
            }
        }

        // ---- what a chest held (right edge, newest at the bottom)
        {
            const float tw = ToastWidth * S, pad = 11 * S, art = 30 * S, textWidth = tw - art - 3 * pad;
            float y = ToastTop * S;
            for (auto& toast : mToasts)
            {
                const auto lines = ui.Wrap(toast.Text, Small * S, textWidth);
                const float th = 2 * pad + ui.Height(Tiny * S) + 4 * S + static_cast<float>(lines.size()) * (ui.Height(Small * S) + 2 * S);
                const float in = std::min(1.f, toast.Age / .25f), out = std::min(1.f, (toast.Seconds - toast.Age) / .4f);
                const float fade = in * out * (1 - overlay);
                toast.Y = toast.Y < 0 ? y : toast.Y + (y - toast.Y) * std::min(1.f, ui.Delta * 12);
                const float x0 = W - Margin * S - tw + (1 - in) * 40 * S, y0 = toast.Y;
                ui.Nine(HudArt::Panel, x0, y0, tw, th, White.Fade(fade));
                ui.Rect(x0 + 2 * S, y0 + 5 * S, 2.5f * S, th - 10 * S, toast.Tint.Fade(fade));
                ui.Icon(*toast.Art, x0 + pad + art * .5f, y0 + th * .5f, art, toast.Tint.Fade(fade));
                float ty = y0 + pad;
                ui.Spaced(toast.Title, x0 + art + 2 * pad, ty, Tiny * S, 2 * S, GoldLight.Fade(fade));
                ty += ui.Height(Tiny * S) + 4 * S;
                for (const auto& line : lines) { ui.Text(line, x0 + art + 2 * pad, ty, Small * S, Ink.Fade(fade)); ty += ui.Height(Small * S) + 2 * S; }
                y += th + ToastGap * S;
            }
        }

        // ---- keys (bottom right, one under another): the journal key glows when it has something new
        {
            const float keyHeight = 20 * S, row = 25 * S, keyColumn = W - Margin * S - 104 * S;
            float y = H - Margin * S - keyHeight - 3 * row;
            {   // potions, above the key list
                const float py = y - row - 6 * S, px = keyColumn - 8 * S;
                const wchar_t* label = Ui::KeyLabel(L"Z", PotionKey);
                const float kw = ui.KeyWidth(label, keyHeight);
                ui.Key(label, px - kw * .5f, py, keyHeight, mGrowth.Potions > 0 ? White : Faint);
                for (int i = 0; i < MaxPotions; ++i)
                    ui.Icon(HudArt::IconPotion, keyColumn + (static_cast<float>(i) + .5f) * 19 * S, py + keyHeight * .5f, 19 * S, i < mGrowth.Potions ? Red : Faint.Fade(.6f));
            }
            const auto hint = [&](const wchar_t* key, const std::wstring& label, bool lit)
            {
                const float kw = ui.KeyWidth(key, keyHeight), kx = keyColumn - kw * .5f - 8 * S;
                if (lit) ui.Icon(HudArt::Glow, kx, y + keyHeight * .5f, 62 * S, GoldLight.Fade(.35f + .3f * std::sin(ui.Time * 5)));
                ui.Key(key, kx, y, keyHeight, lit ? GoldLight : White);
                ui.Text(label, keyColumn, y + (keyHeight * .86f - ui.Height(Tiny * S)) * .5f, Tiny * S, lit ? GoldLight : Dim);
                y += row;
            };
            hint(Ui::KeyLabel(L"F1", VK_F1), mJournal.Unread ? L"STORY - NEW" : L"STORY", mJournal.Unread != 0);
            hint(Ui::KeyLabel(L"M", 'M'), L"MAP", false);
            bool canGrow = false;
            for (int item = 0; item < Growth::RowCount; ++item) { const int cost = Growth::Cost(mGrowth, item); canGrow = canGrow || (cost > 0 && mGrowth.Crystals >= cost); }
            hint(Ui::KeyLabel(L"I", 'I'), canGrow ? L"NYXARA - GROW" : L"NYXARA", canGrow);
            hint(L"R", world.MainPlayer.TraversalMode == DoorwaysPlayerTraversalMode::Flight ? L"LAND (WHEN LOW)" : L"FLY", false);
            hint(L"F9", L"HOLD: RESTART", false);
        }
        if (mRestartHold > .1f)
        {   // restart: a bar that fills while F9 is held
            const float pw = 380 * S, ph = 66 * S, px = (W - pw) * .5f, py = H * .60f;
            ui.Nine(HudArt::Panel, px, py, pw, ph);
            ui.SpacedCentered(L"BEGIN THE JOURNEY AGAIN", W * .5f, py + 11 * S, Small * S, 3 * S, GoldLight);
            ui.Bar(px + 22 * S, py + 36 * S, pw - 44 * S, 12 * S, mRestartHold / RestartHoldSeconds, Red, 0, true);
            ui.Centered(L"Keep holding F9. Everything won on the road is lost.", W * .5f, py + ph + 8 * S, Tiny * S, Dim);
        }

        WorldMap::DrawMinimap(ui, mMapView, 1 - overlay);
        if (mGrowthFade > 0)
        {
            if (mGrowthPage == 1)
            {
                Collection::View kept;
                kept.Now = mCollection; kept.Cities = CityBits(); kept.Selected = mRuneRow; kept.Fade = mGrowthFade; kept.Flash = mGrowthFlash;
                Collection::Draw(ui, kept);
            }
            Growth::View view;
            view.Now = mGrowth; view.Selected = mGrowthRow; view.Fade = mGrowthFade; view.Flash = mGrowthFlash; view.FlashRow = mGrowthFlashRow;
            view.Feathers = mFeathers; view.Gold = mGold; view.Memories = mLore; view.PotionHeal = PotionHealth();
            view.OtherDamage = (1 + FeatherDamageBonus * static_cast<float>(mFeathers)) * (Gift(6) ? SvanSteelDamage : 1.f);
            view.OtherDamage *= Collection::Damage(mCollection, CitiesVisited());
            view.OtherTaken = (Gift(3) ? StoneDamageScale : 1.f) * Collection::DamageTaken(mCollection, CitiesVisited());
            if (mGrowthPage == 0) Growth::Draw(ui, view);
        }
        WorldMap::DrawMap(ui, mMapView, mMapFade);
        Story::DrawJournal(ui, mJournal);
        DrawPause(ui);
        Settings::Draw(ui, mUiFocused, false);
        Guide::Draw(ui, mGuidePage, mGuideFade);
    }

    // Her own menu (Esc): the same panel, gold and ink as her other windows. The engine's pause menu is not used.
    void Journey::DrawPause(Ui& ui) const
    {
        if (mPauseFade <= 0) return;
        using namespace Palette;
        const float S = ui.S, a = mPauseFade;
        constexpr float Width = 400, Row = 46, Gap = 5, Pad = 16, Head = 96, Foot = 44, Tiny = 1.55f, Small = 2.0f, Name = 2.6f;
        struct Entry { const wchar_t* Label; const wchar_t* Note; };
        const Entry entries[PauseRows] = {
            {L"Continue the journey", L""}, {L"Nyxara", L"wings, swords, armour"}, {L"The story", L"legend and memories"}, {L"The map", L""},
            {L"Settings", L"picture, sound, mouse"}, {L"Guide", L"how to play, what it needs"}, {L"To the start screen", L"the road is saved"},
            {L"Leave the game", L"the road is saved"}};
        const float w = Width * S, h = (Head + PauseRows * (Row + Gap) + Foot) * S;
        const float x = (ui.W - w) * .5f, y = (ui.H - h) * .5f;
        ui.Rect(0, 0, ui.W, ui.H, Black.Fade(.5f * a));
        ui.Nine(HudArt::Panel, x, y, w, h, White.Fade(a));
        ui.SpacedCentered(L"CAUCASIAN EAGLE", x + w * .5f, y + 16 * S, Tiny * S, 4 * S, Gold.Fade(a));
        ui.Centered(L"The road waits", x + w * .5f, y + 34 * S, Name * S, Ink.Fade(a));
        ui.Centered(L"Nothing moves while this is open.", x + w * .5f, y + 66 * S, Tiny * S, Dim.Fade(a));
        float cy = y + Head * S;
        for (int i = 0; i < PauseRows; ++i)
        {
            const bool selected = i == mPauseRow;
            const float cx = x + Pad * S, cw = w - 2 * Pad * S, ch = Row * S;
            if (mPauseOpen) Pointer::Add(Pointer::PauseRow, i, cx, cy, cw, ch);
            ui.Rect(cx, cy, cw, ch, Well.Fade(a * (selected ? .92f : .55f)));
            const Color edge = selected ? GoldLight.Fade(a * (.75f + .25f * std::sin(ui.Time * 4))) : Gold.Fade(a * .25f);
            const float line = (selected ? 2 : 1) * S;
            ui.Rect(cx, cy, cw, line, edge); ui.Rect(cx, cy + ch - line, cw, line, edge);
            ui.Rect(cx, cy, line, ch, edge); ui.Rect(cx + cw - line, cy, line, ch, edge);
            ui.Icon(HudArt::Diamond, cx + 20 * S, cy + ch * .5f, (selected ? 13 : 9) * S, (selected ? GoldLight : Faint).Fade(a));
            const Color ink = i >= 6 ? (selected ? Red : Dim) : (selected ? Ink : Dim);
            ui.Text(entries[i].Label, cx + 40 * S, cy + (ch - ui.Height(Small * S)) * .5f, Small * S, ink.Fade(a));
            ui.RightAligned(entries[i].Note, cx + cw - 14 * S, cy + (ch - ui.Height(Tiny * S)) * .5f, Tiny * S, (selected ? Dim : Faint).Fade(a));
            cy += (Row + Gap) * S;
        }
        ui.Centered(L"W  S  or the mouse      ENTER  take      ESC  back", x + w * .5f, cy + 10 * S, Tiny * S, Dim.Fade(a));
    }
}
