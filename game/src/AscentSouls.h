#pragma once

// Her souls that stand about the Eagle's Ascent (0.5.5, the owner 2026-11-29: "i also want those souls to live as well
// as in jars also in top of every tower and also all over round paths ... make them stand alone and let nyxara collect
// them only if nyxara touches that"; then "165 on towers, 5 each and other 90 spread over rings, 45 first, 30 second and
// 15 third rings and other 90 spread in cities 30 each"). Their places are found on the map's ground once its scene is
// up, the same every time, each with an id her save keeps once she has taken it:
//   towers   TowerSouls on the top of every tower, spread over its floor, each where she can stand and can walk to from
//            where its stair comes out (its "towerstair" record's top)
//   rings    RingSouls along each ring round the mountain, evenly with a little give, across its way, none over a gap
//            for the horses' leaps
//   cities   CitySouls in each cliff city, spread over its streets, flights and terraces (along its two ways up, its
//            "citywalk" records)
// Each is of the element she gathers when she finds it (NyxaraSouls draws them: standing near her, a glow further off).
// She takes one by coming near it (0.5.6: within SoulTakeReach, two metres, the owner's "near soul 1-2 meter"; by her
// body's touch before), on foot, in flight or on her horse (from a little farther): her way swept each frame, so that
// none is passed between two frames. The game counts it (EaglesAscentGame).

#include <DirectXMath.h>

#include <string>
#include <vector>

struct DoorwaysRuntimeScene;

namespace Doorways
{
    class NyxaraSouls;
}

namespace CaucasianEagle
{
    class EaglesAscent;

    class AscentSouls
    {
    public:
        enum Where { Tower, Ring, City };
        struct Place
        {
            std::string Id;            // "tower<k>.<i>", "ring<r>.<i>", "city<c>.<i>"
            DirectX::XMFLOAT3 P{};     // where it hangs (Hover over the ground)
            int Where = Tower, Of = 0; // a tower, ring or city, and which (the map's order)
            bool Taken = false;
            int Key = -1;              // standing in NyxaraSouls now (its key), or not (-1)
        };
        static constexpr float Hover = 1.15f;         // m over the ground: at her middle
        static constexpr float StandNear = 70.f;      // m from her: standing (and moving), so near
        static constexpr float BeaconFar = 450.f;     // m from the eye: a glow, so far
        static constexpr float Jump = 12.f;           // m in a frame: she was put elsewhere (nothing on that line is touched)

        void Lay(const DoorwaysRuntimeScene& scene, const EaglesAscent& map);
        bool Laid() const { return mLaid; }
        const std::vector<Place>& Places() const { return mPlaces; }
        int Asked = 0;                         // places asked for: every tower's, ring's and city's
        std::vector<std::string> Report;       // (Lay) each tower's, ring's and city's: how many found, and why fewer

        // Her way this frame (her feet from 'from' to 'to'), how far her body reaches across (m), and how far under and over
        // her feet: the places she touched, taken now (their indices; the game sends each into her and counts it).
        std::vector<int> Touch(const DirectX::XMFLOAT3& from, const DirectX::XMFLOAT3& to, float reach, float below, float above);
        // Each frame: those near her stand in 'souls', of 'element'; further ones are glows (as far as the eye sees them).
        void Show(Doorways::NyxaraSouls& souls, const DirectX::XMFLOAT3& her, const DirectX::XMFLOAT3& eye, int element);
        void Forget(int index) { if (index >= 0 && index < static_cast<int>(mPlaces.size())) mPlaces[static_cast<size_t>(index)].Key = -1; }   // (its soul is on its way to her)

        std::vector<std::string> TakenIds() const;
        // as her save has them: those it names taken, the rest waiting again (those standing that it names: gone)
        void Restore(const std::vector<std::string>& taken, Doorways::NyxaraSouls& souls);
        int Left() const;                      // not taken

    private:
        std::vector<Place> mPlaces;
        bool mLaid = false;
    };
}
