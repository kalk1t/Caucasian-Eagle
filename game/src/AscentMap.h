#pragma once

// The Eagle's Ascent's detailed map: the M key (0.5.2; the owner 2026-11-21: "make Detailed Map for M and let user explore
// whole map while M is open with mouse").
//
// The whole round mountain from above, north up: a picture of it made from the map's own data (art/map/build_ascent_map.py:
// its heights, the ground's paint, every tree, the sea, relief and contour lines), and over it, drawn sharp at any zoom,
// the way up, the rings round the mountain, the caves, the Eagle Nests, the bosses, the creatures still waiting, and
// Nyxara with the way she faces. The game stands still while it is open.
//   drag (left button)      moves the map; let go, it runs on and slows
//   mouse wheel, + and -    closer and further, about the pointer
//   W A S D, arrows         move the map
//   Space                   back to her
//   pointer over a mark     what it is
//   double click            her pin put there; on her pin, it is taken off
// Its picture: assets/ui/Map/AscentMap.jpg, and AscentMap.txt (the picture's extent in metres).
//
// The radar (0.5.6; the owner, 2026-12-02: "on the left top side i want to have precise radar for nyxara to orient in
// map"): the same map round her in a round glass at the HUD's top left while she plays (DrawRadar): the picture itself,
// the way, the rings, the footpaths, the caves and the signs where they are, her in its middle with the way she faces,
// the creatures awake where they are now, the north on its rim. It turns with the view (what is before the camera is at
// its top), or keeps the north up. The glass has no round mask to draw through (the engine's HUD draws rectangles): the
// picture is drawn as rows of whole texels, each as long as the glass is wide there and turned about the glass's middle,
// their stepped ends under the rim.
//
// Her pin (0.5.6; the owner, 2026-12-02: "twice click on any point in M map gonna give nyxara the direction toward that
// point"): the game keeps it (EaglesAscentGame); here it is drawn on the map and on the radar, with a line from her to it;
// out of the glass, an arrowhead on the rim where it lies.

#include "GameUi.h"

#include <d3d11.h>
#include <DirectXMath.h>
#include <functional>
#include <string>
#include <vector>
#include <wrl/client.h>

class Renderer;

namespace CaucasianEagle
{
    class AscentMap
    {
    public:
        // Loads the picture once. False (with 'error') when it is missing.
        bool Load(Renderer& renderer, std::string& error);
        bool Loaded() const { return mPicture != nullptr; }

        bool Open = false;
        void Show(const DirectX::XMFLOAT3& her);
        // (tests: opened over a place, 'span' metres across the shorter side of its area; 0: the whole of it)
        void ShowAt(float x, float z, float span);
        void Hide() { Open = false; mDragging = false; }

        // A place on the map. Kind picks its sign; Title and Line are what the pointer over it shows; Count: a group's
        // creatures, a city's or a stable's colour (0 the winds' city's, 1 fire's, 2 frost's: EaglesAscent::CliffCity);
        // Group: a group's number among the map's placements (the radar leaves its dot out while its creatures are awake:
        // they are shown where they are), else -1.
        enum Kind { Nest, NestSaved, Boss, BossBeaten, Group, CaveGroup, Summit, Start, City, Stable };
        struct Mark { DirectX::XMFLOAT3 P{}; Kind What = Group; std::wstring Title, Line; int Count = 0; int GroupId = -1; };
        struct Data
        {
            const std::vector<DirectX::XMFLOAT3>* Trail = nullptr;                // the way up
            const std::vector<std::vector<DirectX::XMFLOAT3>>* Rings = nullptr;   // the trails round the mountain
            std::vector<const std::vector<DirectX::XMFLOAT3>*> Paths;             // the walk paths between the rings
            const std::vector<std::vector<DirectX::XMFLOAT3>>* Caves = nullptr;   // each cave's middle line
            std::vector<Mark> Marks;
            DirectX::XMFLOAT3 Her{}; float HerYaw = 0, LookYaw = 0; bool Flying = false;
            float Summit = 0;
            bool Pinned = false; DirectX::XMFLOAT3 Pin{};                        // her pin (the game's), on the land
            std::function<float(float, float)> Land;                             // the land's height (for the pointer)
            std::function<std::wstring(float)> ZoneAt;                           // the zone's name at a height
        };

        // Each frame while it is open: the pointer (x < 0: none), its button, a click, the wheel (notches), the keys
        // held (dx, dz: -1..1 each), Space pressed; the screen's size.
        void Update(float x, float y, bool down, bool click, float wheel, float keyX, float keyZ, float zoomKeys, bool home,
                    const DirectX::XMFLOAT3& her, float realDt, float screenW, float screenH, float S);
        void Draw(Ui& ui, const Data& data);
        // (for its test: the view, and where a world point is on the screen)
        float CentreX() const { return mCX; }
        float CentreZ() const { return mCZ; }
        float Scale() const { return mScale; }
        DirectX::XMFLOAT2 ScreenOf(float x, float z) const { return ToScreen(x, z); }
        // The world point under a point of the screen (a double click puts her pin there). False: not over the map's
        // area, or off the picture.
        bool WorldAt(float sx, float sy, float& x, float& z) const;

        // The radar: where its glass is on the screen, and what of the map is in it.
        struct Awake { DirectX::XMFLOAT3 P{}; int GroupId = -1; bool Boss = false; };   // a creature awake now, where it is
        struct Radar
        {
            float X = 0, Y = 0, R = 60;      // its middle and its rim's radius on the screen, px
            float S = 1;                     // the HUD's scale: its signs' sizes
            float Reach = 100;               // metres from her to the glass's edge
            bool NorthUp = false;            // the north at its top; else what the view looks at
            std::vector<Awake> Creatures;    // the creatures awake
            bool HasNest = false; DirectX::XMFLOAT3 Nest{};   // the next Eagle Nest up the way: on the rim while it is out of the glass
        };
        // Draws it with the map's 'data' (Her: where she is drawn; no words are read from it).
        void DrawRadar(Ui& ui, const Data& data, const Radar& radar);
        // Parts of the rim's radius R: lines and signs are seen out to RadarSeen (Reach metres from her are there); what
        // is further is shown on the rim, at RadarOnRim.
        static constexpr float RadarSeen = .866f, RadarOnRim = .911f;
        // What the radar drew last (its test): the yaw at its top and its px a metre; how many rows of the picture, pieces
        // of lines and signs; her pin: drawn at all, in the glass (else its arrowhead on the rim), px from the glass's middle.
        struct RadarDrawn { float Up = 0, Scale = 0; int Rows = 0, Lines = 0, Signs = 0, Creatures = 0; bool Pin = false, PinInGlass = false; float PinX = 0, PinY = 0; bool Nest = false, NestInGlass = false; };
        const RadarDrawn& LastRadar() const { return mRadarDrawn; }

    private:
        RadarDrawn mRadarDrawn;
        Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> mPicture;
        float mW = 0, mH = 0, mX0 = 0, mX1 = 0, mZ0 = 0, mZ1 = 0;   // its size in texels; its extent in metres
        // the view: the world point at the middle of the map's area and screen pixels a metre (shown, and wanted)
        float mCX = 0, mCZ = 0, mScale = .2f, mWantX = 0, mWantZ = 0, mWantScale = .2f;
        float mGoX = 0, mGoZ = 0;            // m a second it still moves after a drag
        bool mDragging = false; float mLastX = 0, mLastY = 0, mPointerX = -1, mPointerY = -1;
        float mAreaX = 0, mAreaY = 0, mAreaW = 1, mAreaH = 1;      // where the map is on the screen (beside its panel)
        float FitScale() const;
        float MostScale() const { return 3.5f; }
        void Clamp();
        DirectX::XMFLOAT2 ToScreen(float x, float z) const;
        DirectX::XMFLOAT2 ToWorld(float sx, float sy) const;
    };
}
