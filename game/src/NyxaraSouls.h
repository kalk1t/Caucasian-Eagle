#pragma once

// Her souls (2026-11-29). The owner: "i want to exchange the quests and crystal system fully, we keep jars everywhere it
// is now but now instead of crystals i want nyxara to collect wind/fire and ice souls ... instead of number counting
// souls i want her to have a loading bar where souls are filling the windy effect soul bar, then fire and icy as it
// needs. but first i want to try that in character lab, so create at least 3 different soul for wind fire and ice and i
// will choose one of each ... when nyxara finishs collecting and becomes windy only then she starts collecting fire
// souls and same after becoming fire it starts collecting ice souls".
//
// A clay jar she breaks lets its souls out: they burst up out of it, hang a moment over it, one after another, and fly
// into her, curving; each that reaches her flares on her and fills her soul bar a little (NyxaraHud's soul bar, drawn in
// the chosen of its three systems). She gathers one element at a time, wind, then fire, then ice; when a bar is full she
// becomes that element (THE HIGHLANDS, AMIRANI'S FIRE, MOONLIT: her gear), and the burst of it round her is drawn here
// (Become). Whoever keeps her bars (the Character Lab, and since 0.5.5 the game: EaglesAscentGame) counts what Update
// says reached her. The owner chose (2026-11-29, "bar second is choosen and 3rd options for each element"): the RINGS
// bars (NyxaraHud) and the third of each element, SKY SERPENT, CINDER SWARM and MOON WISP.
//
// In the game souls stand about the mountain too, waiting for her (Stand: on the towers' tops, on the rings, in the
// cliff cities; AscentSouls keeps where): each hangs where it is, in its own way, until she comes within her reach of it (Take; her touch until 0.5.6), and then
// it goes into her as one out of a jar does. Too far from her to stand, one is a glow where it waits (Beacon).
//
// The nine (Describe), three of each element, each its own shape, its own way of moving and of reaching her:
//   WIND  ZEPHYR KNOT     a knot of wind: a swirl turning fast round a pale jade heart, two bands of air wheeling about it
//                         on their own slants, a trail of fine streaks
//         EAGLE FEATHER   golden feathers of light wheeling round a sky-blue heart, streaming behind it as it flies, one
//                         now and then falling away, turning as it falls (THE HIGHLANDS' blue and gold)
//         SKY SERPENT     a ribbon of wind a metre long that winds through the air behind a bright head, looping as it
//                         waits, weaving as it comes
//   FIRE  EMBER HEART     a heart of fire that beats twice and rests, tongues of flame standing up off it, embers going up
//         FIREBIRD        a little bird of fire: two wings of flame beating, a tail of flame behind it, sparks shaken off
//         CINDER SWARM    nine sparks wheeling round one another like fireflies, each drawing its own short line,
//                         closing into one as it reaches her
//   ICE   FROST SHARD     a cluster of ice crystals turning round a cold heart, glints going off their points, snow
//                         falling from it
//         SNOWFLAKE       a star of ice turning, a ring of frost breathing round it, glitter left behind it
//         MOON WISP       a pale ghost of moonlight: a long veil behind a cold heart, torn at its edges, mist going up
//                         from it (MOONLIT's teal and violet)
// All of it is light (the engine's Light material, from the flair's atlas: NyxaraFlair; its SNOWFLAKE and SWIRL cells
// are the souls' own), and while any of it is out it sets the picture's glow, where her flair has set none (Draw).

#include <DirectXMath.h>
#include <d3d11.h>
#include <wrl/client.h>

#include <cstdint>
#include <string>
#include <vector>

#include "Rendering/DoorwaysGpuMesh.h"

class Renderer;

namespace Doorways
{
    class NyxaraSouls
    {
    public:
        static constexpr int Elements = 3, Designs = 3;
        enum Element { Wind, Fire, Ice };
        struct Info { const wchar_t* Name = L""; const wchar_t* What = L""; };
        static Info Describe(int element, int design);
        static const wchar_t* ElementName(int element);   // WIND, FIRE, ICE
        static const wchar_t* BecomesName(int element);   // what she becomes when its bar is full: THE HIGHLANDS, AMIRANI'S FIRE, MOONLIT
        // A design's colours as a screen shows them (0..1): its deepest, its body, its hottest (her soul bar takes them).
        static void Colours(int element, int design, float out[3][3]);

        // Its textures and its mesh (false: what is missing; then nothing is drawn, though souls still reach her).
        bool Load(Renderer& renderer, std::string& error);
        bool Loaded() const { return mLoaded; }
        bool Failed() const { return mFailed; }
        void Choose(int element, int design);              // the design this element's souls take (those out keep theirs)
        int Chosen(int element) const;

        // A jar lets its souls out: so many, of this element, from there (the jar's middle).
        void Release(const DirectX::XMFLOAT3& at, int count, int element);
        // A soul standing there (where it hangs), of this element, waiting for her: its key (for Take and Unstand).
        int Stand(const DirectX::XMFLOAT3& at, int element);
        void Take(int key);              // she reached it: it goes into her (Update counts it as it reaches her)
        void Unstand(int key);           // gone without her (she is far from it again, or her save has it back)
        void Restyle(int element);       // those standing take this element's look (she gathers the next)
        void ClearGoing();               // those on their way to her gone (she fell: her save again); those standing kept
        // This frame, a soul too far from her to stand: a glow where it waits (drawn with the rest, then forgotten).
        void Beacon(const DirectX::XMFLOAT3& at, int element);
        // She becomes the element: its burst round her (her feet), about two seconds of it.
        void Become(int element, const DirectX::XMFLOAT3& feet);
        // Each frame: where she is (her middle: they fly there). What reached her in it, by element.
        struct Reached { int Count[Elements]{}; int Total = 0; };
        Reached Update(float dt, const DirectX::XMFLOAT3& her);
        // glowSet: her flair sets the picture's glow itself this frame (NyxaraKit::FlairOn); else they set it while any is out.
        void Draw(Renderer& renderer, const DirectX::XMFLOAT3& eye, const DirectX::XMMATRIX& viewProjection, bool glowSet);
        void Clear();
        int Out() const { return static_cast<int>(mSouls.size()); }   // souls out: on their way to her, and standing
        int Standing() const;                                          // of them, standing and waiting
        int Motes() const { return static_cast<int>(mMotes.size()); }
        int Quads() const { return mQuadsDrawn; }

    private:
        enum class Cell : std::uint8_t
        {   // (the flair's atlas, row by row: art/nyxara/flair/make_flair_textures.py)
            Glow, Streak, SlashRazor, SlashSilk, SlashHeavy, Smoke, Star, Ring, Flame, Shard, Feather, Crack, Burst, Debris, Stain, Wisp,
            Needle, Splat, Swipe, Shock, Smoke2, Flame2, Snowflake, Swirl
        };
        // How a mote is turned: to the eye; drawn out along its flight; standing along its axis and turned about it to
        // the eye; held in the plane of its two axes; flat on the ground.
        enum class Face : std::uint8_t { Eye, Along, Axis, Fixed, Ground };
        struct Mote
        {
            Cell Shape = Cell::Glow; Face Facing = Face::Eye;
            DirectX::XMFLOAT3 Pos{}, Vel{}, AxisX{1, 0, 0}, AxisY{0, 1, 0};
            float Size0 = .1f, Size1 = .1f, Long = 1, LongBySpeed = 0;   // across (m), born and gone; its length: Long times its size, and so many seconds of its flight
            bool LongV = false, Base = false;                            // its texture's long way is down its cell; (Axis) it stands on Pos
            float Roll = 0, Spin = 0;
            float T = 0, Life = .5f;                                     // (T under 0: not yet)
            DirectX::XMFLOAT3 Color0{1, 1, 1}, Color1{1, 1, 1};
            float Alpha = 1, In = .1f, Out = .5f;                        // its most; the shares of its life it comes and goes in
            float Worn0 = 0, Worn1 = 0, Soft = .6f;
            float Fall = 0, Drag = 0, Wander = 0, Flicker = 0, Seed = 0;
            float Swirl = 0; DirectX::XMFLOAT3 Around{};                 // turning round Around (about the up axis), radians a second
        };
        struct Soul
        {
            int Element = 0, Design = 0, Index = 0;
            DirectX::XMFLOAT3 Pos{}, Vel{}, From{}, Hang{}, Start{}, Bow{};
            float T = 0, Rise = .35f, HangFor = .5f, Going = -1, Flight = .8f;   // s: out; rising; hanging; since it set out (-1 not yet); its flight
            float Seed = 0, Side = 1;
            float Shed = 0;                                // what it has to shed (motes owed)
            static constexpr int TrailMost = 28;
            DirectX::XMFLOAT3 Trail[TrailMost]{}; int TrailCount = 0;   // its way a moment back, newest first
            DirectX::XMFLOAT3 Facing{0, 0, 1};             // the way it looks (a bird's head)
            bool Waiting = false; int Key = -1;            // standing (Stand) until she takes it; its key
        };
        struct BeaconAt { DirectX::XMFLOAT3 P{}; int Element = 0; };

        float Random();
        float Random(float a, float b) { return a + (b - a) * Random(); }
        DirectX::XMFLOAT3 RandomWay();
        Mote& Add(Cell shape, Face facing, const DirectX::XMFLOAT3& at);

        void Move(Soul& s, float dt, const DirectX::XMFLOAT3& her);
        void ShedFrom(const Soul& s, float dt);
        void ReachHer(const Soul& s, const DirectX::XMFLOAT3& her);
        void OutOfJar(const DirectX::XMFLOAT3& at, int element, int design, int count);

        // ---- drawing: every piece into one mesh, all of it added light
        void Quad(const DirectX::XMFLOAT3& a, const DirectX::XMFLOAT3& b, const DirectX::XMFLOAT3& c, const DirectX::XMFLOAT3& d, Cell shape, float u0, float u1,
                  const DirectX::XMFLOAT3& colourA, const DirectX::XMFLOAT3& colourB, float alphaA, float alphaB, float worn, float soft);
        void Sprite(const DirectX::XMFLOAT3& at, float size, float stretch, float roll, Cell shape, const DirectX::XMFLOAT3& colour, float alpha, float worn = 0,
                    float soft = .6f);
        void Plane(const DirectX::XMFLOAT3& at, const DirectX::XMFLOAT3& x, const DirectX::XMFLOAT3& y, Cell shape, const DirectX::XMFLOAT3& colour, float alpha,
                   float worn = 0, float soft = .6f);   // (x, y: half its width and half its height, in the world)
        void Standing(const DirectX::XMFLOAT3& foot, const DirectX::XMFLOAT3& axis, float length, float width, Cell shape, const DirectX::XMFLOAT3& colour, float alpha,
                      float worn = 0, float soft = .6f, bool alongU = false);   // (a long cell standing on 'foot' along 'axis', turned to the eye; alongU: its long way is across its cell)
        void Ribbon(const DirectX::XMFLOAT3* points, int count, float headWidth, const DirectX::XMFLOAT3& head, const DirectX::XMFLOAT3& tail, float alpha,
                    float worn, Cell shape = Cell::Glow);
        void DrawSoul(const Soul& s);
        void DrawMotes();

        bool mLoaded = false, mFailed = false;
        int mDesign[Elements]{0, 0, 0};
        Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> mAtlas, mNoise;
        DoorwaysGpuMesh mMesh;
        std::vector<DoorwaysGpuDMeshVertex> mVertices;
        std::vector<std::uint32_t> mIndices;
        DirectX::XMFLOAT3 mEye{};
        int mQuadsDrawn = 0;
        std::vector<Soul> mSouls;
        std::vector<Mote> mMotes;
        std::vector<BeaconAt> mBeacons;   // (this frame's)
        int mKeys = 0;
        int mMade = 0;                 // (souls let out, for their order out of a jar)
        float mTime = 0;
        std::uint32_t mSeed = 0x9E3779B9u;
        bool mScreenSet = false;       // (the picture's glow was set here last frame: taken away when nothing is out)
    };
}
