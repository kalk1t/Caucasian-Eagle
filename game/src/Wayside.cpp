#include "Wayside.h"

#include "DoorwaysAsset/DoorwaysDMeshLoader.h"
#include "DoorwaysLoading.h"
#include "DoorwaysMaterialRuntime.h"
#include "DoorwaysRuntimeScene.h"
#include "DoorwaysWalkableSurfaceQuery.h"
#include "EaglesAscent.h"
#include "GameConstants.h"
#include "Renderer.h"
#include "WorldState.h"

#include <algorithm>
#include <cmath>

namespace CaucasianEagle
{
    using namespace Doorways;
    using namespace DirectX;

    namespace
    {
        constexpr float JarStepLeast = 30.f, JarStepMore = 20.f;   // a group laid every 30 to 50 m along a road (the owner, 0.5); JarGroups of them kept
        constexpr float JarSeen = 150.f;                            // m: jars are drawn this near
        constexpr float ShardSeconds = 9.f;
        constexpr float FlaskSize = .9f;                            // a potion left on the ground: its flask .52 tall and .21 round before this
        constexpr float FlaskTall = .6f * FlaskSize, FlaskRound = .21f * FlaskSize;   // (with its cork)

        // the same number for the same words: what is in a jar, how it stands, are the same every time
        float Hash(const std::string& s, unsigned salt)
        {
            unsigned h = 2166136261u ^ (salt * 16777619u);
            for (const char c : s) { h ^= static_cast<unsigned char>(c); h *= 16777619u; }
            h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
            return static_cast<float>(h >> 8) / 16777216.f;
        }

        struct Builder
        {
            DoorwaysLoadedDMesh Mesh;
            u32 Vertex(XMFLOAT3 p, XMFLOAT3 n, float u, float v)
            {
                DoorwaysDMeshVertex vertex{};
                vertex.Position = {p.x, p.y, p.z};
                vertex.Normal = {n.x, n.y, n.z};
                vertex.Tangent = {1, 0, 0, 1};
                vertex.TexCoord0 = {u, v};
                vertex.JointWeights[0] = 1;
                Mesh.Vertices.push_back(vertex);
                return static_cast<u32>(Mesh.Vertices.size() - 1);
            }
            void Tri(u32 a, u32 b, u32 c) { Mesh.Indices.insert(Mesh.Indices.end(), {a, b, c}); }
            void Quad(u32 a, u32 b, u32 c, u32 d) { Tri(a, b, c); Tri(a, c, d); }
            // a turned shape: (height, radius) from its foot up, round the Y axis
            void Lathe(const std::vector<XMFLOAT2>& profile, int sides)
            {
                const u32 first = static_cast<u32>(Mesh.Vertices.size());
                const size_t n = profile.size();
                for (size_t i = 0; i < n; ++i)
                {
                    const XMFLOAT2 a = profile[i > 0 ? i - 1 : i], b = profile[i + 1 < n ? i + 1 : i];
                    float nr = b.x - a.x, ny = -(b.y - a.y);   // across the profile's way: (dy, -dr)
                    const float l = (std::max)(1e-5f, std::sqrt(nr * nr + ny * ny)); nr /= l; ny /= l;
                    for (int s = 0; s <= sides; ++s)
                    {
                        const float t = static_cast<float>(s) / static_cast<float>(sides), ang = t * XM_2PI;
                        Vertex({std::sin(ang) * profile[i].y, profile[i].x, std::cos(ang) * profile[i].y}, {std::sin(ang) * nr, ny, std::cos(ang) * nr}, t,
                               static_cast<float>(i) / static_cast<float>(n - 1));
                    }
                }
                const u32 row = static_cast<u32>(sides + 1);
                for (u32 i = 0; i + 1 < n; ++i)
                    for (u32 s = 0; s < static_cast<u32>(sides); ++s)
                        Quad(first + i * row + s, first + i * row + s + 1, first + (i + 1) * row + s + 1, first + (i + 1) * row + s);
            }
            bool Upload(Renderer& renderer, DoorwaysGpuMesh& out, std::string& error)
            {
                Mesh.Submeshes = {{0, static_cast<u32>(Mesh.Indices.size()), 0, 0}};
                Mesh.MeshHeader.VertexCount = static_cast<u32>(Mesh.Vertices.size());
                Mesh.MeshHeader.IndexCount = static_cast<u32>(Mesh.Indices.size());
                Mesh.MeshHeader.SubmeshCount = 1;
                Mesh.MeshHeader.VertexStride = sizeof(DoorwaysDMeshVertex);
                return renderer.CreateDoorwaysGpuMeshFromLoadedDMesh(Mesh, out, &error);
            }
        };

        // The four shapes (height, radius), a metre or so tall before each jar's own size:
        //   qvevri  the great egg-shaped wine vessel, narrowing to a point at its foot, a short neck and a lip
        //   doki    the jug: a round belly and a tall neck
        //   kotso   the wide cooking pot
        //   kvibri  the small round jar
        const std::vector<XMFLOAT2> Shapes[4] = {
            {{0, 0}, {0, .07f}, {.08f, .17f}, {.25f, .29f}, {.45f, .35f}, {.62f, .35f}, {.80f, .29f}, {.93f, .19f}, {1.0f, .15f}, {1.05f, .15f}, {1.08f, .18f}, {1.10f, .17f}},
            {{0, 0}, {0, .15f}, {.04f, .19f}, {.18f, .26f}, {.34f, .28f}, {.48f, .23f}, {.58f, .14f}, {.70f, .10f}, {.84f, .10f}, {.90f, .12f}, {.92f, .11f}},
            {{0, 0}, {0, .20f}, {.06f, .27f}, {.18f, .34f}, {.32f, .35f}, {.44f, .31f}, {.52f, .27f}, {.56f, .29f}, {.58f, .28f}},
            {{0, 0}, {0, .12f}, {.06f, .19f}, {.18f, .25f}, {.30f, .25f}, {.42f, .19f}, {.50f, .12f}, {.55f, .11f}, {.58f, .13f}, {.60f, .12f}}};
        // a potion's flask: a round belly, a narrow neck with a lip; a band of gold round its neck; its cork
        const std::vector<XMFLOAT2> Flask = {{0, 0}, {0, .09f}, {.03f, .15f}, {.10f, .20f}, {.19f, .21f}, {.27f, .18f}, {.33f, .11f}, {.37f, .065f}, {.47f, .055f}, {.50f, .075f}, {.52f, .07f}};
        const std::vector<XMFLOAT2> FlaskBand = {{.355f, .075f}, {.365f, .09f}, {.395f, .09f}, {.405f, .068f}};
        const std::vector<XMFLOAT2> FlaskCork = {{.50f, .052f}, {.57f, .06f}, {.60f, .045f}, {.60f, 0}};
        // the dark bands painted round them (heights)
        const float Bands[4][2] = {{.52f, .80f}, {.30f, .62f}, {.40f, .22f}, {.20f, .38f}};

        float RadiusAt(const std::vector<XMFLOAT2>& profile, float y)
        {
            for (size_t i = 1; i < profile.size(); ++i)
                if (profile[i].x >= y && profile[i].x > profile[i - 1].x)
                    return profile[i - 1].y + (profile[i].y - profile[i - 1].y) * (y - profile[i - 1].x) / (profile[i].x - profile[i - 1].x);
            return profile.back().y;
        }

        Material Surface(ID3D11ShaderResourceView* texture, XMFLOAT4 tint, float emission, bool blend)
        {
            Material m{};
            m.Diffuse = tint; m.DiffuseMap = texture; m.TexTransform = {1, 1, 0, 0}; m.MetallicFactor = 0; m.RoughnessFactor = .85f;
            m.SpecularColor = {0, 0, 0, 0}; m.EmissiveStrength = emission; m.DoubleSided = true; m.ReceiveFog = true;
            if (blend) m.AlphaMode = DoorwaysMaterialAlphaMode::Blend;
            return m;
        }
    }

    bool Wayside::Load(Renderer& renderer, std::string& error)
    {
        if (mMeshes) return true;
        for (int k = 0; k < 4; ++k)
        {
            Builder jar; jar.Lathe(Shapes[k], 22);
            if (!jar.Upload(renderer, mShapes[k], error)) return false;
            Builder band;
            for (const float y : Bands[k])
            {
                const float r = RadiusAt(Shapes[k], y);
                band.Lathe({{y - .025f, r + .004f}, {y - .012f, r + .014f}, {y + .012f, r + .014f}, {y + .025f, r + .004f}}, 22);
            }
            if (!band.Upload(renderer, mBands[k], error)) return false;
        }
        {   // (0.5.6) the flask of a potion left where its jar stood
            Builder flask; flask.Lathe(Flask, 18);
            Builder ring; ring.Lathe(FlaskBand, 18);
            Builder cork; cork.Lathe(FlaskCork, 12);
            if (!flask.Upload(renderer, mFlask, error) || !ring.Upload(renderer, mFlaskBand, error) || !cork.Upload(renderer, mFlaskCork, error)) return false;
        }
        Builder quad;
        quad.Quad(quad.Vertex({-.5f, -.5f, 0}, {0, 0, 1}, 0, 1), quad.Vertex({.5f, -.5f, 0}, {0, 0, 1}, 1, 1),
                  quad.Vertex({.5f, .5f, 0}, {0, 0, 1}, 1, 0), quad.Vertex({-.5f, .5f, 0}, {0, 0, 1}, 0, 0));
        if (!quad.Upload(renderer, mQuad, error)) return false;
        mMeshes = true;
        return true;
    }

    void Wayside::Lay(const DoorwaysRuntimeScene& scene, const EaglesAscent& map)
    {
        mJars.clear(); mShards.clear();
        std::vector<std::vector<Jar>> groups;   // (laid in the roads' order: the way, the caves, the rings)
        // the ground there, near y: walkable, and level enough for a jar to stand
        const auto ground = [&](float x, float z, float y, float& out) -> bool
        {
            Doorways::LoadingTick();   // (the loading screen lives through this: DoorwaysLoading.h)
            const auto hit = QueryDoorwaysRuntimeSceneWalkableGroundInHeightRange(scene, x, z, y - 1.6f, y + 1.6f);
            if (!hit.Hit || hit.Normal.y < .8f) return false;
            out = hit.GroundY;
            return true;
        };
        const auto nearNest = [&](const XMFLOAT3& p)
        {
            for (const auto& n : map.Nests)
                if (std::hypot(p.x - n.P.x, p.z - n.P.z) < 9 && std::abs(p.y - n.P.y) < 6) return true;
            return false;
        };
        // One road: a group of 3 to 5 every 30 to 50 m, beside it (first on one side, else the other; nearer or further)
        const auto road = [&](const std::vector<XMFLOAT3>& line, const std::vector<float>& halves, const std::string& tag, bool cave, bool trail)
        {
            if (line.size() < 2) return;
            float walked = 0, next = 15 + 15 * Hash(tag, 1);
            for (size_t i = 1; i < line.size(); ++i)
            {
                const XMFLOAT3 a = line[i - 1], b = line[i];
                const float dx = b.x - a.x, dz = b.z - a.z, run = std::sqrt(dx * dx + dz * dz), seg = std::sqrt(run * run + (b.y - a.y) * (b.y - a.y));
                while (next <= walked + seg && run > 1e-3f)
                {
                    const float t = (next - walked) / (std::max)(seg, 1e-3f);
                    const XMFLOAT3 at{a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t};
                    const float here = next;
                    const std::string id = tag + "." + std::to_string(static_cast<int>(here));
                    next += JarStepLeast + JarStepMore * Hash(id, 2);
                    bool fly = false;
                    if (trail)
                        for (const auto& f : map.FlyStretches)
                            if (here >= f.From - 10 && here <= f.To + 10) fly = true;   // (a stretch only wings cross: no road to stand on)
                    if (fly || nearNest(at)) continue;
                    const float half = halves.empty() ? 0.f : halves[(std::min)(i, halves.size() - 1)];
                    const float rx = dz / run, rz = -dx / run;   // her right, going up the road
                    const float yaw = std::atan2(dx, dz);
                    const int count = 3 + static_cast<int>(Hash(id, 3) * 2.999f);
                    const float first = Hash(id, 4) < .5f ? 1.f : -1.f;
                    // (beside the main trail; on a ring on the way itself, 2026-11-27: its horse runs through them and they break)
                    const float aside[] = {cave ? (std::max)(.7f, half - .75f) : trail ? 3.4f : 1.2f, cave ? (std::max)(.6f, half - 1.1f) : trail ? 4.6f : .5f,
                                           cave ? (std::max)(.6f, half - .5f) : trail ? 2.6f : 1.8f};
                    std::vector<Jar> group;
                    for (int side = 0; side < 2 && group.size() < 3; ++side)
                        for (const float off : aside)
                        {
                            const float sgn = side == 0 ? first : -first;
                            const XMFLOAT3 middle{at.x + rx * off * sgn, at.y, at.z + rz * off * sgn};
                            group.clear();
                            for (int k = 0; k < count; ++k)
                            {
                                Jar j;
                                j.Id = id + "." + std::to_string(k);
                                // round the group's middle: one in the middle, the others about it, along the road more than across
                                const float ang = XM_2PI * (static_cast<float>(k) / static_cast<float>(count) + .2f * Hash(j.Id, 5));
                                const float r = k == 0 ? 0.f : .75f + .35f * Hash(j.Id, 6);
                                const float along = std::cos(ang) * r * 1.2f, across = std::sin(ang) * r * .55f;
                                j.P = {middle.x + dx / run * along + rx * sgn * across, middle.y, middle.z + dz / run * along + rz * sgn * across};
                                float y = 0;
                                if (!ground(j.P.x, j.P.z, middle.y, y))
                                {
                                    if (!cave) continue;
                                    y = middle.y;
                                }
                                j.P.y = y;
                                const float shape = Hash(j.Id, 7);
                                j.Shape = k == 0 ? (shape < .6f ? 0 : 1) : shape < .3f ? 1 : shape < .6f ? 2 : shape < .85f ? 3 : 0;
                                j.Size = 1.3f * (j.Shape == 0 ? .9f : 1.f) * (.85f + .3f * Hash(j.Id, 8)) * (k == 0 ? 1.1f : 1.f);
                                j.Yaw = yaw + XM_2PI * Hash(j.Id, 9);
                                j.Tint = Hash(j.Id, 10);
                                j.Way = trail;
                                group.push_back(j);   // (what is inside: below, once all are laid)
                            }
                            if (group.size() >= 3) break;
                        }
                    if (group.size() >= 3) groups.push_back(group);
                }
                walked += seg;
            }
        };
        road(map.Trail, {}, "t", false, true);
        for (size_t c = 0; c < map.Caves().size(); ++c)
        {
            std::vector<XMFLOAT3> line; std::vector<float> halves;
            for (const auto& p : map.Caves()[c].Line) { line.push_back({p.X, p.Y, p.Z}); halves.push_back(p.Half); }
            road(line, halves, "c" + std::to_string(c), true, false);
        }
        for (size_t r = 0; r < map.Rings().size(); ++r) road(map.Rings()[r], {}, "r" + std::to_string(r), false, false);

        // (0.5.5) JarGroups of them kept, the rest let go evenly along all the roads together (each kept one where it was,
        // with its id: so a save's broken jars are the same jars)
        GroupsLaid = static_cast<int>(groups.size());
        const size_t laid = groups.size(), keep = (std::min)(laid, static_cast<size_t>(JarGroups));
        std::vector<std::vector<Jar>> kept;
        for (size_t g = 0; g < laid; ++g)
            if ((g + 1) * keep / laid > g * keep / laid) kept.push_back(std::move(groups[g]));
        Groups = static_cast<int>(kept.size());
        // her souls: one jar of a group in every 5 to 7 (the first among the first six), 1 in seven of ten of them, 2 in
        // two, 3 in one; then one more or one less in their own order, never under 1 nor over 3, to JarSouls in all
        std::vector<Jar*> soulJars;
        for (size_t g = 0, next = static_cast<size_t>(Hash("souls", 13) * 5.999f); g < kept.size(); ++g)
        {
            if (g != next) continue;
            auto& group = kept[g];
            const std::string& id = group.front().Id;
            Jar& jar = group[(std::min)(group.size() - 1, static_cast<size_t>(Hash(id, 14) * static_cast<float>(group.size())))];
            const float many = Hash(id, 15);
            jar.Souls = many < .7f ? 1 : many < .9f ? 2 : 3;
            soulJars.push_back(&jar);
            next += 5 + static_cast<size_t>(Hash(id, 16) * 2.999f);
        }
        int souls = 0;
        for (const Jar* j : soulJars) souls += j->Souls;
        std::sort(soulJars.begin(), soulJars.end(), [](const Jar* a, const Jar* b) { return Hash(a->Id, 17) < Hash(b->Id, 17); });
        for (size_t i = 0; souls != JarSouls && i < soulJars.size() * 3; ++i)
        {
            Jar& j = *soulJars[i % soulJars.size()];
            if (souls > JarSouls && j.Souls > 1) { --j.Souls; --souls; }
            else if (souls < JarSouls && j.Souls < 3) { ++j.Souls; ++souls; }
        }
        SoulsUnplaced = JarSouls - souls;
        // the potions: as many as before, in jars without souls, in the order their own numbers give
        std::vector<Jar*> others;
        for (auto& group : kept)
            for (auto& j : group)
                if (j.Souls == 0) others.push_back(&j);
        std::sort(others.begin(), others.end(), [](const Jar* a, const Jar* b) { return Hash(a->Id, 11) < Hash(b->Id, 11); });
        const size_t potions = (std::min)(others.size(), static_cast<size_t>(JarPotions));
        for (size_t i = 0; i < potions; ++i) others[i]->Potion = true;
        PotionsUnplaced = JarPotions - static_cast<int>(potions);
        for (auto& group : kept) mJars.insert(mJars.end(), group.begin(), group.end());

        mLaid = true;
    }

    Wayside::Gain Wayside::Strike(const XMFLOAT3& from, float yaw, float reach, float arcDegrees, int potionRoom)
    {
        Gain gain; gain.At = from;
        const float ax = std::sin(yaw), az = std::cos(yaw), cosArc = std::cos(XMConvertToRadians((std::min)(arcDegrees, 359.f) * .5f));
        for (auto& j : mJars)
        {
            if (j.Broken) continue;
            const float dx = j.P.x - from.x, dz = j.P.z - from.z, dy = j.P.y - from.y;
            if (std::abs(dx) > reach + 2 || std::abs(dz) > reach + 2 || dy < -2.5f || dy > 1.5f) continue;
            const float d = std::sqrt(dx * dx + dz * dz), r = .32f * j.Size;
            if (d > reach + r) continue;
            if (d > r + .3f && arcDegrees < 359.f && (dx * ax + dz * az) / d < cosArc) continue;
            j.Broken = true;
            gain.Souls += j.Souls; ++gain.Jars;
            if (j.Potion)
            {   // hers if she has room for it, else it stands where the jar stood (TakeLeft)
                if (potionRoom > 0) { ++gain.Potions; --potionRoom; }
                else { j.Left = true; ++gain.Left; }
            }
            gain.At = {j.P.x, j.P.y + .5f * j.Size, j.P.z};
            if (j.Souls > 0) gain.SoulsAt = gain.At;
            // its sherds: they fly from where it stood, fall to the ground and lie there a while
            const float height = (j.Shape == 0 ? 1.1f : j.Shape == 1 ? .92f : .6f) * j.Size;
            for (int k = 0; k < 16; ++k)
            {
                const std::string key = j.Id + "#" + std::to_string(k);
                const float ang = XM_2PI * Hash(key, 1), up = Hash(key, 2);
                Shard s;
                s.P = {j.P.x + std::sin(ang) * .25f * j.Size, j.P.y + height * (.15f + .7f * up), j.P.z + std::cos(ang) * .25f * j.Size};
                const float speed = 1.6f + 2.4f * Hash(key, 3);
                s.V = {std::sin(ang) * speed + (dx / (std::max)(d, .1f)) * 1.2f, 1.5f + 2.5f * Hash(key, 4), std::cos(ang) * speed + (dz / (std::max)(d, .1f)) * 1.2f};
                s.Ground = j.P.y; s.Spin = XM_2PI * Hash(key, 5); s.Size = (.06f + .1f * Hash(key, 6)) * j.Size; s.Tint = j.Tint;
                mShards.push_back(s);
            }
        }
        return gain;
    }

    int Wayside::TakeLeft(const XMFLOAT3& from, const XMFLOAT3& to, float reach, float below, float above, int room, XMFLOAT3& at)
    {
        if (room <= 0) return 0;
        int taken = 0;
        const float sx = to.x - from.x, sy = to.y - from.y, sz = to.z - from.z, run = sx * sx + sz * sz;
        const float wide = reach + FlaskRound;
        for (auto& j : mJars)
        {
            if (!j.Left) continue;
            // where her way this frame comes nearest it
            const float t = run > 1e-6f ? std::clamp(((j.P.x - from.x) * sx + (j.P.z - from.z) * sz) / run, 0.f, 1.f) : 1.f;
            const float dx = j.P.x - (from.x + sx * t), dz = j.P.z - (from.z + sz * t), dy = j.P.y - (from.y + sy * t);
            if (dx * dx + dz * dz > wide * wide || dy < -below - FlaskTall || dy > above) continue;
            j.Left = false;
            at = {j.P.x, j.P.y + .5f * FlaskTall, j.P.z};
            if (++taken >= room) break;
        }
        return taken;
    }

    void Wayside::Update(float dt)
    {
        mTime += dt;
        for (auto& s : mShards)
        {
            s.Life += dt;
            if (s.Resting) continue;
            s.V.y -= 16.f * dt;
            s.P.x += s.V.x * dt; s.P.y += s.V.y * dt; s.P.z += s.V.z * dt;
            s.Spin += dt * 9.f;
            if (s.P.y <= s.Ground + s.Size * .3f) { s.P.y = s.Ground + s.Size * .3f; s.Resting = true; }
        }
        mShards.erase(std::remove_if(mShards.begin(), mShards.end(), [](const Shard& s) { return s.Life > ShardSeconds; }), mShards.end());
    }

    void Wayside::Draw(Renderer& renderer, const WorldState& world, const XMMATRIX& viewProjection, ID3D11ShaderResourceView* glowTexture)
    {
        if (!mMeshes) { mGlows.clear(); return; }
        renderer.ResetDefaultWorldRenderState(); renderer.BindDoorwaysSkinningDisabled();
        const XMFLOAT3 eye = world.MainCamera.Position;
        ID3D11ShaderResourceView* white = renderer.mWhiteTextureView.Get();
        // the clay: fired red-brown, from orange to dark (each jar its own)
        const auto clay = [&](float tint)
        {
            return Surface(white, {.36f + .12f * tint, .17f + .06f * tint, .09f + .03f * tint, 1}, .01f, false);
        };
        const Material band = Surface(white, {.13f, .07f, .05f, 1}, .01f, false);
        for (const auto& j : mJars)
        {
            if (j.Broken) continue;
            const float dx = j.P.x - eye.x, dz = j.P.z - eye.z;
            if (dx * dx + dz * dz > JarSeen * JarSeen) continue;
            const XMMATRIX where = XMMatrixScaling(j.Size, j.Size, j.Size) * XMMatrixRotationY(j.Yaw) * XMMatrixTranslation(j.P.x, j.P.y - .03f * j.Size, j.P.z);
            renderer.DrawDoorwaysGpuMesh(mShapes[j.Shape], where, viewProjection, clay(j.Tint));
            renderer.DrawDoorwaysGpuMesh(mBands[j.Shape], where, viewProjection, band);
        }
        for (const auto& s : mShards)
        {
            const float fade = std::clamp((ShardSeconds - s.Life) / 1.5f, 0.f, 1.f);
            const float size = s.Size * fade;
            if (size <= .001f) continue;
            renderer.DrawBox(XMMatrixScaling(size, size * .35f, size * .8f) * XMMatrixRotationRollPitchYaw(s.Spin * .7f, s.Spin, s.Spin * .4f) *
                             XMMatrixTranslation(s.P.x, s.P.y, s.P.z), viewProjection, clay(s.Tint));
        }
        // the lights asked for this frame (her growth's: Glow)
        std::vector<GlowLight> glows = mGlows;
        mGlows.clear();
        // (0.5.6) the potions left where their jars stood: a flask of red glass, a gold band at its neck, its cork, in a
        // red light that breathes (seen over the grass, and from as far as the jars are)
        for (const auto& j : mJars)
        {
            if (!j.Left) continue;
            const float dx = j.P.x - eye.x, dz = j.P.z - eye.z;
            if (dx * dx + dz * dz > JarSeen * JarSeen) continue;
            const float breath = .5f + .5f * std::sin(mTime * 2.2f + j.Tint * XM_2PI);
            const XMMATRIX where = XMMatrixScaling(FlaskSize, FlaskSize, FlaskSize) * XMMatrixRotationY(j.Yaw) * XMMatrixTranslation(j.P.x, j.P.y, j.P.z);
            renderer.DrawDoorwaysGpuMesh(mFlask, where, viewProjection, Surface(white, {.78f, .07f, .11f, 1}, .35f + .3f * breath, false));
            renderer.DrawDoorwaysGpuMesh(mFlaskBand, where, viewProjection, Surface(white, {.80f, .62f, .26f, 1}, .12f, false));
            renderer.DrawDoorwaysGpuMesh(mFlaskCork, where, viewProjection, Surface(white, {.34f, .22f, .13f, 1}, .01f, false));
            glows.push_back({{j.P.x, j.P.y + .55f * FlaskTall, j.P.z}, 1.5f + .25f * breath, {1.f, .22f, .26f, .42f + .16f * breath}});
        }
        if (!glowTexture) return;
        for (const auto& g : glows)
        {
            XMVECTOR n = XMVectorSet(eye.x - g.At.x, eye.y - g.At.y, eye.z - g.At.z, 0);
            if (XMVectorGetX(XMVector3Length(n)) < 1e-3f) continue;
            n = XMVector3Normalize(n);
            XMVECTOR x = XMVector3Cross(XMVectorSet(0, 1, 0, 0), n);
            x = XMVectorGetX(XMVector3Length(x)) < 1e-3f ? XMVectorSet(1, 0, 0, 0) : XMVector3Normalize(x);
            const XMVECTOR y = XMVector3Cross(n, x);
            XMMATRIX m = XMMatrixIdentity();
            m.r[0] = x * g.Size; m.r[1] = y * g.Size; m.r[2] = n; m.r[3] = XMVectorSet(g.At.x, g.At.y, g.At.z, 1);
            Material light = Surface(glowTexture, g.Color, 1, true);
            light.ReceiveFog = false;
            renderer.DrawDoorwaysGpuMesh(mQuad, m, viewProjection, light);
        }
    }

    std::vector<std::string> Wayside::BrokenIds() const
    {
        std::vector<std::string> ids;
        for (const auto& j : mJars) if (j.Broken) ids.push_back(j.Id);
        return ids;
    }

    std::vector<std::string> Wayside::LeftIds() const
    {
        std::vector<std::string> ids;
        for (const auto& j : mJars) if (j.Left) ids.push_back(j.Id);
        return ids;
    }

    void Wayside::Restore(const std::vector<std::string>& broken, const std::vector<std::string>& left)
    {
        for (auto& j : mJars)
        {
            j.Broken = std::find(broken.begin(), broken.end(), j.Id) != broken.end();
            j.Left = j.Broken && j.Potion && std::find(left.begin(), left.end(), j.Id) != left.end();
        }
        mShards.clear();
    }
}
