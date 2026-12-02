#pragma once

// Nyxara's horses (2026-11-27). The owner: "in characterlab , i want you to put at least 6 different kind of horses that
// nyxara will be able to sit on with with any button - any key we have free in character lab but in game it will be G
// to sit or take down from horse - also get me 6 different driving experience for each horse - so i will choose one or
// three and put them in nea the round pathes we have". Asked, the owner chose Meshy models, the Caucasus's own horses
// and its tales'.
//
// The six (made in Meshy from concept pictures, art/horses/meshy; refined by art/refine/refine_assets.py; compiled to
// assets/Compiled/Horses; rigged by art/horses/rig_horses.py: 23 joints, and its seat, stirrups and hooves, <Name>.rig):
//   TUSHETIAN  the small mountain horse of Tusheti: quick to start and to turn, high leaps, no slower uphill
//   KABARDIAN  the Kabardian warhorse: steady, and the longest wind (it tires at half the rate)
//   CAUCASIAN HORSE  the golden Karabakh: the fastest gallop (named so by the owner, 2026-11-27)
//   RASHI      the winged horse of the tales: its wings open as it leaps; Space held in the air, it glides
//   FIRE       a horse of fire: embers under its hooves, a burst of them as it lands
//   FROST      a horse of frost: rime under its hooves and as it lands; it slides wide in its turns
// Every horse moves by code (no clips): its gaits (walk, trot, canter, gallop: each leg on its own beat, its hoof kept
// where it is put down while it bears and lifted and swung forward after; its leg bent to it by a reach of its three
// bones), its body's rise and rock, its neck's nod, its tail, a leap's tuck, a rear, and the winged one's wings.
//
// Her six ways of riding (each on every horse: 36 to try; the owner chooses one or three):
//   1 REINS   W canter, Shift gallop, Ctrl walk; A D turn it; S stops it, then backs it
//   2 GAITS   W a gait up and S a gait down (stand, walk, trot, canter, gallop; under standing it backs), kept with no
//             key held; Shift held gallops; A D turn it
//   3 LOOK    it goes where the view looks: W canter, Shift gallop, Ctrl walk; A D step it aside; S backs it
//   4 SPURS   each W a spur: speed, more of it in time with its stride; it slows by itself; a winded horse spurred
//             rears; S reins it in; A D turn it
//   5 WEIGHT  a heavy horse: slow to gather speed and to lose it, wide turns leaning hard, sliding wide at speed
//   6 WIND    quick as the wind: at once at speed, sharp turns, S turns it round on its haunches, A or D twice a leap
//             aside, Shift a burst
// Space: a leap, in every way. Its wind runs out in a long gallop and comes back at a walk.
//
// The kit owns them (NyxaraKit::LoadHorses): it moves the one she rides by the engine's own move (the session's
// impulses, her facing, a leap's rise), poses her on it (NyxaraRide.h) and draws them. T in the Character Lab (G in the
// game, once chosen) gets her on the horse by her, or down, or calls hers to her.

#include "DoorwaysGpuSkinningTypes.h"
#include "NyxaraRide.h"
#include "Rendering/DoorwaysGpuMesh.h"

#include <DirectXMath.h>
#include <d3d11.h>
#include <wrl/client.h>

#include <array>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <vector>

class Renderer;
struct WorldState;

namespace Doorways
{
    struct DoorwaysSkeleton;
    struct DoorwaysSkeletonPose;
    enum class DoorwaysInputAction;

    // A horse's skeleton as art/horses/rig_horses.py writes it (the joint numbers must match). Mesh units; the nose along
    // +Z, the hooves on y = 0, its left at x < 0.
    struct HorseRig
    {
        enum Joint
        {
            Pelvis, Chest, Neck, Neck2, Head, Tail, Tail2,
            FrontUpL, FrontKneeL, FrontFetlockL, FrontUpR, FrontKneeR, FrontFetlockR,
            HindUpL, HindHockL, HindFetlockL, HindUpR, HindHockR, HindFetlockR,
            WingL, WingL2, WingR, WingR2,
            JointCount
        };
        int Parent[JointCount]{};
        int Order[JointCount]{};                  // parents before children
        DirectX::XMFLOAT3 Pivot[JointCount]{};
        DirectX::XMFLOAT3 Seat{};                 // the middle of its seat
        DirectX::XMFLOAT3 Stirrup[2]{};           // its left stirrup's tread, its right's
        DirectX::XMFLOAT3 Hoof[4]{};              // front left, front right, hind left, hind right (on the ground)
        float Width = .25f;                       // half its barrel's width under the seat
        float Belly = .6f;                        // the height of its belly
        DirectX::XMFLOAT2 Side[24]{};             // how far it reaches out round its seat (its body, saddle, cloth): (height, reach), low to high
        int SideCount = 0;
        DirectX::XMFLOAT3 Bit[2]{};               // the bit's rings: at its mouth's left, at its right (its head carries them)
        bool HasBit = false;
        // how far its head, neck and withers reach out to each side, on a grid over (y, z) before its seat (the reins lie
        // on them): in each cell its reach to its left and right (-1: nothing) and the two joints that carry it there
        struct Cell
        {
            float Out[2] = {-1, -1};
            int Joint[2] = {0, 0};
            float Weight[2] = {1, 0};
        };
        float MapY = 0, MapZ = 0, MapCell = .03f;
        int MapRows = 0, MapCols = 0;
        std::vector<Cell> Map;                    // rows * cols
        const Cell* CellAt(float y, float z) const;   // (nullptr: nothing there)
        bool Load(const std::filesystem::path& path, std::string& error);
    };

    class NyxaraHorses
    {
      public:
        static constexpr int KindCount = 6, WayCount = 6;
        static const wchar_t* KindName(int kind);
        static const wchar_t* KindLine(int kind);
        static const wchar_t* WayName(int way);
        static const wchar_t* WayLine(int way);

        NyxaraHorses();
        ~NyxaraHorses();
        bool Load(Renderer& renderer, std::string& error);
        bool Loaded() const { return mLoaded; }
        // the six in a row from there, 'apart' metres apart, toward its right, each facing 'yaw'
        void Place(const WorldState& world, DirectX::XMFLOAT3 at, float yaw, float apart);

        void SetKind(int kind);                   // hers: the one called
        int Kind() const { return mKind; }
        void SetWay(int way);
        int Way() const { return mWay; }
        void Ask() { mAsked = true; }             // T (G): on the horse by her, down from it, or hers called to her
        bool Riding() const { return mRide != Ride::None; }    // getting on, on, or getting down
        bool Seated() const { return mRide == Ride::Seated; }
        int Ridden() const { return mRidden; }    // which horse (-1 none)
        DirectX::XMFLOAT3 At(int kind) const;     // where that horse stands (its hooves' middle, on the ground)
        float YawOf(int kind) const;              // and which way it faces
        void Drop(WorldState& world);             // down at once, where she is (her death; her being put elsewhere)

        struct Controls
        {
            bool W = false, S = false, A = false, D = false, Shift = false, Ctrl = false, Space = false;
            float ViewYaw = 0;
            // The kit's camera lock (0.5.6): Turn, rad to its right the mouse has turned the view by and the horse has
            // not turned yet: it turns by it at its own rate (MouseTurned: by how much, in this Update); ViewLocked,
            // the kit keeps the view on its back (the horse's own easing of the view behind it is left out).
            float Turn = 0;
            bool ViewLocked = false;
        };
        // A frame, after the kit's own travel and before her pose: what T asked; the horse she rides moved by her keys (the
        // engine moves it: the session's impulses, her facing, a leap's rise); the others standing or coming to her.
        // notice: a line to show, when there is one.
        void Update(WorldState& world, const Controls& keys, float dt, std::wstring& notice);
        // Her pose on it, after her clip's (her picture's own offsets put to nothing first: the kit)
        void PoseRider(const WorldState& world, const DoorwaysSkeleton& skeleton, DoorwaysSkeletonPose& pose, const DoorwaysSkeletonPose* grip = nullptr);   // (grip: a pose of hers with her fists closed)
        // (rider: how far from her place she is drawn this frame, Player::DrawnOffset: the horse she is on is drawn as far)
        void Draw(Renderer& renderer, const DirectX::XMMATRIX& viewProjection, const DirectX::XMFLOAT3& rider = {});

        // effects asked for this frame (the kit makes them, as its sparks)
        struct Spark
        {
            DirectX::XMFLOAT3 At{};
            DirectX::XMFLOAT4 Color{1, 1, 1, 1};
            int Count = 1;
            float Speed = 1, Size = .1f;
        };
        std::vector<Spark>& Sparks() { return mSparks; }
        float MouseTurned() const { return mMouseTurned; }   // rad of Controls::Turn the ridden horse turned by in the last Update
        float WingBounce() const { return mWingBounce; }   // (her wings: how her seat goes up and down, m/s)
        std::wstring Note() const;                // the lab's panel: the horse, its gait, speed and wind
        std::string Log() const;                  // a log's line

        // ---- the Eagle's Ascent's rings (2026-11-27, the owner: "take 3 horses ... so each horse only walk one round
        // path", and a stable at each ring's ends "where we take and deliver horses"). Off unless SetRing is called (the
        // Character Lab's horses are as they were). A ring's horse waits by a stable's door; G on it, then it is ridden
        // where she will, on its ring's way or off it, down the mountain too (2026-11-28), but no further than its stables at
        // the ring's ends; over a brink it goes, and falls (2026-11-29, the owner: "it should fall if where crossed the
        // edges"; before, it stopped at a brink unless it leapt); a leap asked with a gap of its way ahead is aimed over it.
        // G by either stable leaves it there; left anywhere else it waits there. It waits at whichever end she comes to;
        // she fallen, at the stable it was taken from (Home).
        struct Stable
        {
            DirectX::XMFLOAT3 Wait{};             // where its horse waits (before its door, off the way)
            float Heading = 0;                    // which way it faces there (along the ring, into it)
        };
        void SetWanted(unsigned kinds) { mWanted = kinds; }   // before Load: only these kinds (bit k: kind k) are loaded; 0: all
        // gaps: its way's gaps to leap (m along the line, m wide)
        void SetRing(int kind, const std::vector<DirectX::XMFLOAT3>& line, const Stable& first, const Stable& second,
                     const std::vector<DirectX::XMFLOAT2>& gaps);
        void Home(WorldState& world);             // she fell: off any, each at the stable it was taken from
        bool OnRings() const { return !mRings.empty(); }
        int HomeOf(int kind) const;               // the stable it waits at (0: the one nearer the ring's start, 1), -1 out on its ring, -2 none
        float AlongOf(int kind) const;            // m along its ring where it is, as last seen (-1: none)
        float AsideOf(int kind) const;            // m to the right of its way's middle, as last seen
        static std::wstring RingName(int kind);   // what the game calls it: CAUCASIAN HORSE, FIRE HORSE, FROST HORSE
        // what G does where she stands, for as long as she stands there (the game's prompt; 2026-11-28, the owner: "close to
        // horse ,near 1 meter, it should show nyxara that G lets her ride the horse"): RIDE THE ... where G gets her up on
        // its horse, LEAVE THE ... IN ITS STABLE on it by either of its stables; empty elsewhere, and off the rings
        const std::wstring& Prompt() const { return mPrompt; }
        // what it runs into breaks (the game's clay jars): each frame she rides one, where it is, which way it goes, how far it reaches
        using Trample = std::function<void(const DirectX::XMFLOAT3& at, float yaw, float reach)>;
        void SetTrample(Trample trample) { mTrample = std::move(trample); }
        // (tests: a ring's horse put there facing yaw, she with it if she rides it; how fast it goes)
        void Put(WorldState& world, int kind, const DirectX::XMFLOAT3& at, float yaw);
        float SpeedOf(int kind) const;

      private:
        enum class Ride { None, Mounting, Seated, Dismounting };
        enum Gait { Stand, Walk, Trot, Canter, Gallop, GaitCount };
        struct Horse;
        void Move(WorldState& world, Horse& h, const Controls& c, float dt, std::wstring& notice);
        void Wander(WorldState& world, Horse& h, float dt);
        void Animate(Horse& h, float dt, bool ridden);
        void BuildPose(Horse& h);
        void Seat(const WorldState& world, Horse& h, float dt);
        void Hold(bool on);
        void LayReins(const Horse& h);            // the reins' pieces this frame (mReinVertices, mReinIndices)
        void Strap(const std::vector<DirectX::XMFLOAT3>& line, float wide, float thick);
        float GroundAt(const WorldState& world, float x, float z, float nearY, float fallback) const;
        // the rings
        struct RingWay
        {
            int Kind = -1;
            std::vector<DirectX::XMFLOAT3> Line;
            std::vector<float> Along;             // m along it at each of its points
            std::vector<DirectX::XMFLOAT2> Gaps;  // its way's gaps: m along its line, m wide
            Stable Stables[2]{};
            float StableAlong[2]{};
            int Home = 0, From = 0;               // the stable it waits at (-1: left out on its ring), the one it was last taken from
            int Near = 0;                         // its line's point before the horse (searched round the last)
            float Left = -1;                      // s since she left it out on its ring
            float AlongNow = 0, AsideNow = 0;
            bool Placed = false;
        };
        RingWay* RingFor(int kind);
        const RingWay* RingFor(int kind) const;
        // where a place is on its ring: m along, m to the right of its middle, the way's direction there (level), its height
        void OnRing(RingWay& r, const DirectX::XMFLOAT3& at, float& along, float& aside, DirectX::XMFLOAT3& dir, float& lineY);
        DirectX::XMFLOAT3 RingPoint(const RingWay& r, float along) const;   // its line's point so far along
        void Stabled(WorldState& world, RingWay& r, int which, bool now);   // its horse to wait at that stable (now: put there)
        void LeftAt(WorldState& world, RingWay& r, std::wstring& notice);    // she got down: by a stable, it stays there; else it waits
        void RingRules(WorldState& world, float dt);   // (and the prompt: mPrompt)
        bool HasGround(const WorldState& world, float x, float z, float nearY) const;
        bool GapAhead(const WorldState& world, const Horse& h, const DirectX::XMFLOAT3& at) const;   // (its ring: a gap within a few strides)
        std::vector<RingWay> mRings;
        std::wstring mPrompt;                     // what G does where she stands (Prompt)
        unsigned mWanted = 0;
        Trample mTrample;

        bool mLoaded = false, mAsked = false, mWantsDown = false;   // (T at speed: reined in, then down)
        int mKind = 0, mWay = 0, mRidden = -1;
        Ride mRide = Ride::None;
        float mRideTime = 0;                      // s into getting on or down
        float mAirTop = -1e9f, mAirStill = 0;     // ridden off its feet: the highest it has been since it left the ground; s held still
        bool CannotCarry(const WorldState& world) const;   // falling far, or held off its feet: G gets her off it at once
        DirectX::XMFLOAT3 mFrom{}, mTo{};         // where she goes from and to as she gets on or down (her place)
        float mFromYaw = 0;
        float mCamLift = 0, mFollowWas = -1;
        float mWingBounce = 0, mSeatWas = 0;
        float mPull = 0;   // her hands drawn back on the reins (0 .. 1: as it stops or backs)
        DirectX::XMFLOAT3 mFists[2]{};            // her fists on the reins this frame (the world: as her pose has them)
        bool mFistsKnown = false;
        DoorwaysGpuMesh mReinMesh;                // the reins: from the bit over its head and neck to her fists, and between them
        bool mReinsMade = false;
        std::vector<DoorwaysGpuDMeshVertex> mReinVertices;
        std::vector<std::uint32_t> mReinIndices;
        bool mSeatKnown = false;
        float mViewSet = 1e9f, mMouseRest = 0;    // (the view behind the horse as it turns: not while the mouse turns it)
        float mMouseTurned = 0;                   // (MouseTurned)
        std::vector<Horse> mHorses;
        std::vector<Spark> mSparks;
        std::vector<DoorwaysInputAction> mHeld;   // the engine's moves taken away while she rides (given back as found)
        NyxaraRide::Poser mPoser;
        NyxaraRide::Saddle mSaddle;
        NyxaraRide::Blend mBlend;
        bool mPoserTried = false;
    };
}
