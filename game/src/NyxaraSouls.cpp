#include "NyxaraSouls.h"

#include "DoorwaysRuntimePathResolver.h"
#include "Renderer.h"

#include <algorithm>
#include <cmath>

using namespace DirectX;

namespace Doorways
{
    namespace
    {
        using V3 = XMFLOAT3;
        constexpr float Pi = 3.14159265f, TwoPi = 6.2831853f;
        constexpr std::size_t MaxMotes = 3000, MaxQuads = 7000;
        constexpr int AtlasCols = 4, AtlasRows = 6;      // the flair's atlas (art/nyxara/flair/make_flair_textures.py)
        constexpr float GlowFrom = 1.35f, GlowKnee = .6f, GlowStrength = .85f;   // (the picture's glow, as her flair has it)
        constexpr V3 Up{0, 1, 0};
        constexpr float TrailStep = .04f;                // m its way is kept at

        inline V3 operator+(const V3& a, const V3& b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
        inline V3 operator-(const V3& a, const V3& b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
        inline V3 operator*(const V3& a, float k) { return {a.x * k, a.y * k, a.z * k}; }
        inline float Dot(const V3& a, const V3& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
        inline V3 Cross(const V3& a, const V3& b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
        inline float Len(const V3& a) { return std::sqrt(Dot(a, a)); }
        inline V3 Norm(const V3& a, const V3& otherwise = {0, 1, 0}) { const float l = Len(a); return l > 1e-6f ? a * (1 / l) : otherwise; }
        inline float Mix(float a, float b, float t) { return a + (b - a) * t; }
        inline V3 Mix(const V3& a, const V3& b, float t) { return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t}; }
        inline float Smooth(float a, float b, float x)
        {
            const float t = std::clamp((x - a) / (std::max)(b - a, 1e-5f), 0.f, 1.f);
            return t * t * (3 - 2 * t);
        }
        inline float F(int i) { return static_cast<float>(i); }
        inline V3 Turn(const V3& v, const V3& axis, float angle)   // (about a unit axis)
        {
            const float c = std::cos(angle), s = std::sin(angle);
            return v * c + Cross(axis, v) * s + axis * (Dot(axis, v) * (1 - c));
        }
        inline V3 Round(float angle, float y = 0) { return {std::cos(angle), y, std::sin(angle)}; }
        inline float Hash(float x) { const float s = std::sin(x * 127.1f + 311.7f) * 43758.5453f; return s - std::floor(s); }

        // Each design's light (linear, as bright as it likes): its deepest, its body, its hottest; and a second colour
        // where it has one (EAGLE FEATHER's gold).
        struct Light { V3 Deep, Main, Core, Other; };
        const Light& LightOf(int element, int design)
        {
            static const Light lights[NyxaraSouls::Elements][NyxaraSouls::Designs] = {
                {   // WIND
                    {{.02f, .32f, .25f}, {.25f, 1.1f, .8f}, {1.25f, 2.05f, 1.75f}, {.6f, 1.6f, 1.2f}},      // ZEPHYR KNOT: jade
                    {{.03f, .14f, .85f}, {.3f, .62f, 1.65f}, {1.55f, 1.9f, 2.25f}, {1.7f, 1.08f, .32f}},    // EAGLE FEATHER: sky blue, gold
                    {{.08f, .3f, .62f}, {.52f, 1.08f, 1.62f}, {1.8f, 2.1f, 2.3f}, {.9f, 1.5f, 1.9f}},       // SKY SERPENT: white and sky
                },
                {   // FIRE
                    {{.62f, .05f, .01f}, {1.65f, .45f, .05f}, {2.2f, 1.5f, .55f}, {1.f, .18f, .02f}},       // EMBER HEART
                    {{.72f, .07f, .01f}, {1.85f, .6f, .07f}, {2.3f, 1.7f, .7f}, {1.4f, .25f, .03f}},        // FIREBIRD
                    {{.5f, .07f, .01f}, {1.75f, .75f, .1f}, {2.4f, 1.9f, .85f}, {1.2f, .35f, .04f}},        // CINDER SWARM
                },
                {   // ICE
                    {{.05f, .18f, .72f}, {.45f, .85f, 1.75f}, {1.6f, 2.f, 2.4f}, {.8f, 1.3f, 2.f}},         // FROST SHARD
                    {{.14f, .38f, .92f}, {.78f, 1.3f, 2.f}, {2.f, 2.2f, 2.5f}, {.6f, 1.f, 1.8f}},           // SNOWFLAKE
                    {{.26f, .07f, .92f}, {.1f, 1.1f, .85f}, {.9f, 2.f, 1.8f}, {.4f, .2f, 1.3f}},            // MOON WISP: teal, violet
                },
            };
            return lights[std::clamp(element, 0, NyxaraSouls::Elements - 1)][std::clamp(design, 0, NyxaraSouls::Designs - 1)];
        }
        inline V3 Shown(const V3& c) { const float m = (std::max)({c.x, c.y, c.z, 1.f}); return c * (1 / m); }   // (as a screen shows it: its hue, at most 1)
    }

    NyxaraSouls::Info NyxaraSouls::Describe(int element, int design)
    {
        static const Info infos[Elements][Designs] = {
            {{L"ZEPHYR KNOT", L"a knot of wind: a swirl turning fast round a pale jade heart, two bands of air wheeling about it"},
             {L"EAGLE FEATHER", L"golden feathers of light wheeling round a sky-blue heart, streaming behind it as it flies (THE HIGHLANDS' blue and gold)"},
             {L"SKY SERPENT", L"a ribbon of wind a metre long behind a bright head: it loops as it waits and weaves as it comes"}},
            {{L"EMBER HEART", L"a heart of fire that beats twice and rests, tongues of flame standing up off it, embers going up"},
             {L"FIREBIRD", L"a little bird of fire: two wings of flame beating, a tail of flame behind it, sparks shaken off"},
             {L"CINDER SWARM", L"nine sparks wheeling round one another like fireflies, closing into one as they reach her"}},
            {{L"FROST SHARD", L"ice crystals turning round a cold heart, glints going off their points, snow falling from it"},
             {L"SNOWFLAKE", L"a star of ice turning, a ring of frost breathing round it, glitter left behind it"},
             {L"MOON WISP", L"a pale ghost of moonlight: a long torn veil behind a cold heart, mist rising off it (MOONLIT's teal and violet)"}},
        };
        return infos[std::clamp(element, 0, Elements - 1)][std::clamp(design, 0, Designs - 1)];
    }
    const wchar_t* NyxaraSouls::ElementName(int element)
    {
        static const wchar_t* const names[Elements] = {L"WIND", L"FIRE", L"ICE"};
        return names[std::clamp(element, 0, Elements - 1)];
    }
    const wchar_t* NyxaraSouls::BecomesName(int element)
    {
        static const wchar_t* const names[Elements] = {L"THE HIGHLANDS", L"AMIRANI'S FIRE", L"MOONLIT"};
        return names[std::clamp(element, 0, Elements - 1)];
    }
    void NyxaraSouls::Colours(int element, int design, float out[3][3])
    {
        const Light& l = LightOf(element, design);
        const V3 c[3]{Shown(l.Deep), Shown(l.Main), Shown(l.Core)};
        for (int i = 0; i < 3; ++i) { out[i][0] = c[i].x; out[i][1] = c[i].y; out[i][2] = c[i].z; }
    }

    bool NyxaraSouls::Load(Renderer& renderer, std::string& error)
    {
        if (mLoaded) return true;
        if (mFailed) return false;
        const auto root = ResolveDoorwaysRuntimePath("assets/Compiled/Effects/Nyxara/Flair");
        const auto load = [&](const char* name, Microsoft::WRL::ComPtr<ID3D11ShaderResourceView>& texture)
        {
            DoorwaysTextureLoadDesc desc;
            desc.Path = root / name;
            desc.Semantic = DoorwaysMaterialTextureSemantic::BaseColor;
            desc.GenerateMips = true;
            DoorwaysTextureLoadResult result;
            if (!renderer.LoadDoorwaysTexture(desc, result, &error)) return false;
            texture = result.SRV;
            return true;
        };
        if (!load("FlairAtlas.png", mAtlas) || !load("FlairNoise.png", mNoise) ||
            !renderer.CreateDoorwaysDynamicGpuMesh(static_cast<unsigned int>(MaxQuads * 4), static_cast<unsigned int>(MaxQuads * 6), mMesh, &error))
        {
            mFailed = true;
            return false;
        }
        mVertices.reserve(MaxQuads * 4); mIndices.reserve(MaxQuads * 6);
        mLoaded = true;
        return true;
    }

    void NyxaraSouls::Choose(int element, int design) { mDesign[std::clamp(element, 0, Elements - 1)] = std::clamp(design, 0, Designs - 1); }
    int NyxaraSouls::Chosen(int element) const { return mDesign[std::clamp(element, 0, Elements - 1)]; }
    void NyxaraSouls::Clear() { mSouls.clear(); mMotes.clear(); mBeacons.clear(); }

    // ---------------------------------------------------------------- standing, waiting for her (the game's)
    int NyxaraSouls::Stand(const V3& at, int element)
    {
        element = std::clamp(element, 0, Elements - 1);
        Soul s;
        s.Element = element; s.Design = mDesign[element]; s.Index = mMade++;
        s.Seed = Random(); s.Side = Random() < .5f ? -1.f : 1.f;
        s.From = s.Pos = s.Start = s.Hang = at;   // (it grows out of a flash where it hangs, with a little lift)
        s.Rise = .35f; s.HangFor = 0; s.T = 0;
        s.Facing = Norm(V3{std::cos(s.Seed * TwoPi), 0, std::sin(s.Seed * TwoPi)});
        s.Waiting = true; s.Key = mKeys++;
        mSouls.push_back(s);
        return s.Key;
    }

    void NyxaraSouls::Take(int key)
    {
        for (Soul& s : mSouls)
            if (s.Waiting && s.Key == key) { s.Waiting = false; s.HangFor = (std::max)(0.f, s.T - s.Rise); return; }   // (it sets out at once)
    }

    void NyxaraSouls::Unstand(int key)
    {
        mSouls.erase(std::remove_if(mSouls.begin(), mSouls.end(), [key](const Soul& s) { return s.Waiting && s.Key == key; }), mSouls.end());
    }

    void NyxaraSouls::Restyle(int element)
    {
        element = std::clamp(element, 0, Elements - 1);
        for (Soul& s : mSouls)
            if (s.Waiting && (s.Element != element || s.Design != mDesign[element])) { s.Element = element; s.Design = mDesign[element]; s.TrailCount = 0; s.T = 0; }
    }

    void NyxaraSouls::ClearGoing()
    {
        mSouls.erase(std::remove_if(mSouls.begin(), mSouls.end(), [](const Soul& s) { return !s.Waiting; }), mSouls.end());
    }

    void NyxaraSouls::Beacon(const V3& at, int element) { mBeacons.push_back({at, std::clamp(element, 0, Elements - 1)}); }

    int NyxaraSouls::Standing() const
    {
        return static_cast<int>(std::count_if(mSouls.begin(), mSouls.end(), [](const Soul& s) { return s.Waiting; }));
    }

    float NyxaraSouls::Random()
    {
        mSeed ^= mSeed << 13; mSeed ^= mSeed >> 17; mSeed ^= mSeed << 5;
        return static_cast<float>(mSeed & 0xFFFFFF) / 16777216.f;
    }
    V3 NyxaraSouls::RandomWay()
    {
        const float z = Random(-1, 1), a = Random(0, TwoPi), r = std::sqrt((std::max)(0.f, 1 - z * z));
        return {r * std::cos(a), z, r * std::sin(a)};
    }
    NyxaraSouls::Mote& NyxaraSouls::Add(Cell shape, Face facing, const V3& at)
    {
        if (mMotes.size() >= MaxMotes) mMotes.erase(mMotes.begin());   // (the oldest goes)
        Mote m; m.Shape = shape; m.Facing = facing; m.Pos = at; m.Seed = Random();
        mMotes.push_back(m);
        return mMotes.back();
    }

    // ---------------------------------------------------------------- out of a jar
    void NyxaraSouls::Release(const V3& at, int count, int element)
    {
        if (count <= 0) return;
        element = std::clamp(element, 0, Elements - 1);
        const int design = mDesign[element];
        OutOfJar(at, element, design, count);
        const float turn = Random(0, TwoPi);
        for (int i = 0; i < count; ++i)
        {
            Soul s;
            s.Element = element; s.Design = design; s.Index = mMade++;
            s.Seed = Random(); s.Side = Random() < .5f ? -1.f : 1.f;
            s.From = s.Pos = s.Start = at;
            const float a = turn + TwoPi * (F(i) + Random(-.25f, .25f)) / F(count), r = Random(.35f, .75f);
            s.Hang = at + V3{std::cos(a) * r, Random(1.f, 1.55f), std::sin(a) * r};
            s.Rise = Random(.3f, .42f);
            s.HangFor = .22f + .14f * F(i) + Random(0, .1f);   // (they go to her one after another)
            s.T = -.05f * F(i);                                 // (and come out one after another, quickly)
            s.Facing = Norm(V3{std::cos(a), 0, std::sin(a)});
            mSouls.push_back(s);
        }
    }

    void NyxaraSouls::OutOfJar(const V3& at, int element, int design, int count)
    {
        const Light& l = LightOf(element, design);
        const V3 ground{at.x, at.y - .42f, at.z};
        {   // a flash where it broke, and a ring over the ground
            Mote& f = Add(Cell::Glow, Face::Eye, at); f.Size0 = .6f; f.Size1 = 1.5f; f.Life = .3f; f.Color0 = l.Core; f.Color1 = l.Main; f.Alpha = .85f; f.In = .05f; f.Out = .85f;
            Mote& r = Add(Cell::Shock, Face::Ground, ground + Up * .04f); r.Size0 = .4f; r.Size1 = 2.6f; r.Life = .5f; r.Color0 = l.Main; r.Color1 = l.Deep; r.Alpha = .55f;
            r.In = .05f; r.Out = .8f; r.Worn1 = .5f; r.Roll = Random(0, TwoPi);
        }
        const int n = 6 + 3 * count;
        if (element == Wind)
        {   // the wind out of it, turning up
            for (int i = 0; i < n; ++i)
            {
                const float a = Random(0, TwoPi);
                Mote& m = Add(Cell::Streak, Face::Along, at + Round(a) * Random(.1f, .35f));
                m.Vel = Round(a + Pi * .5f) * Random(2.f, 3.5f) + Up * Random(1.5f, 3.f); m.Swirl = Random(4.f, 7.f); m.Around = at;
                m.Size0 = .035f; m.Size1 = .02f; m.Long = 2; m.LongBySpeed = .07f; m.Drag = 2.2f; m.Life = Random(.45f, .7f);
                m.Color0 = l.Core; m.Color1 = l.Main; m.Alpha = .8f; m.In = .05f; m.Out = .6f;
            }
            for (int i = 0; i < 2; ++i)
            {
                Mote& m = Add(Cell::Swirl, Face::Eye, at + Up * (.2f + .3f * F(i)));
                m.Size0 = .35f; m.Size1 = 1.3f; m.Spin = i ? -9.f : 8.f; m.Roll = Random(0, TwoPi); m.Life = .55f; m.Color0 = l.Main; m.Color1 = l.Deep;
                m.Alpha = .55f; m.In = .08f; m.Out = .75f; m.Worn1 = .4f;
            }
        }
        else if (element == Fire)
        {   // embers and tongues of flame out of its mouth
            for (int i = 0; i < n + 6; ++i)
            {
                Mote& m = Add(Cell::Glow, Face::Eye, at + RandomWay() * .15f);
                m.Vel = Norm(RandomWay() + Up * 1.4f) * Random(2.f, 5.f); m.Fall = 3.f; m.Drag = 1.6f;
                m.Size0 = Random(.04f, .08f); m.Size1 = .01f; m.Life = Random(.5f, .9f); m.Color0 = l.Core; m.Color1 = l.Deep; m.Flicker = .5f; m.In = .02f; m.Out = .7f;
            }
            for (int i = 0; i < 3; ++i)
            {
                Mote& m = Add(i == 1 ? Cell::Flame2 : Cell::Flame, Face::Axis, at + Round(Random(0, TwoPi)) * .12f);
                m.AxisY = Norm(Up + RandomWay() * .25f); m.Base = true; m.LongV = true;
                m.Size0 = .18f; m.Size1 = .32f; m.Long = 2.6f; m.Life = Random(.3f, .42f); m.Color0 = l.Core; m.Color1 = l.Main; m.Alpha = .9f; m.In = .08f; m.Out = .6f;
                m.Worn1 = .5f;
            }
        }
        else
        {   // glitter, and splinters of ice out of it, and a breath of frost
            for (int i = 0; i < n + 4; ++i)
            {
                Mote& m = Add(Cell::Star, Face::Eye, at + RandomWay() * .2f);
                m.Vel = Norm(RandomWay() + Up * .8f) * Random(1.2f, 3.2f); m.Fall = 1.2f; m.Drag = 1.8f; m.Roll = Random(0, TwoPi);
                m.Size0 = Random(.1f, .18f); m.Size1 = .04f; m.Life = Random(.55f, .95f); m.Color0 = l.Core; m.Color1 = l.Main; m.Flicker = .7f; m.In = .03f; m.Out = .6f;
            }
            for (int i = 0; i < 6; ++i)
            {
                const V3 way = Norm(RandomWay() + Up * .5f);
                Mote& m = Add(Cell::Needle, Face::Along, at + way * .1f);
                m.Vel = way * Random(3.f, 5.f); m.Drag = 4.f; m.Size0 = .045f; m.Size1 = .02f; m.Long = 5; m.LongBySpeed = .03f; m.Life = .35f;
                m.Color0 = l.Core; m.Color1 = l.Main; m.In = .02f; m.Out = .6f;
            }
            Mote& m = Add(Cell::Smoke, Face::Eye, at); m.Size0 = .4f; m.Size1 = 1.4f; m.Life = .8f; m.Color0 = l.Main; m.Color1 = l.Deep; m.Alpha = .22f;
            m.Vel = Up * .5f; m.Worn0 = .1f; m.Worn1 = .7f; m.Roll = Random(0, TwoPi); m.Spin = .6f;
        }
    }

    // ---------------------------------------------------------------- her becoming the element
    void NyxaraSouls::Become(int element, const V3& feet)
    {
        element = std::clamp(element, 0, Elements - 1);
        const Light& l = LightOf(element, mDesign[element]);
        const V3 middle = feet + Up * 1.1f, ground = feet + Up * .05f;
        {
            Mote& f = Add(Cell::Glow, Face::Eye, middle); f.Size0 = 1.2f; f.Size1 = 4.5f; f.Life = .7f; f.Color0 = l.Core; f.Color1 = l.Main; f.Alpha = .9f; f.In = .04f; f.Out = .85f;
            for (int k = 0; k < 2; ++k)
            {
                Mote& r = Add(Cell::Shock, Face::Ground, ground); r.T = -.14f * F(k); r.Size0 = .6f; r.Size1 = k ? 4.6f : 7.5f; r.Life = k ? .75f : 1.f;
                r.Color0 = l.Core; r.Color1 = l.Main; r.Alpha = .75f; r.In = .04f; r.Out = .8f; r.Worn1 = .55f; r.Roll = Random(0, TwoPi);
            }
            Mote& g = Add(Cell::Ring, Face::Eye, middle); g.Size0 = .8f; g.Size1 = 5.f; g.Life = .55f; g.Color0 = l.Core; g.Color1 = l.Main; g.Alpha = .8f; g.In = .03f; g.Out = .8f;
        }
        if (element == Wind)
        {   // a whirlwind up round her, feathers thrown out of it, a swirl over the ground under her
            for (int i = 0; i < 70; ++i)
            {
                const float a = Random(0, TwoPi), r = Random(.5f, 1.4f);
                Mote& m = Add(Cell::Streak, Face::Along, feet + Round(a) * r + Up * Random(0, 1.2f));
                m.Vel = Round(a + Pi * .5f) * Random(4.f, 7.f) + Up * Random(2.5f, 5.5f); m.Swirl = Random(3.f, 5.f); m.Around = feet; m.Drag = .9f;
                m.Size0 = .055f; m.Size1 = .02f; m.Long = 3; m.LongBySpeed = .06f; m.T = -Random(0, .35f); m.Life = Random(.8f, 1.3f);
                m.Color0 = i % 3 ? l.Main : l.Core; m.Color1 = l.Deep; m.Alpha = .85f; m.In = .06f; m.Out = .55f;
            }
            for (int i = 0; i < 16; ++i)
            {
                Mote& m = Add(Cell::Feather, Face::Fixed, middle + RandomWay() * .3f);
                m.AxisX = Norm(RandomWay()); m.AxisY = Norm(Cross(m.AxisX, RandomWay()), {0, 1, 0}); m.LongV = true; m.Long = .45f;
                m.Vel = Norm(RandomWay() + Up * .6f) * Random(2.5f, 5.f); m.Drag = 2.f; m.Fall = .9f; m.Wander = 2.5f; m.Spin = Random(-4.f, 4.f);
                m.Size0 = m.Size1 = Random(.14f, .22f); m.Life = Random(1.4f, 2.f); m.Color0 = mDesign[Wind] == 1 ? l.Other : l.Core; m.Color1 = l.Main;
                m.In = .04f; m.Out = .4f;
            }
            Mote& s = Add(Cell::Swirl, Face::Ground, ground); s.Size0 = 1.5f; s.Size1 = 6.f; s.Spin = 3.2f; s.Life = 1.35f; s.Color0 = l.Core; s.Color1 = l.Main;
            s.Alpha = .7f; s.In = .06f; s.Out = .7f; s.Worn1 = .45f;
        }
        else if (element == Fire)
        {   // a ring of fire standing up round her, a column of it, embers thrown high
            for (int i = 0; i < 26; ++i)
            {
                const float a = TwoPi * F(i) / 26.f + Random(-.08f, .08f);
                Mote& m = Add(i % 2 ? Cell::Flame2 : Cell::Flame, Face::Axis, feet + Round(a) * Random(1.3f, 1.55f));
                m.AxisY = Norm(Up + Round(a) * .18f); m.Base = true; m.LongV = true; m.T = -F(i % 5) * .03f;
                m.Size0 = .2f; m.Size1 = Random(.45f, .6f); m.Long = 3.f; m.Life = Random(.8f, 1.1f); m.Color0 = l.Core; m.Color1 = l.Main; m.Alpha = .95f;
                m.In = .1f; m.Out = .5f; m.Worn0 = .05f; m.Worn1 = .6f; m.Flicker = .25f;
            }
            Mote& c = Add(Cell::Flame2, Face::Axis, feet); c.AxisY = Up; c.Base = true; c.LongV = true; c.Size0 = .5f; c.Size1 = 1.1f; c.Long = 3.4f; c.Life = .75f;
            c.Color0 = l.Core; c.Color1 = l.Main; c.Alpha = .85f; c.In = .1f; c.Out = .6f; c.Worn1 = .65f;
            for (int i = 0; i < 90; ++i)
            {
                Mote& m = Add(Cell::Glow, Face::Eye, middle + RandomWay() * .4f);
                m.Vel = Norm(RandomWay() + Up * 1.6f) * Random(3.f, 9.f); m.Fall = 4.f; m.Drag = 1.2f; m.Swirl = Random(-2.f, 2.f); m.Around = feet;
                m.Size0 = Random(.05f, .1f); m.Size1 = .015f; m.Life = Random(.8f, 1.5f); m.Color0 = l.Core; m.Color1 = l.Deep; m.Flicker = .45f; m.In = .02f; m.Out = .6f;
            }
        }
        else
        {   // spikes of ice out of the ground round her, a great flake over it, glitter falling
            for (int i = 0; i < 18; ++i)
            {
                const float a = TwoPi * F(i) / 18.f + Random(-.1f, .1f);
                Mote& m = Add(Cell::Shard, Face::Axis, feet + Round(a) * Random(1.2f, 1.75f) - Up * .1f);
                m.AxisY = Norm(Up + Round(a) * Random(.35f, .6f)); m.Base = true; m.LongV = true; m.T = -F(i % 6) * .025f;
                m.Size0 = .12f; m.Size1 = Random(.3f, .42f); m.Long = 3.6f; m.Life = Random(1.4f, 1.8f); m.Color0 = l.Core; m.Color1 = l.Main; m.Alpha = .95f;
                m.In = .05f; m.Out = .35f;
            }
            Mote& s = Add(Cell::Snowflake, Face::Ground, ground); s.Size0 = 1.2f; s.Size1 = 5.6f; s.Spin = .9f; s.Life = 1.5f; s.Color0 = l.Core; s.Color1 = l.Main;
            s.Alpha = .8f; s.In = .05f; s.Out = .6f; s.Worn1 = .3f;
            for (int i = 0; i < 70; ++i)
            {
                Mote& m = Add(Cell::Star, Face::Eye, middle + RandomWay() * .6f);
                m.Vel = Norm(RandomWay() + Up * .9f) * Random(1.5f, 5.f); m.Fall = 1.4f; m.Drag = 1.4f; m.Roll = Random(0, TwoPi);
                m.Size0 = Random(.12f, .22f); m.Size1 = .04f; m.Life = Random(1.f, 1.7f); m.Color0 = l.Core; m.Color1 = l.Main; m.Flicker = .7f; m.In = .03f; m.Out = .5f;
            }
            Mote& m = Add(Cell::Smoke, Face::Eye, middle - Up * .7f); m.Size0 = 1.2f; m.Size1 = 4.f; m.Life = 1.3f; m.Color0 = l.Main; m.Color1 = l.Deep; m.Alpha = .2f;
            m.Worn0 = .1f; m.Worn1 = .75f; m.Roll = Random(0, TwoPi); m.Spin = .3f;
        }
    }

    // ---------------------------------------------------------------- on their way
    NyxaraSouls::Reached NyxaraSouls::Update(float dt, const V3& her)
    {
        Reached reached;
        dt = std::clamp(dt, 0.f, .1f);
        mTime += dt;
        for (Soul& s : mSouls)
        {
            Move(s, dt, her);
            if (s.T >= 0) ShedFrom(s, dt);
        }
        for (const Soul& s : mSouls)
            if (s.Going >= s.Flight)
            {
                ReachHer(s, her);
                ++reached.Count[s.Element]; ++reached.Total;
            }
        mSouls.erase(std::remove_if(mSouls.begin(), mSouls.end(), [](const Soul& s) { return s.Going >= s.Flight; }), mSouls.end());

        for (Mote& m : mMotes)
        {
            m.T += dt;
            if (m.T < 0) continue;
            m.Vel.y -= m.Fall * dt;
            if (m.Drag > 0) m.Vel = m.Vel * std::exp(-m.Drag * dt);
            if (m.Wander > 0)
            {
                const float w = m.Seed * 40 + m.T * 3;
                m.Vel = m.Vel + V3{std::sin(w * 1.3f), std::sin(w * .7f + 2) * .4f, std::cos(w * 1.1f)} * (m.Wander * dt);
            }
            if (m.Swirl != 0)
            {   // turning round its middle, about the up axis
                const V3 off = m.Pos - m.Around;
                const float a = m.Swirl * dt, c = std::cos(a), sn = std::sin(a);
                m.Pos = m.Around + V3{off.x * c - off.z * sn, off.y, off.x * sn + off.z * c};
            }
            m.Pos = m.Pos + m.Vel * dt;
            m.Roll += m.Spin * dt;
        }
        mMotes.erase(std::remove_if(mMotes.begin(), mMotes.end(), [](const Mote& m) { return m.T >= m.Life; }), mMotes.end());
        return reached;
    }

    void NyxaraSouls::Move(Soul& s, float dt, const V3& her)
    {
        const V3 was = s.Pos;
        s.T += dt;
        if (s.T < 0) { s.Pos = s.From; s.Vel = {}; return; }
        const float seed = s.Seed * 6.2831853f;
        if (s.Going < 0 && (s.Waiting || s.T < s.Rise + s.HangFor))
        {
            if (s.T < s.Rise)
            {   // up out of the jar, slowing as it comes to where it hangs (a little over it first)
                const float k = s.T / s.Rise, e = 1 - (1 - k) * (1 - k) * (1 - k);
                s.Pos = Mix(s.From, s.Hang, e) + Up * (std::sin(Pi * k) * .22f);
            }
            else
            {   // hanging over it, each in its own way
                const float h = s.T - s.Rise;
                V3 bob{std::cos(h * 2.1f + seed) * .05f, std::sin(h * 3.1f + seed * 1.3f) * .07f, std::sin(h * 1.7f + seed * .7f) * .05f};
                if (s.Element == Wind && s.Design == 2)        // SKY SERPENT: loops, so its ribbon shows its shape
                    bob = Turn(V3{std::cos(h * 6.f + seed) * .32f, std::sin(h * 12.f + seed) * .12f, std::sin(h * 6.f + seed) * .32f}, Up, seed);
                else if (s.Element == Ice && s.Design == 2)    // MOON WISP: drifts round, slowly
                    bob = V3{std::cos(h * 2.4f + seed) * .2f, std::sin(h * 1.6f + seed) * .1f, std::sin(h * 2.4f + seed) * .2f};
                else if (s.Element == Fire && s.Design == 1)   // FIREBIRD: hovers, rising and dipping with its beats
                    bob.y += std::sin(h * TwoPi * 3.2f + seed) * .05f;
                s.Pos = s.Hang + bob;
            }
            // (looking toward her as it waits)
            const V3 toHer = Norm(her - s.Pos, s.Facing);
            s.Facing = Norm(Mix(s.Facing, toHer, (std::min)(1.f, dt * 4)), toHer);
        }
        else
        {
            if (s.Going < 0)
            {   // it sets out: a bow up and to one side of the line to her, longer for farther
                s.Going = 0; s.Start = s.Pos;
                const V3 to = her - s.Pos;
                const float dist = Len(to);
                s.Flight = std::clamp(.42f + dist / 15.f, .5f, 1.25f);
                const V3 side = Norm(Cross(Up, Norm(to, {0, 0, 1})), {1, 0, 0});
                s.Bow = Up * (.5f + .18f * std::sqrt(dist)) + side * (s.Side * Random(.5f, 1.2f) * std::clamp(dist * .22f, .4f, 2.4f));
            }
            s.Going += dt;
            const float k = std::clamp(s.Going / s.Flight, 0.f, 1.f), u = k * k * (2 - k);   // (slow away, fast in)
            const V3 bend = s.Start + s.Bow + (her - s.Start) * .35f;
            const float a = 1 - u;
            V3 at = s.Start * (a * a) + bend * (2 * a * u) + her * (u * u);
            const V3 dir = Norm(her - s.Start, {0, 0, 1}), side = Norm(Cross(Up, dir), {1, 0, 0});
            if (s.Element == Wind && s.Design == 2) at = at + side * (std::sin(s.Going * 15.f + seed) * .28f * (1 - u));   // (the serpent weaves)
            if (s.Element == Ice && s.Design == 2) at = at + Up * (std::sin(u * TwoPi) * .22f * (1 - u));                // (the wisp floats)
            s.Pos = at;
            if (Len(s.Pos - was) > 1e-4f) s.Facing = Norm(Mix(s.Facing, Norm(s.Pos - was), (std::min)(1.f, dt * 14)), s.Facing);
        }
        s.Vel = (s.Pos - was) * (1 / (std::max)(dt, 1e-4f));
        if (s.TrailCount == 0 || Len(s.Pos - s.Trail[0]) >= TrailStep)
        {
            for (int i = (std::min)(s.TrailCount, Soul::TrailMost - 1); i > 0; --i) s.Trail[i] = s.Trail[i - 1];
            s.Trail[0] = s.Pos;
            s.TrailCount = (std::min)(s.TrailCount + 1, Soul::TrailMost);
        }
    }

    // What a soul sheds as it goes (the more, the faster it goes).
    void NyxaraSouls::ShedFrom(const Soul& s, float dt)
    {
        const Light& l = LightOf(s.Element, s.Design);
        const float speed = Len(s.Vel), more = 1 + Smooth(1.f, 8.f, speed) * 1.5f;
        const auto owed = [&](float perSecond) { const float want = perSecond * more * dt; int n = static_cast<int>(want); if (Random() < want - F(n)) ++n; return n; };
        const V3 back = Norm(s.Vel * -1.f, Up * -1.f);
        switch (s.Element * Designs + s.Design)
        {
        case 0:   // ZEPHYR KNOT: fine streaks off it, now and then a breath of wind
            for (int i = owed(24); i > 0; --i)
            {
                Mote& m = Add(Cell::Streak, Face::Along, s.Pos + RandomWay() * .12f);
                m.Vel = s.Vel * .25f + RandomWay() * .6f + Round(Random(0, TwoPi)) * .8f; m.Drag = 2.5f; m.Swirl = 3.f; m.Around = s.Pos;
                m.Size0 = .022f; m.Size1 = .01f; m.Long = 2; m.LongBySpeed = .09f; m.Life = Random(.3f, .45f); m.Color0 = l.Core; m.Color1 = l.Main; m.Alpha = .75f; m.In = .05f;
            }
            for (int i = owed(3.5f); i > 0; --i)
            {
                Mote& m = Add(Cell::Wisp, Face::Eye, s.Pos + RandomWay() * .1f);
                m.Vel = back * .4f; m.Size0 = .2f; m.Size1 = .4f; m.Roll = Random(0, TwoPi); m.Spin = Random(-2.f, 2.f); m.Life = .6f; m.Color0 = l.Main; m.Color1 = l.Deep;
                m.Alpha = .3f; m.Worn1 = .5f;
            }
            break;
        case 1:   // EAGLE FEATHER: golden sparks, and a feather falling away now and then
            for (int i = owed(14); i > 0; --i)
            {
                Mote& m = Add(Cell::Glow, Face::Eye, s.Pos + RandomWay() * .15f);
                m.Vel = back * Random(.3f, 1.f) + RandomWay() * .3f; m.Fall = -.3f; m.Drag = 1.5f; m.Size0 = Random(.03f, .05f); m.Size1 = .01f; m.Life = Random(.4f, .6f);
                m.Color0 = l.Other; m.Color1 = l.Main; m.Flicker = .4f; m.In = .05f;
            }
            for (int i = owed(1.4f); i > 0; --i)
            {
                Mote& m = Add(Cell::Feather, Face::Fixed, s.Pos + RandomWay() * .12f);
                m.AxisX = Norm(RandomWay()); m.AxisY = Norm(Cross(m.AxisX, RandomWay()), {0, 1, 0}); m.LongV = true; m.Long = .45f;
                m.Vel = back * .6f; m.Fall = .5f; m.Drag = 2.f; m.Wander = 1.6f; m.Spin = Random(-3.f, 3.f);
                m.Size0 = m.Size1 = .13f; m.Life = 1.3f; m.Color0 = l.Other; m.Color1 = l.Main; m.In = .1f; m.Out = .5f;
            }
            break;
        case 2:   // SKY SERPENT: wind torn off its tail
            if (s.TrailCount > 4)
                for (int i = owed(16); i > 0; --i)
                {
                    const V3 tail = s.Trail[(std::min)(s.TrailCount - 1, 24)];
                    Mote& m = Add(Cell::Streak, Face::Along, tail + RandomWay() * .06f);
                    m.Vel = Norm(tail - s.Trail[(std::min)(s.TrailCount - 1, 24) - 2], back) * Random(.5f, 1.5f) + RandomWay() * .3f; m.Drag = 2.f;
                    m.Size0 = .02f; m.Size1 = .008f; m.Long = 3; m.Life = Random(.25f, .4f); m.Color0 = l.Main; m.Color1 = l.Deep; m.Alpha = .7f;
                }
            break;
        case 3:   // EMBER HEART: embers going up, turning round it
            for (int i = owed(22); i > 0; --i)
            {
                Mote& m = Add(i % 3 ? Cell::Glow : Cell::Star, Face::Eye, s.Pos + RandomWay() * .12f);
                m.Vel = Up * Random(.6f, 1.4f) + back * .4f + RandomWay() * .25f; m.Fall = -.8f; m.Drag = 1.2f; m.Swirl = Random(-3.f, 3.f); m.Around = s.Pos;
                m.Size0 = Random(.03f, .055f); m.Size1 = .008f; m.Life = Random(.6f, 1.f); m.Color0 = l.Core; m.Color1 = l.Other; m.Flicker = .45f; m.In = .05f;
                m.Roll = Random(0, TwoPi);
            }
            break;
        case 4:   // FIREBIRD: sparks shaken off its tail
            for (int i = owed(26); i > 0; --i)
            {
                Mote& m = Add(Cell::Streak, Face::Along, s.Pos - s.Facing * .2f + RandomWay() * .08f);
                m.Vel = s.Facing * -Random(1.f, 2.5f) + RandomWay() * 1.2f + Up * .6f; m.Fall = 3.5f; m.Drag = 1.f;
                m.Size0 = .025f; m.Size1 = .01f; m.Long = 1.5f; m.LongBySpeed = .05f; m.Life = Random(.3f, .5f); m.Color0 = l.Core; m.Color1 = l.Other; m.In = .03f;
            }
            break;
        case 5:   // CINDER SWARM: sparks falling out of it
            for (int i = owed(16); i > 0; --i)
            {
                Mote& m = Add(Cell::Glow, Face::Eye, s.Pos + RandomWay() * .25f);
                m.Vel = RandomWay() * .6f + back * .3f; m.Fall = 3.f; m.Drag = .8f; m.Size0 = Random(.025f, .04f); m.Size1 = .008f; m.Life = Random(.4f, .6f);
                m.Color0 = l.Core; m.Color1 = l.Main; m.Flicker = .6f; m.In = .02f;
            }
            break;
        case 6:   // FROST SHARD: snow falling from it
            for (int i = owed(15); i > 0; --i)
            {
                Mote& m = Add(Cell::Glow, Face::Eye, s.Pos + RandomWay() * .15f);
                m.Vel = back * .3f + V3{0, -.2f, 0}; m.Fall = .35f; m.Drag = 1.f; m.Wander = 1.2f; m.Size0 = Random(.025f, .04f); m.Size1 = .02f; m.Life = Random(.9f, 1.3f);
                m.Color0 = l.Core; m.Color1 = l.Main; m.In = .1f; m.Out = .4f;
            }
            break;
        case 7:   // SNOWFLAKE: glitter behind it
            for (int i = owed(22); i > 0; --i)
            {
                Mote& m = Add(Cell::Star, Face::Eye, s.Pos + RandomWay() * .18f);
                m.Vel = back * .25f + V3{0, -.15f, 0}; m.Fall = .3f; m.Drag = 1.5f; m.Roll = Random(0, TwoPi); m.Size0 = Random(.06f, .11f); m.Size1 = .02f;
                m.Life = Random(.5f, .8f); m.Color0 = l.Core; m.Color1 = l.Main; m.Flicker = .75f; m.In = .05f;
            }
            break;
        default:  // MOON WISP: mist rising off it, and a glint now and then
            for (int i = owed(9); i > 0; --i)
            {
                Mote& m = Add(Cell::Smoke, Face::Eye, s.Pos + RandomWay() * .1f);
                m.Vel = Up * .35f + back * .3f; m.Drag = .8f; m.Size0 = .16f; m.Size1 = .5f; m.Roll = Random(0, TwoPi); m.Spin = Random(-1.f, 1.f); m.Life = Random(.8f, 1.1f);
                m.Color0 = l.Main; m.Color1 = l.Deep; m.Alpha = .2f; m.Worn0 = .15f; m.Worn1 = .7f; m.In = .15f;
            }
            for (int i = owed(3.f); i > 0; --i)
            {
                Mote& m = Add(Cell::Star, Face::Eye, s.Pos + RandomWay() * .2f);
                m.Size0 = .12f; m.Size1 = .03f; m.Life = .4f; m.Color0 = l.Core; m.Color1 = l.Main; m.Roll = Random(0, TwoPi); m.Flicker = .5f;
            }
            break;
        }
    }

    // A soul reaches her: a flash on her, a ring going out, its element round her a moment, and something of its own.
    void NyxaraSouls::ReachHer(const Soul& s, const V3& her)
    {
        const Light& l = LightOf(s.Element, s.Design);
        {
            Mote& f = Add(Cell::Glow, Face::Eye, her); f.Size0 = .45f; f.Size1 = 1.15f; f.Life = .3f; f.Color0 = l.Core; f.Color1 = l.Main; f.In = .04f; f.Out = .9f;
            Mote& r = Add(Cell::Ring, Face::Eye, her); r.Size0 = .3f; r.Size1 = 1.7f; r.Life = .42f; r.Color0 = l.Core; r.Color1 = l.Main; r.Alpha = .8f; r.In = .02f; r.Out = .8f;
        }
        if (s.Element == Wind)
            for (int i = 0; i < 9; ++i)
            {   // streaks of wind going up round her
                const float a = Random(0, TwoPi);
                Mote& m = Add(Cell::Streak, Face::Along, her + Round(a) * .45f + Up * Random(-.7f, .1f));
                m.Vel = Round(a + Pi * .5f) * 3.f + Up * 2.2f; m.Swirl = 5.f; m.Around = her; m.Drag = 1.5f;
                m.Size0 = .035f; m.Size1 = .015f; m.Long = 3; m.LongBySpeed = .05f; m.Life = Random(.4f, .55f); m.Color0 = l.Core; m.Color1 = l.Main; m.In = .05f; m.Out = .6f;
            }
        else if (s.Element == Fire)
            for (int i = 0; i < 12; ++i)
            {   // embers out of her, going up
                Mote& m = Add(Cell::Glow, Face::Eye, her + RandomWay() * .2f);
                m.Vel = Norm(RandomWay() + Up) * Random(1.5f, 3.f); m.Fall = -.6f; m.Drag = 2.f; m.Size0 = Random(.04f, .07f); m.Size1 = .01f; m.Life = Random(.5f, .8f);
                m.Color0 = l.Core; m.Color1 = l.Deep; m.Flicker = .5f; m.In = .03f;
            }
        else
            for (int i = 0; i < 12; ++i)
            {   // glitter round her, falling
                Mote& m = Add(Cell::Star, Face::Eye, her + RandomWay() * .3f);
                m.Vel = RandomWay() * 1.4f; m.Fall = 1.2f; m.Drag = 1.6f; m.Roll = Random(0, TwoPi); m.Size0 = Random(.1f, .16f); m.Size1 = .03f; m.Life = Random(.5f, .8f);
                m.Color0 = l.Core; m.Color1 = l.Main; m.Flicker = .7f; m.In = .03f;
            }
        switch (s.Element * Designs + s.Design)
        {
        case 1:   // its feathers thrown off
            for (int i = 0; i < 4; ++i)
            {
                Mote& m = Add(Cell::Feather, Face::Fixed, her + RandomWay() * .2f);
                m.AxisX = Norm(RandomWay()); m.AxisY = Norm(Cross(m.AxisX, RandomWay()), {0, 1, 0}); m.LongV = true; m.Long = .45f;
                m.Vel = Norm(RandomWay() + Up * .5f) * 2.5f; m.Fall = .8f; m.Drag = 2.f; m.Wander = 2.f; m.Spin = Random(-4.f, 4.f);
                m.Size0 = m.Size1 = .14f; m.Life = 1.1f; m.Color0 = l.Other; m.Color1 = l.Main; m.In = .05f; m.Out = .5f;
            }
            break;
        case 7:   // its star broken into its six arms
            for (int i = 0; i < 6; ++i)
            {
                const V3 way = Norm(RandomWay());
                Mote& m = Add(Cell::Needle, Face::Along, her + way * .05f);
                m.Vel = way * 3.5f; m.Drag = 5.f; m.Size0 = .04f; m.Size1 = .015f; m.Long = 6; m.Life = .3f; m.Color0 = l.Core; m.Color1 = l.Main; m.In = .02f;
            }
            break;
        case 2: case 8:
        {   // its tail drawn in after it: a last glow along where it came from
            Mote& m = Add(Cell::Glow, Face::Eye, her); m.Size0 = .8f; m.Size1 = .2f; m.Life = .25f; m.Color0 = l.Main; m.Color1 = l.Core; m.Alpha = .6f;
            break;
        }
        default: break;
        }
    }

    // ---------------------------------------------------------------- drawing
    void NyxaraSouls::Quad(const V3& a, const V3& b, const V3& c, const V3& d, Cell shape, float u0, float u1, const V3& colourA, const V3& colourB, float alphaA,
                           float alphaB, float worn, float soft)
    {
        if (mVertices.size() + 4 > MaxQuads * 4) return;
        const int cell = static_cast<int>(shape);
        const float wide = 1.f / F(AtlasCols), high = 1.f / F(AtlasRows), cu = F(cell % AtlasCols) * wide, cv = F(cell / AtlasCols) * high;
        const float ua = cu + std::clamp(u0, .004f, .996f) * wide, ub = cu + std::clamp(u1, .004f, .996f) * wide, va = cv + .004f * high, vb = cv + .996f * high;
        const std::uint32_t first = static_cast<std::uint32_t>(mVertices.size());
        const auto put = [&](const V3& p, float u, float v, const V3& colour, float alpha)
        {
            DoorwaysGpuDMeshVertex x{};
            x.Position = p; x.Normal = {worn, soft, 1}; x.TexCoord = {u, v}; x.Tangent = {colour.x, colour.y, colour.z, alpha};
            mVertices.push_back(x);
        };
        put(a, ua, va, colourA, alphaA); put(b, ub, va, colourB, alphaB);
        put(c, ub, vb, colourB, alphaB); put(d, ua, vb, colourA, alphaA);
        for (const std::uint32_t k : {0u, 1u, 2u, 0u, 2u, 3u}) mIndices.push_back(first + k);
    }

    void NyxaraSouls::Sprite(const V3& at, float size, float stretch, float roll, Cell shape, const V3& colour, float alpha, float worn, float soft)
    {
        if (alpha <= .003f || size <= 1e-4f) return;
        const V3 look = Norm(mEye - at), right = Norm(Cross(Up, look), {1, 0, 0}), over = Cross(look, right);
        const float c = std::cos(roll), s = std::sin(roll);
        const V3 x = (right * c + over * s) * (.5f * size * stretch), y = (over * c - right * s) * (.5f * size);
        Quad(at - x + y, at + x + y, at + x - y, at - x - y, shape, 0, 1, colour, colour, alpha, alpha, worn, soft);
    }

    void NyxaraSouls::Plane(const V3& at, const V3& x, const V3& y, Cell shape, const V3& colour, float alpha, float worn, float soft)
    {
        if (alpha <= .003f) return;
        Quad(at - x + y, at + x + y, at + x - y, at - x - y, shape, 0, 1, colour, colour, alpha, alpha, worn, soft);
    }

    void NyxaraSouls::Standing(const V3& foot, const V3& axis, float length, float width, Cell shape, const V3& colour, float alpha, float worn, float soft,
                               bool alongU)
    {   // (a cell whose long way is down it: its top at the far end; alongU: across it, its right at the far end)
        if (alpha <= .003f || length <= 1e-4f) return;
        const V3 side = Norm(Cross(axis, mEye - foot), {1, 0, 0}) * (.5f * width), top = foot + axis * length;
        if (alongU) Quad(foot + side, top + side, top - side, foot - side, shape, 0, 1, colour, colour, alpha, alpha, worn, soft);
        else Quad(top - side, top + side, foot + side, foot - side, shape, 0, 1, colour, colour, alpha, alpha, worn, soft);
    }

    void NyxaraSouls::Ribbon(const V3* points, int count, float headWidth, const V3& head, const V3& tail, float alpha, float worn, Cell shape)
    {   // a band through the points (the first its head), narrowing to nothing, of the cell's middle down it
        if (count < 2) return;
        const auto sideAt = [&](int i)
        {
            const V3 along = Norm(points[(std::min)(i + 1, count - 1)] - points[(std::max)(i - 1, 0)], {1, 0, 0});
            const float k = F(i) / F(count - 1), w = headWidth * std::pow(1 - k, .8f) * (.55f + .45f * Smooth(0, .12f, k));
            return Norm(Cross(along, mEye - points[i]), {0, 1, 0}) * (.5f * w);
        };
        V3 sideA = sideAt(0);
        for (int i = 0; i + 1 < count; ++i)
        {
            const V3 sideB = sideAt(i + 1);
            const float ka = F(i) / F(count - 1), kb = F(i + 1) / F(count - 1);
            Quad(points[i] + sideA, points[i + 1] + sideB, points[i + 1] - sideB, points[i] - sideA, shape, .5f, .5f, Mix(head, tail, ka), Mix(head, tail, kb),
                 alpha * std::pow(1 - ka, 1.2f), alpha * std::pow(1 - kb, 1.2f), worn, .6f);
            sideA = sideB;
        }
    }

    void NyxaraSouls::DrawSoul(const Soul& s)
    {
        if (s.T < 0) return;
        const Light& l = LightOf(s.Element, s.Design);
        const float t = mTime, seed = s.Seed * 6.2831853f, born = Smooth(0, .12f, s.T);   // (it grows out of its flash)
        const float speed = Len(s.Vel), going = s.Going < 0 ? 0.f : std::clamp(s.Going / s.Flight, 0.f, 1.f);
        const V3 p = s.Pos, fwd = s.Facing;
        V3 trail[Soul::TrailMost + 1]; int n = 0;
        trail[n++] = p;
        for (int i = 0; i < s.TrailCount && n < Soul::TrailMost + 1; ++i)
            if (Len(s.Trail[i] - trail[n - 1]) > .005f) trail[n++] = s.Trail[i];
        switch (s.Element * Designs + s.Design)
        {
        case 0:
        {   // ZEPHYR KNOT
            Sprite(p, .34f * born, 1, 0, Cell::Glow, l.Main, .75f);
            Sprite(p, .14f * born, 1, 0, Cell::Glow, l.Core, 1);
            Sprite(p, .58f * born, 1, -t * 7.5f - seed, Cell::Swirl, l.Main, .9f, .05f);
            Sprite(p, .36f * born, 1, t * 9.5f + seed, Cell::Swirl, l.Core * .7f, .55f, .1f);
            for (int k = 0; k < 2; ++k)
            {   // two bands of air wheeling round it on their own slants
                const float tilt = k ? -.65f : .95f;
                const V3 normal = Turn(Norm(V3{std::sin(tilt), std::cos(tilt), 0}), Up, t * 1.3f + F(k) * 2.f + seed);
                const V3 e1 = Norm(Cross(normal, V3{0, 0, 1}), {1, 0, 0}), e2 = Cross(normal, e1);
                const float a = t * (6.f + F(k) * 1.8f) + seed * (k ? 2.f : 1.f);
                const V3 x = e1 * std::cos(a) + e2 * std::sin(a), y = e2 * std::cos(a) - e1 * std::sin(a);
                Plane(p + y * (.1f * born), x * (.32f * born), y * (.15f * born), Cell::Swipe, l.Core * .9f, .7f, .08f);
            }
            break;
        }
        case 1:
        {   // EAGLE FEATHER: five feathers wheeling round it, streaming behind as it goes
            const float stream = Smooth(1.5f, 7.f, speed);
            Sprite(p, .32f * born, 1, 0, Cell::Glow, l.Main, .85f);
            Sprite(p, .13f * born, 1, 0, Cell::Glow, l.Core, 1);
            Sprite(p, .62f * born * (1 + .06f * std::sin(t * 4.f)), 1, 0, Cell::Ring, l.Other, .28f * (1 - stream));
            const V3 tiltUp = Norm(Up + V3{std::sin(seed) * .3f, 0, std::cos(seed) * .3f});
            const V3 normal = Norm(Mix(tiltUp, fwd, stream));
            const V3 e1 = Norm(Cross(normal, std::abs(normal.y) < .9f ? Up : V3{1, 0, 0}), {1, 0, 0}), e2 = Cross(normal, e1);
            for (int i = 0; i < 5; ++i)
            {
                const float a = t * 4.5f + F(i) * TwoPi / 5 + seed, r = .27f * (1 - .5f * stream) * born;
                const V3 ring = e1 * std::cos(a) + e2 * std::sin(a), tangent = e2 * std::cos(a) - e1 * std::sin(a);
                const V3 at = p + ring * r - fwd * ((.1f + .09f * F(i)) * stream);
                const V3 longWay = Norm(Mix(tangent, fwd * -1.f, stream * .8f));
                Standing(at - longWay * .12f, longWay, .26f * born, .1f * born, Cell::Feather, l.Other, .95f, .05f);
            }
            break;
        }
        case 2:
        {   // SKY SERPENT: its ribbon, a hot line down it, its head
            Ribbon(trail, (std::min)(n, 27), .21f * born, l.Core * .75f, l.Deep, .85f, .12f);
            Ribbon(trail, (std::min)(n, 22), .07f * born, l.Core, l.Main, .9f, 0);
            Sprite(p, .27f * born, 1, 0, Cell::Glow, l.Main, .8f);
            Sprite(p, .11f * born, 1, 0, Cell::Glow, l.Core, 1);
            Sprite(p, .38f * born, 1, t * 2.f + seed, Cell::Star, l.Core, .5f + .2f * std::sin(t * 9.f + seed));
            break;
        }
        case 3:
        {   // EMBER HEART: it beats twice and rests; tongues of flame stand up off it, leaning back as it goes
            const float phase = std::fmod(t / 1.1f + s.Seed, 1.f);
            const float beat = (std::max)(std::exp(-std::pow(phase / .06f, 2.f)), .7f * std::exp(-std::pow((phase - .22f) / .06f, 2.f)));
            Sprite(p, (.58f + .1f * beat) * born, 1, 0, Cell::Glow, l.Deep, .5f);
            Sprite(p, (.3f + .09f * beat) * born, 1, 0, Cell::Glow, l.Main, .9f);
            Sprite(p, (.13f + .06f * beat) * born, 1, 0, Cell::Glow, l.Core, 1);
            const V3 rise = Norm(Up - s.Vel * .12f);
            const V3 across = Norm(Cross(rise, Norm(mEye - p)), {1, 0, 0});
            for (int i = 0; i < 3; ++i)
            {
                const float lean = (F(i) - 1) * .28f + std::sin(t * 7.f + F(i) * 2.1f + seed) * .08f;
                const V3 axis = Norm(rise + across * lean);
                const float tall = (.42f + .08f * std::sin(t * 13.f + F(i) * 2.f + seed)) * (1 + .18f * beat) * born * (i == 1 ? 1.15f : .85f);
                Standing(p - axis * .06f + across * ((F(i) - 1) * .05f), axis, tall, .26f * born, i == 1 ? Cell::Flame2 : Cell::Flame, l.Main, .85f,
                         .08f + .06f * std::sin(t * 11.f + F(i)));
            }
            break;
        }
        case 4:
        {   // FIREBIRD: its body along its way, its head, two wings of flame beating, its tail
            const V3 up0 = Norm(Up - fwd * Dot(Up, fwd), {0, 1, 0}), right = Norm(Cross(up0, fwd), {1, 0, 0});
            Ribbon(trail, (std::min)(n, 15), .18f * born, l.Main, l.Deep, .8f, .2f);
            const float flap = std::sin(t * TwoPi * 3.2f + seed) * .8f;
            for (int side = -1; side <= 1; side += 2)
            {
                const V3 wing = Norm(right * (F(side) * std::cos(flap)) + up0 * (std::sin(flap) + .15f) - fwd * .25f);
                Standing(p + right * (F(side) * .03f), wing, .5f * born, .28f * born, Cell::Flame2, l.Main, .9f, .1f);
            }
            for (int k = 0; k < 2; ++k)
                Standing(p - fwd * .05f, Norm(fwd * -1.f + up0 * (k ? .25f : -.1f)), (.42f + .06f * std::sin(t * 14.f + F(k))) * born, .2f * born, Cell::Flame,
                         k ? l.Main : l.Other, .8f, .15f);
            Sprite(p, .3f * born, 1, 0, Cell::Glow, l.Main, .8f);
            Sprite(p + fwd * .14f, .13f * born, 1, 0, Cell::Glow, l.Core, 1);
            break;
        }
        case 5:
        {   // CINDER SWARM: nine sparks on their own rounds, closing in as it reaches her
            const float closing = 1 - Smooth(.55f, 1.f, going);
            Sprite(p, .24f * born, 1, 0, Cell::Glow, l.Main, .35f + .5f * (1 - closing));
            Sprite(p, .09f * born, 1, 0, Cell::Glow, l.Core, .8f);
            for (int j = 0; j < 9; ++j)
            {
                const float h1 = Hash(s.Seed * 17.f + F(j)), h2 = Hash(s.Seed * 31.f + F(j) * 1.7f), h3 = Hash(s.Seed * 7.f + F(j) * 2.3f);
                const V3 axis = Norm(V3{h1 - .5f, h2 - .5f + .3f, h3 - .5f});
                const V3 base = Norm(Cross(axis, V3{h3, .1f, 1 - h1}), {1, 0, 0});
                const float w = 4.f + 3.f * h2, r = (.14f + .22f * h1) * closing * born;
                const V3 off = Turn(base, axis, t * w + h3 * TwoPi), way = Norm(Cross(axis, off), {1, 0, 0});
                const V3 at = p + off * r;
                Standing(at - way * .08f, way, .16f, .035f, Cell::Needle, l.Core, .9f, 0, .6f, true);
                Sprite(at, .08f, 1, 0, Cell::Glow, l.Main, .85f);
            }
            break;
        }
        case 6:
        {   // FROST SHARD: five crystals turning round a cold heart, a glint going from point to point
            Sprite(p, .28f * born, 1, 0, Cell::Glow, l.Main, .7f);
            Sprite(p, .1f * born, 1, 0, Cell::Glow, l.Core, 1);
            static const V3 ways[5] = {{0, 1, 0}, {.93f, -.35f, 0}, {0, -.35f, .93f}, {-.93f, -.35f, 0}, {0, -.35f, -.93f}};
            const float spin = t * 1.1f + seed;
            const int lit = static_cast<int>(std::floor(t * 2.2f + s.Seed * 7.f)) % 5;
            const float glint = 1 - std::fmod(t * 2.2f + s.Seed * 7.f, 1.f);
            for (int i = 0; i < 5; ++i)
            {
                const V3 way = Norm(Turn(Turn(ways[i], V3{1, 0, 0}, .35f), Up, spin));
                const float tall = (.2f + .09f * Hash(s.Seed + F(i))) * born;
                Standing(p + way * .02f, way, tall, .09f * born, Cell::Shard, l.Main * 1.1f, .95f);
                if (i == lit) Sprite(p + way * (tall + .01f), .34f * glint * glint, 1, t, Cell::Star, l.Core, .9f);
            }
            break;
        }
        case 7:
        {   // SNOWFLAKE: turning (faster as it goes), a ring of frost breathing round it
            Sprite(p, .46f * born, 1, 0, Cell::Glow, l.Main, .42f);
            Sprite(p, .54f * born, 1, t * 1.4f + seed + (s.Going > 0 ? s.Going * 5.f : 0), Cell::Snowflake, l.Core * .95f, .95f);
            Sprite(p, (.8f + .06f * std::sin(t * 3.f + seed)) * born, 1, 0, Cell::Ring, l.Main, .4f);
            Sprite(p, .1f * born, 1, 0, Cell::Glow, l.Core, 1);
            break;
        }
        default:
        {   // MOON WISP: a long veil behind a cold heart, flickering
            const float flicker = .85f + .15f * std::sin(t * 17.f + seed * 9.f);
            Ribbon(trail, (std::min)(n, 25), .34f * born, l.Main, l.Deep, .7f * flicker, .25f);
            Sprite(p, .46f * born, 1, t * .8f + seed, Cell::Wisp, l.Main, .45f * flicker, .15f);
            Sprite(p, .3f * born, 1, 0, Cell::Glow, l.Main, .75f * flicker);
            Sprite(p, .12f * born, 1, 0, Cell::Glow, l.Core, flicker);
            break;
        }
        }
    }

    void NyxaraSouls::DrawMotes()
    {
        for (const Mote& m : mMotes)
        {
            if (m.T < 0 || m.T >= m.Life) continue;
            const float k = m.T / m.Life;
            const float size = Mix(m.Size0, m.Size1, 1 - (1 - k) * (1 - k));
            float alpha = m.Alpha * Smooth(0, (std::max)(m.In, 1e-3f), k) * (1 - Smooth(1 - m.Out, 1.f, k));
            if (m.Flicker > 0) alpha *= 1 - m.Flicker * (.5f + .5f * std::sin(m.T * 47.f + m.Seed * 13.f));
            if (alpha <= .003f || size <= 1e-4f) continue;
            const V3 colour = Mix(m.Color0, m.Color1, k), toEye = mEye - m.Pos;
            const float worn = Mix(m.Worn0, m.Worn1, k), whole = size * m.Long;
            V3 a, b, c, d;
            switch (m.Facing)
            {
            case Face::Eye:
            {
                const V3 look = Norm(toEye), right = Norm(Cross(Up, look), {1, 0, 0}), over = Cross(look, right);
                const float cs = std::cos(m.Roll), sn = std::sin(m.Roll);
                const V3 x = (right * cs + over * sn) * (.5f * size * m.Long), y = (over * cs - right * sn) * (.5f * size);
                a = m.Pos - x + y; b = m.Pos + x + y; c = m.Pos + x - y; d = m.Pos - x - y;
                break;
            }
            case Face::Along:
            {
                const float speed = Len(m.Vel);
                const V3 dir = speed > .2f ? m.Vel * (1 / speed) : m.AxisY;
                const V3 side = Norm(Cross(dir, toEye), {1, 0, 0}) * (.5f * size), head = m.Pos, tail = m.Pos - dir * (whole + speed * m.LongBySpeed);
                a = tail + side; b = head + side; c = head - side; d = tail - side;
                break;
            }
            case Face::Axis:
            {
                const V3 side = Norm(Cross(m.AxisY, toEye), {1, 0, 0}) * (.5f * size);
                const V3 foot = m.Base ? m.Pos : m.Pos - m.AxisY * (.5f * whole), top = foot + m.AxisY * whole;
                if (m.LongV) { a = top - side; b = top + side; c = foot + side; d = foot - side; }
                else { a = foot + side; b = top + side; c = top - side; d = foot - side; }
                break;
            }
            case Face::Ground:
            {
                const float cs = std::cos(m.Roll), sn = std::sin(m.Roll);
                const V3 x = V3{cs, 0, sn} * (.5f * size), y = V3{-sn, 0, cs} * (.5f * size);
                a = m.Pos - x + y; b = m.Pos + x + y; c = m.Pos + x - y; d = m.Pos - x - y;
                break;
            }
            default:   // held as it was made
            {
                const float cs = std::cos(m.Roll), sn = std::sin(m.Roll);
                const V3 x = (m.AxisX * cs + m.AxisY * sn) * (.5f * size * (m.LongV ? 1.f : m.Long)), y = (m.AxisY * cs - m.AxisX * sn) * (.5f * size * (m.LongV ? 1 / (std::max)(m.Long, .05f) : 1.f));
                a = m.Pos - x + y; b = m.Pos + x + y; c = m.Pos + x - y; d = m.Pos - x - y;
                break;
            }
            }
            Quad(a, b, c, d, m.Shape, 0, 1, colour, colour, alpha, alpha, worn, m.Soft);
        }
    }

    void NyxaraSouls::Draw(Renderer& renderer, const V3& eye, const XMMATRIX& viewProjection, bool glowSet)
    {
        mEye = eye; mQuadsDrawn = 0;
        std::vector<BeaconAt> beacons;
        beacons.swap(mBeacons);   // (this frame's; a far glow alone does not set the picture's glow)
        const bool out = mLoaded && (!mSouls.empty() || !mMotes.empty());
        if (out && !glowSet)
        {   // the picture's glow, where her flair has set none
            DoorwaysScreenFlair f;
            f.GlowStrength = GlowStrength; f.GlowThreshold = GlowFrom; f.GlowKnee = GlowKnee;
            renderer.SetDoorwaysScreenFlair(f);
            mScreenSet = true;
        }
        else if (mScreenSet)
        {   // (her flair sets it itself now, or nothing of them is left: what was set here is taken away)
            if (!glowSet) renderer.SetDoorwaysScreenFlair(DoorwaysScreenFlair{});
            mScreenSet = false;
        }
        if (!out && (beacons.empty() || !mLoaded)) return;
        mVertices.clear(); mIndices.clear();
        DrawMotes();
        for (const Soul& s : mSouls) DrawSoul(s);
        for (const BeaconAt& b : beacons)
        {   // a soul too far to stand: a soft glow of its light breathing, as big on the screen far off as at its nearest,
            // fading out beyond 300 m (its light is not in the haze)
            const Light& l = LightOf(b.Element, mDesign[b.Element]);
            const float d = Len(b.P - eye), seen = 1 - Smooth(300.f, 450.f, d);
            if (seen <= 0) continue;
            const float breath = .75f + .25f * std::sin(mTime * 2.2f + b.P.x * .7f + b.P.z * .3f);
            const float size = (std::max)(.9f, d * .006f);
            Sprite(b.P, size * 1.6f, 1, 0, Cell::Glow, Shown(l.Main), .55f * seen * breath, 0, .8f);
            Sprite(b.P, size * .55f, 1, 0, Cell::Glow, Shown(l.Core), .8f * seen * breath, 0, .8f);
        }
        if (mVertices.empty()) return;
        if (!renderer.UpdateDoorwaysDynamicGpuMesh(mMesh, mVertices.data(), static_cast<unsigned int>(mVertices.size()), mIndices.data(), static_cast<unsigned int>(mIndices.size()))) return;
        Material material{};
        material.Diffuse = {1, 1, 1, 1}; material.DiffuseMap = mAtlas.Get(); material.NormalMap = mNoise.Get(); material.TexTransform = {1, 1, 0, 0};
        material.SpecularColor = {.6f, .1f, .3f, .45f};   // (the noise that wears their light unevenly: its size, its drift, how much)
        material.DoubleSided = true; material.AlphaMode = DoorwaysMaterialAlphaMode::Blend; material.Mode = DoorwaysMaterialMode::Light; material.ReceiveFog = false;
        DoorwaysDMeshSubmesh submesh{};
        submesh.StartIndex = 0; submesh.IndexCount = static_cast<std::uint32_t>(mIndices.size());
        renderer.BindDoorwaysSkinningDisabled();
        renderer.SetPremultipliedBlendingEnabled(true);
        renderer.SetDepthWriteEnabled(false);
        renderer.DrawDoorwaysGpuSubmesh(mMesh, submesh, XMMatrixIdentity(), viewProjection, material, false, true);
        renderer.ResetDefaultWorldRenderState();
        renderer.BindDoorwaysSkinningDisabled();
        mQuadsDrawn = static_cast<int>(mVertices.size() / 4);
    }
}
