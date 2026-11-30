#pragma once

// The cliff cities' townspeople (2026-11-28). The owner: "in cities i want some NPCs , create at least 10-15 different 3D
// model of people, make sure windy,icy and fire people has different look and let them walk/work/manage/handle the
// cities"; and of their moves: "use meshy for animations also then".
//
// Fifteen people, five of each city's people, made with Meshy (art/people/meshy/make_people.py) and baked for the game by
// art/people/bake_people.py into assets/Compiled/People (<Name>.dmesh, <Name>BaseColor.png, <Name>Normal.png and
// <Name>.folk). Every move is Meshy's: its rig's walk and run and four of its animation library's for each; none is posed
// by code here, only played, looped and blended (a crossfade between two moves and where a move starts again):
//   the City of the Winds (the first ring's): a mason, a water carrier, the headman, a watchman, a wool trader
//   the City of Fire (the second's): a smith, a coal porter, the forge mistress, a forge guard, a smelter
//   the City of Frost (the third's): an ice carver, a fur trader, the keeper, a guard, an ice hauler
// Nine in each city, at their work:
//   GUARD    one at each of its two stairways' feet, watching the way below (their look-arounds), pacing beside it now
//            and then
//   CARRIER  up and down a stairway and along its terraces, stopping on the way to set down, pick up, talk or rest
//   WORKER   at a house's front, at their work (hammer, axe, pull, kneel, push), resting between, going to another house
//            by the stairways now and then
//   SELLER   at a house's door, facing out, talking with her hands
//   HEAD     the headman, the forge mistress, the keeper: from one worker to the next, talking with each; the worker
//            turns to listen
// She near (MeetRange), each one stops and turns to her; one who knows a bow bows; one that has met her meets her again
// only MeetAgain seconds after (she standing by it, it goes back to its work). They stand on the map's walkable ground
// (the engine's own query, every frame) and keep out of the houses (their footprints); they are moved within WakeRange of
// her, drawn within DrawRange of the camera and cast shadows within ShadowRange of it.
// CAUCASIAN_EAGLE_FOLK=0: none (a test's baseline).

#include "DoorwaysGpuSkinningTypes.h"
#include "EaglesAscent.h"
#include "Rendering/DoorwaysGpuMesh.h"

#include <DirectXMath.h>
#include <d3d11.h>
#include <wrl/client.h>

#include <string>
#include <vector>

class Renderer;
struct WorldState;
struct DoorwaysRuntimeScene;

namespace CaucasianEagle
{
    class CityFolk
    {
    public:
        static constexpr int KindCount = 15;
        static constexpr float WakeRange = 320.f, DrawRange = 150.f, ShadowRange = 45.f, MeetRange = 3.5f, MeetAgain = 25.f;
        enum Role { Guard, Carrier, Worker, Seller, Head, RoleCount };
        static const char* KindName(int kind);   // its files' name (WindMason ...)
        static const char* RoleName(int role);

        // The people compiled (a kind not compiled is left out; none: Loaded() false, and true)
        bool Load(Renderer& renderer, std::string& error);
        bool Loaded() const { return mLoaded; }
        // Moves them; the first time the map's scene is there, places them in the cities (Placed(); PlaceReport says how)
        void Update(const WorldState& world, const EaglesAscent& map, float dt);
        bool Placed() const { return mPlaced; }
        void Draw(Renderer& renderer, const DirectX::XMFLOAT3& eye, const DirectX::XMMATRIX& viewProjection);
        void DrawShadows(Renderer& renderer, const DirectX::XMFLOAT3& eye, const DirectX::XMMATRIX& lightViewProjection);
        int Drawn = 0, Shadowed = 0;              // last frame's
        std::vector<std::string> PlaceReport;

        // (the townspeople's test)
        struct Seen
        {
            int Kind = 0, City = 0, Role = 0; DirectX::XMFLOAT3 P{}; float Yaw = 0; std::string Clip; bool Meeting = false, Walking = false;
            float Walked = 0; int Clips = 0;      // m walked since placed; how many moves it has played
            float MetAgo = 1e9f;                  // s since it last met her (it meets her again only past MeetAgain)
        };
        int Count() const { return static_cast<int>(mPeople.size()); }
        Seen Look(int person) const;
        // Is (x, z) in a house of that city, or within margin of one (m; a margin under 0: in it by more than -margin)?
        bool InHouse(int city, float x, float z, float margin) const;

    private:
        struct Clip
        {
            std::string Kind, What; int Frames = 0; float Fps = 30, Pace = 0, Length = 0; bool Walk = false;
            std::vector<float> M;                 // frames x joints x 12: each joint's skinning matrix, row-vector, 4 rows x 3
        };
        struct Model
        {
            bool Loaded = false; int Joints = 0; float Foot = 0, Height = 0, Facing = 0;
            Doorways::DoorwaysGpuMesh Mesh; Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> Texture, Normal;
            size_t Slots = 1;                     // its materials' count (its submeshes' highest + 1)
            std::vector<Clip> Clips;
            int Walk = -1;                        // its own Meshy walk when it has one, else its rig's
            std::vector<int> Work, Talk, Rest, Look, Bow;
        };
        // A step of a person's plan: walk Path; turn to Yaw; play Clip Times times (or For seconds when For > 0)
        // (With: the person who listens to it meanwhile, turned to it)
        struct Step { int Do = 0; std::vector<DirectX::XMFLOAT3> Path; float Yaw = 0; int Clip = -1, Times = 1, With = -1; float For = 0; };
        enum StepKind { WalkTo, TurnTo, Play };
        // Where one stands at work: its place and facing, its stairway (CityWalks' index) and the point of it nearest
        struct Spot { DirectX::XMFLOAT3 P{}; float Yaw = 0; int Walk = -1, Index = 0, House = -1, Taken = -1; };
        struct Town
        {
            int City = 0, Style = 0;
            std::vector<int> Walks;               // its two stairways (CityWalks' indices)
            std::vector<Spot> Gates, Works, Doors;
            std::vector<std::vector<DirectX::XMFLOAT3>> Paces;   // a guard's pacing, by gate
            std::vector<DirectX::XMFLOAT3> Street;   // from the first stairway's foot along the way to the second's ({} none)
            std::vector<int> Workers;             // its workers and sellers (people's indices), whom its head goes to
        };
        struct Person
        {
            int Kind = 0, InTown = 0, Role = 0, Walk = 0, AtSpot = -1, Index = 0, Dir = 1;   // its town, stairway, spot, point and way on it
            DirectX::XMFLOAT3 P{}; float Yaw = 0, Ground = 0;
            std::vector<Step> Plan; size_t At = 0, Point = 0; int TimesLeft = 0; float StepClock = 0;
            int Now = -1, Was = -1; float NowT = 0, WasT = 0, Fade = 1, FadeFor = .3f, Rate = 1;   // its moves: now, and the one it leaves
            bool Loop = true, Begun = false;
            bool Meeting = false, Bowed = false; float MeetClock = 0, MetAgo = 1e9f; DirectX::XMFLOAT3 MeetAt{}; int MeetClip = -1;
            int Listening = -1;                   // the head it listens to (people's index)
            unsigned Seed = 1; int Rounds = 0, Visit = 0, Clips = 0; float Walked = 0, Speed = 0;
            Doorways::DoorwaysGpuSkinningPalette Palette; DirectX::XMFLOAT4X4 World{};
            bool Awake = false, Posed = false;
        };

        bool LoadKind(Renderer& renderer, int kind, std::string& error);
        void Place(const DoorwaysRuntimeScene& scene, const EaglesAscent& map);
        void PlaceTown(const EaglesAscent& map, int city, const std::vector<EaglesAscent::CityHouse>& houses);
        bool GroundAt(float x, float z, float nearY, float& y) const;
        bool Clear(const Town& town, const DirectX::XMFLOAT3& a, const DirectX::XMFLOAT3& b) const;   // walkable, and in no house
        float FromWalks(const Town& town, float x, float z) const;   // m to its stairways' nearest
        std::vector<DirectX::XMFLOAT3> Route(const Town& town, int fromWalk, int fromIndex, int toWalk, int toIndex) const;
        void Replan(Person& p);
        void PlanGuard(Person& p, Town& town);
        void PlanCarrier(Person& p, Town& town);
        void PlanWorker(Person& p, Town& town);
        void PlanHead(Person& p, Town& town);
        void Start(Person& p, int clip, float fade, bool loop);
        void Next(Person& p);
        void Move(size_t person, const WorldState& world, float dt);
        void Pose(Person& p);
        int Pick(Person& p, const std::vector<int>& clips) const;
        float Random(Person& p) const;

        bool mLoaded = false, mPlaced = false;
        std::vector<Model> mModels;
        std::vector<Town> mTowns;
        std::vector<Person> mPeople;
        std::vector<std::vector<DirectX::XMFLOAT3>> mWalkPoints;   // the map's CityWalks' points, by its index
        std::vector<std::vector<float>> mHouses;   // by town: x z yaw halfWidth halfDepth, five a house
        const DoorwaysRuntimeScene* mScene = nullptr;
    };
}
