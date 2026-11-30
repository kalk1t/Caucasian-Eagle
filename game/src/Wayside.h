#pragma once

// What lies beside the Eagle's Ascent's roads (game 0.5, the owner, 2026-11-20): clay jars.
//
// Clay jars: Georgia's old craft of clay (the qvevri, the wine vessel kept since the eighth millennium BC, the doki jug,
// the kotso pot, the kvibri). In every road (the way, the caves and the rings round the mountain) a group of 3 to 5 of
// them stands beside it: since 0.5.5 720 groups (the owner, 2026-11-29: "lets decrease the groups of jars down to
// 720"), of the 1,015 laid every 30 to 50 m as before, kept evenly all along, each where it was. Her blades break them
// (NyxaraKit's blow listener: Strike), and her horse's hooves; what is inside shows then: souls, a healing potion, or
// nothing.
// (The hidden places, 73 cairns with a gold light that paid 8 crystals each, were taken away on 2026-11-21: the owner,
// "i want those hidden places to be removed fully".)
// Every jar has an id that is the same every time the map is laid out (its road and its place along it): the Eagle's
// Ascent's save keeps the broken ones.
// What they hold (0.5.5; the crystals they held from 0.5.2 to 0.5.4 are gone with the quests they bought): in one group
// of every 5 to 7 one jar holds 1, 2 or 3 of her souls ("make it hard to find them"), JarSouls in all; JarPotions of the
// others a potion each, as many as before ("keep the potions same amount and keep them between that 720 jars"); the
// rest nothing. The same jars, the same way, every time.
// A potion she has no room for (she carries MaxPotions) is not lost (0.5.6; the owner, 2026-11-29: "5 is maxium so she
// cant take 6th potion, leave it on the ground so she can pick if she comes back"): its flask stands where its jar
// stood, in a red light, until she comes within her reach of it with room for it (SoulTakeReach); her save keeps it there.

#include "Rendering/DoorwaysGpuMesh.h"

#include <d3d11.h>

#include <DirectXMath.h>
#include <string>
#include <vector>

struct DoorwaysRuntimeScene;
struct WorldState;
class Renderer;

namespace CaucasianEagle
{
    class EaglesAscent;

    class Wayside
    {
    public:
        struct Jar
        {
            std::string Id;
            DirectX::XMFLOAT3 P{};
            float Yaw = 0, Size = 1, Tint = 0;
            int Shape = 0;            // 0 qvevri, 1 doki, 2 kotso, 3 kvibri
            int Souls = 0;            // what is in it: her souls (of the element she gathers when they come out)
            bool Potion = false;
            bool Broken = false;
            bool Left = false;        // broken, and its potion stands where it stood: she had no room for it (0.5.6)
            bool Way = false;         // beside the way (else in a cave or on a ring round the mountain)
        };
        struct Gain
        {
            int Souls = 0, Potions = 0, Jars = 0;
            int Left = 0;                 // potions she had no room for: left where their jars stood
            DirectX::XMFLOAT3 At{};       // the last jar broken (its middle)
            DirectX::XMFLOAT3 SoulsAt{};  // the jar its souls came out of (its middle)
        };

        bool Load(Renderer& renderer, std::string& error);      // the jars' meshes
        bool Laid() const { return mLaid; }
        // the jars along every road (needs the map's ground: once its scene is up)
        void Lay(const DoorwaysRuntimeScene& scene, const EaglesAscent& map);
        // jars set down by hand in place of the roads' (the Character Lab's, 2026-11-29: a few to break before her)
        void Put(const std::vector<Jar>& jars) { mJars = jars; mShards.clear(); mLaid = true; }
        static constexpr int AllPotions = 1 << 20;   // (Strike's room: every potion taken; the Character Lab's jars)
        // her blow from 'from', facing yaw, reaching reach m within arc degrees of her facing: the jars it breaks; of their
        // potions she takes as many as she has room for (potionRoom), the others are left where their jars stood
        Gain Strike(const DirectX::XMFLOAT3& from, float yaw, float reach, float arcDegrees, int potionRoom = AllPotions);
        // The potions left that her way this frame passes within reach of (her feet from 'from' to 'to', her body reaching 'reach' m
        // across, 'below' m under and 'above' m over her feet), as many as she has room for; 'at': the last one taken.
        int TakeLeft(const DirectX::XMFLOAT3& from, const DirectX::XMFLOAT3& to, float reach, float below, float above, int room, DirectX::XMFLOAT3& at);
        void Update(float dt);
        void Draw(Renderer& renderer, const WorldState& world, const DirectX::XMMATRIX& viewProjection, ID3D11ShaderResourceView* glowTexture);
        // a light for this frame (her growth's lights on her wings, blades and armour), drawn with the rest
        void Glow(const DirectX::XMFLOAT3& at, float size, const DirectX::XMFLOAT4& color) { mGlows.push_back({at, size, color}); }

        std::vector<std::string> BrokenIds() const;
        std::vector<std::string> LeftIds() const;               // the broken jars whose potions stand there still
        void Restore(const std::vector<std::string>& broken, const std::vector<std::string>& left = {});   // as the save has them
        const std::vector<Jar>& Jars() const { return mJars; }
        // (Lay) the groups laid along the roads, those kept, and what found no jar to hold it (none, with the roads as they are)
        int GroupsLaid = 0, Groups = 0, SoulsUnplaced = 0, PotionsUnplaced = 0;

    private:
        struct Shard { DirectX::XMFLOAT3 P{}, V{}; float Ground = 0, Spin = 0, Size = .1f, Life = 0, Tint = 0; bool Resting = false; };
        struct GlowLight { DirectX::XMFLOAT3 At{}; float Size = 1; DirectX::XMFLOAT4 Color{}; };
        std::vector<Jar> mJars;
        std::vector<Shard> mShards;
        std::vector<GlowLight> mGlows;
        Doorways::DoorwaysGpuMesh mShapes[4], mBands[4], mQuad, mFlask, mFlaskBand, mFlaskCork;
        bool mMeshes = false, mLaid = false;
        float mTime = 0;
    };
}
