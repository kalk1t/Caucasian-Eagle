#ifndef NOMINMAX
#define NOMINMAX   // (std::min and std::max, not windows.h's macros)
#endif
#include "CityFolk.h"

#include "DoorwaysAsset/DoorwaysDMeshLoader.h"
#include "DoorwaysMaterialRuntime.h"
#include "DoorwaysRuntimePathResolver.h"
#include "DoorwaysRuntimeScene.h"
#include "DoorwaysWalkableSurfaceQuery.h"
#include "Renderer.h"
#include "WorldState.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <sstream>

using namespace DirectX;

namespace CaucasianEagle
{
    using namespace Doorways;

    namespace
    {
        constexpr float Pi = 3.14159265f;
        const char* const Kinds[CityFolk::KindCount] = {"WindMason", "WindWater", "WindElder", "WindGuard", "WindTrader",
                                                        "FireSmith", "FirePorter", "FireMistress", "FireGuard", "FireSmelter",
                                                        "FrostCarver", "FrostTrader", "FrostKeeper", "FrostGuard", "FrostHauler"};
        const char* const Roles[CityFolk::RoleCount] = {"guard", "carrier", "worker", "seller", "head"};
        constexpr int TownFolk = 9;
        // A city's nine: its kind among its people's five (0 the worker's: the mason, the smith, the ice carver; 1 the
        // carrier's: the water carrier, the coal porter, the fur trader; 2 the head; 3 the guard; 4 the fifth: the wool trader
        // a seller and a carrier, the smelter a worker, the ice hauler a carrier) and its role. The workers first (they take
        // the houses' fronts), the head last (it goes to them).
        struct Who { int Of = 0, Role = 0; };
        Who Nine(int style, int i)
        {
            switch (i)
            {
            case 0: case 1: return {0, CityFolk::Worker};
            case 2: return {4, style == 0 ? CityFolk::Seller : style == 1 ? CityFolk::Worker : CityFolk::Carrier};
            case 3: return {1, CityFolk::Carrier};
            case 4: return {1, CityFolk::Carrier};
            case 5: return {4, style == 1 ? CityFolk::Worker : CityFolk::Carrier};
            case 6: case 7: return {3, CityFolk::Guard};
            default: return {2, CityFolk::Head};
            }
        }
        float Wrap(float a) { return std::remainder(a, 2 * Pi); }
        float Ease(float t) { t = std::clamp(t, 0.f, 1.f); return t * t * (3 - 2 * t); }
        float Toward(float dt, float rate) { return 1 - std::exp(-rate * dt); }
        float Flat(const XMFLOAT3& a, const XMFLOAT3& b) { return std::hypot(a.x - b.x, a.z - b.z); }
        float YawTo(const XMFLOAT3& from, const XMFLOAT3& to) { return std::atan2(to.x - from.x, to.z - from.z); }
        float ToSegment(float x, float z, const XMFLOAT3& a, const XMFLOAT3& b)
        {
            const float ax = b.x - a.x, az = b.z - a.z, l2 = ax * ax + az * az;
            const float t = l2 > 1e-6f ? std::clamp(((x - a.x) * ax + (z - a.z) * az) / l2, 0.f, 1.f) : 0.f;
            return std::hypot(x - (a.x + ax * t), z - (a.z + az * t));
        }
        void Sample(const std::vector<float>& m, int frames, float fps, int joints, float t, float* out)
        {
            const float f = std::clamp(t * fps, 0.f, static_cast<float>(frames - 1));
            const int i = std::min(static_cast<int>(f), frames - 1), k = std::min(i + 1, frames - 1);
            const float w = f - static_cast<float>(i);
            const size_t n = static_cast<size_t>(joints) * 12;
            const float* a = m.data() + static_cast<size_t>(i) * n;
            const float* b = m.data() + static_cast<size_t>(k) * n;
            for (size_t q = 0; q < n; ++q) out[q] = a[q] + (b[q] - a[q]) * w;
        }
    }

    const char* CityFolk::KindName(int kind) { return kind >= 0 && kind < KindCount ? Kinds[kind] : "?"; }
    const char* CityFolk::RoleName(int role) { return role >= 0 && role < RoleCount ? Roles[role] : "?"; }

    bool CityFolk::Load(Renderer& renderer, std::string& error)
    {
        mModels.clear(); mModels.resize(KindCount);
        int loaded = 0;
        for (int k = 0; k < KindCount; ++k)
        {
            std::string why;
            if (LoadKind(renderer, k, why)) ++loaded;
            else if (!why.empty() && error.empty()) error = std::string(Kinds[k]) + ": " + why;
        }
        mLoaded = loaded > 0;
        return true;
    }

    bool CityFolk::LoadKind(Renderer& renderer, int kind, std::string& error)
    {
        const auto root = ResolveDoorwaysRuntimePath("assets/Compiled/People");
        const std::string base = Kinds[kind];
        Model& m = mModels[static_cast<size_t>(kind)];
        if (!std::filesystem::exists(root / (base + ".dmesh")) || !std::filesystem::exists(root / (base + ".folk"))) return false;   // (not made)
        DoorwaysLoadedDMesh mesh;
        if (!LoadDoorwaysDMesh(root / (base + ".dmesh"), mesh, &error)) return false;
        if (mesh.Vertices.empty()) { error = "no vertices"; return false; }
        if (!renderer.CreateDoorwaysGpuMeshFromLoadedDMesh(mesh, m.Mesh, &error)) return false;
        m.Slots = 1;
        for (const auto& part : m.Mesh.Submeshes) m.Slots = std::max(m.Slots, static_cast<size_t>(part.MaterialIndex) + 1);
        for (int t = 0; t < 2; ++t)
        {
            const auto path = root / (base + (t ? "Normal.png" : "BaseColor.png"));
            if (!std::filesystem::exists(path)) { if (t) continue; error = "no " + path.filename().string(); return false; }
            DoorwaysTextureLoadDesc desc;
            desc.Path = path;
            desc.Semantic = t ? DoorwaysMaterialTextureSemantic::Normal : DoorwaysMaterialTextureSemantic::BaseColor;
            desc.GenerateMips = true;
            DoorwaysTextureLoadResult result;
            if (!renderer.LoadDoorwaysTexture(desc, result, &error)) return false;
            (t ? m.Normal : m.Texture) = result.SRV;
        }
        // its moves (art/people/bake_people.py)
        std::ifstream in(root / (base + ".folk"), std::ios::binary);
        char magic[4] = {};
        std::uint32_t version = 0, joints = 0, clips = 0;
        in.read(magic, 4);
        in.read(reinterpret_cast<char*>(&version), 4); in.read(reinterpret_cast<char*>(&joints), 4); in.read(reinterpret_cast<char*>(&clips), 4);
        in.read(reinterpret_cast<char*>(&m.Foot), 4); in.read(reinterpret_cast<char*>(&m.Height), 4); in.read(reinterpret_cast<char*>(&m.Facing), 4);
        if (!in || std::memcmp(magic, "FOLK", 4) != 0 || version != 1 || joints == 0 || joints > DoorwaysMaxGpuSkinningJoints || clips == 0 || clips > 64)
        { error = base + ".folk: not a townsperson's moves"; return false; }
        m.Joints = static_cast<int>(joints);
        for (std::uint32_t c = 0; c < clips; ++c)
        {
            char name[25] = {};
            std::uint32_t frames = 0, flags = 0;
            Clip clip;
            in.read(name, 24); in.read(reinterpret_cast<char*>(&frames), 4); in.read(reinterpret_cast<char*>(&clip.Fps), 4);
            in.read(reinterpret_cast<char*>(&clip.Pace), 4); in.read(reinterpret_cast<char*>(&flags), 4);
            if (!in || frames < 2 || frames > 20000 || clip.Fps <= 0) { error = base + ".folk: a move cut short"; return false; }
            const std::string label = name;
            const auto colon = label.find(':');
            clip.Kind = label.substr(0, colon); clip.What = colon == std::string::npos ? label : label.substr(colon + 1);
            clip.Frames = static_cast<int>(frames); clip.Length = static_cast<float>(frames - 1) / clip.Fps; clip.Walk = (flags & 1u) != 0;
            clip.M.resize(static_cast<size_t>(frames) * joints * 12);
            in.read(reinterpret_cast<char*>(clip.M.data()), static_cast<std::streamsize>(clip.M.size() * sizeof(float)));
            if (!in) { error = base + ".folk: a move cut short"; return false; }
            m.Clips.push_back(std::move(clip));
        }
        int rigWalk = -1;
        for (int i = 0; i < static_cast<int>(m.Clips.size()); ++i)
        {
            const Clip& c = m.Clips[static_cast<size_t>(i)];
            // (its own Meshy walk when it is a walk to go about in: a cycle of 6 s at most, its feet at 0.5 m/s at least;
            // "walk slowly and look around" and the carrying walk are not: its rig's walk then)
            if (c.Kind == "walk") { if (c.What == "walk") rigWalk = i; else if (m.Walk < 0 && c.Pace >= .5f && c.Length <= 6.f) m.Walk = i; }
            else if (c.Kind == "work") m.Work.push_back(i);
            else if (c.Kind == "talk") m.Talk.push_back(i);
            else if (c.Kind == "idle") m.Rest.push_back(i);
            else if (c.Kind == "look") m.Look.push_back(i);
            else if (c.Kind == "bow") m.Bow.push_back(i);
        }
        if (m.Walk < 0) m.Walk = rigWalk;
        if (m.Walk < 0) { error = base + ".folk: no walk"; return false; }
        if (m.Rest.empty()) m.Rest = !m.Look.empty() ? m.Look : !m.Talk.empty() ? m.Talk : m.Work;
        if (m.Rest.empty()) { error = base + ".folk: no move to stand in"; return false; }
        m.Loaded = true;
        return true;
    }

    bool CityFolk::GroundAt(float x, float z, float nearY, float& y) const
    {
        if (!mScene) return false;
        const auto hit = QueryDoorwaysRuntimeSceneWalkableGroundInHeightRange(*mScene, x, z, nearY - 1.2f, nearY + .9f);
        if (!hit.Hit) return false;
        y = hit.GroundY;
        return true;
    }

    bool CityFolk::InHouse(int city, float x, float z, float margin) const
    {
        if (city < 0 || city >= static_cast<int>(mHouses.size())) return false;
        const auto& h = mHouses[static_cast<size_t>(city)];
        for (size_t i = 0; i + 4 < h.size(); i += 5)
        {
            const float dx = x - h[i], dz = z - h[i + 1], s = std::sin(h[i + 2]), c = std::cos(h[i + 2]);
            const float along = dx * s + dz * c, across = dx * c - dz * s;
            if (std::abs(across) < h[i + 3] + margin && std::abs(along) < h[i + 4] + margin) return true;
        }
        return false;
    }

    bool CityFolk::Clear(const Town& town, const XMFLOAT3& a, const XMFLOAT3& b) const
    {
        const float length = Flat(a, b);
        const int n = std::max(1, static_cast<int>(std::ceil(length / .5f)));
        float y = a.y;
        for (int i = 1; i <= n; ++i)
        {
            const float t = static_cast<float>(i) / static_cast<float>(n);
            const float x = a.x + (b.x - a.x) * t, z = a.z + (b.z - a.z) * t;
            float g = 0;
            if (!GroundAt(x, z, y, g) || std::abs(g - y) > .55f) return false;   // (no ground, or a wall or a drop between)
            if (InHouse(town.City, x, z, .2f)) return false;
            y = g;
        }
        return true;
    }

    float CityFolk::FromWalks(const Town& town, float x, float z) const
    {
        float best = 1e9f;
        for (const int w : town.Walks)
        {
            const auto& P = mWalkPoints[static_cast<size_t>(w)];
            for (size_t i = 0; i + 1 < P.size(); ++i) best = std::min(best, ToSegment(x, z, P[i], P[i + 1]));
        }
        return best;
    }

    std::vector<XMFLOAT3> CityFolk::Route(const Town& town, int fromWalk, int fromIndex, int toWalk, int toIndex) const
    {
        std::vector<XMFLOAT3> out;
        const auto& A = mWalkPoints[static_cast<size_t>(fromWalk)];
        if (fromWalk == toWalk)
        {
            const int step = toIndex >= fromIndex ? 1 : -1;
            for (int i = fromIndex;; i += step) { out.push_back(A[static_cast<size_t>(i)]); if (i == toIndex) break; }
            return out;
        }
        if (town.Street.empty() || town.Walks.size() < 2) return {};   // (its stairways not joined: not crossed)
        for (int i = fromIndex; i >= 0; --i) out.push_back(A[static_cast<size_t>(i)]);
        if (fromWalk == town.Walks[0]) out.insert(out.end(), town.Street.begin(), town.Street.end());
        else out.insert(out.end(), town.Street.rbegin(), town.Street.rend());
        const auto& B = mWalkPoints[static_cast<size_t>(toWalk)];
        for (int i = 0; i <= toIndex; ++i) out.push_back(B[static_cast<size_t>(i)]);
        return out;
    }

    void CityFolk::Place(const DoorwaysRuntimeScene& scene, const EaglesAscent& map)
    {
        mScene = &scene;
        mWalkPoints.clear();
        for (const auto& w : map.CityWalks) mWalkPoints.push_back(w.P);
        const auto houses = map.CityHouses();
        mHouses.assign(map.CliffCities.size(), {});
        for (const auto& h : houses)
            if (h.City >= 0 && h.City < static_cast<int>(mHouses.size()))
            {
                auto& v = mHouses[static_cast<size_t>(h.City)];
                v.insert(v.end(), {h.P.x, h.P.z, h.Yaw, h.HalfWidth, h.HalfDepth});
            }
        mTowns.clear(); mPeople.clear(); PlaceReport.clear();
        for (int c = 0; c < static_cast<int>(map.CliffCities.size()); ++c) PlaceTown(map, c, houses);
        for (auto& p : mPeople) Replan(p);
    }

    void CityFolk::PlaceTown(const EaglesAscent& map, int city, const std::vector<EaglesAscent::CityHouse>& houses)
    {
        const auto& cc = map.CliffCities[static_cast<size_t>(city)];
        mTowns.emplace_back();
        Town& town = mTowns.back();
        town.City = city; town.Style = cc.Tint();
        for (size_t w = 0; w < map.CityWalks.size(); ++w)
            if (map.CityWalks[w].City == city && map.CityWalks[w].P.size() >= 4) town.Walks.push_back(static_cast<int>(w));
        std::ostringstream report;
        report << "city\t" << city << "\t" << cc.Style << "\tstairways=" << town.Walks.size();
        if (town.Walks.empty() || cc.Ring < 0 || cc.Ring >= static_cast<int>(map.Rings().size()))
        { report << "\tno people (no stairways)"; PlaceReport.push_back(report.str()); return; }
        const auto& ring = map.Rings()[static_cast<size_t>(cc.Ring)];
        const auto nearestWay = [&](const XMFLOAT3& q)
        {
            size_t best = 0; float d = 1e30f;
            for (size_t i = 0; i < ring.size(); ++i) { const float e = Flat(ring[i], q); if (e < d) { d = e; best = i; } }
            return best;
        };
        // Its gates: beside each stairway's foot, watching the way
        std::vector<size_t> footWay;
        for (const int w : town.Walks)
        {
            const auto& W = mWalkPoints[static_cast<size_t>(w)];
            const XMFLOAT3 foot = W[0];
            const size_t k = nearestWay(foot);
            footWay.push_back(k);
            const XMFLOAT3 way = ring[k];
            const float l = std::max(.01f, Flat(way, foot)), ox = (way.x - foot.x) / l, oz = (way.z - foot.z) / l;
            const XMFLOAT3& a = ring[k > 0 ? k - 1 : k]; const XMFLOAT3& b = ring[std::min(k + 1, ring.size() - 1)];
            const float al = std::max(.01f, Flat(a, b)), ax = (b.x - a.x) / al, az = (b.z - a.z) / al;
            for (const float side : {1.6f, -1.6f, 2.4f, -2.4f, 3.2f, -3.2f})
            {
                XMFLOAT3 g{foot.x + oz * side + ox * .6f, foot.y, foot.z - ox * side + oz * .6f};
                float y = 0;
                if (!GroundAt(g.x, g.z, foot.y, y) || std::abs(y - foot.y) > .6f) continue;
                g.y = y;
                if (InHouse(city, g.x, g.z, .3f) || FromWalks(town, g.x, g.z) < .8f || !Clear(town, foot, g)) continue;
                town.Gates.push_back({g, std::atan2(ox, oz), w, 0, -1, -1});
                std::vector<XMFLOAT3> pace;
                for (const float along : {3.5f, -3.5f})
                {
                    XMFLOAT3 q{g.x + ax * along, g.y, g.z + az * along};
                    if (GroundAt(q.x, q.z, g.y, y) && std::abs(y - g.y) < .6f) { q.y = y; if (Clear(town, g, q) && FromWalks(town, q.x, q.z) > .6f) pace.push_back(q); }
                }
                town.Paces.push_back(pace);
                break;
            }
        }
        // The street: from the first stairway's foot to the way, along it, and up to the second's foot
        if (town.Walks.size() >= 2)
        {
            const auto& A = mWalkPoints[static_cast<size_t>(town.Walks[0])];
            const auto& B = mWalkPoints[static_cast<size_t>(town.Walks[1])];
            const size_t k0 = footWay[0], k1 = footWay[1];
            const size_t span = k0 > k1 ? k0 - k1 : k1 - k0;
            if (span < 80 && Clear(town, A[0], ring[k0]) && Clear(town, ring[k1], B[0]))
                for (size_t k = k0;; k = k1 > k0 ? k + 1 : k - 1) { town.Street.push_back(ring[k]); if (k == k1) break; }
        }
        // The houses' fronts (or else their sides): a worker's place before one, facing it (and a seller's, facing out), on
        // its terrace and off the stairways. Reached when a clear line goes from it to a point of a stairway on its level
        // (within 30 m); one not reached is kept by a worker who stays there (the head does not go to it).
        int noGround = 0, inHouse = 0, onStair = 0, unreached = 0;
        for (size_t hi = 0; hi < houses.size(); ++hi)
        {
            const auto& h = houses[hi];
            if (h.City != city || h.HalfDepth <= 0) continue;
            const float fx = std::sin(h.Yaw), fz = std::cos(h.Yaw), rx = fz, rz = -fx;
            struct Try { float X, Z, Yaw; };
            std::vector<Try> tries;
            for (const float d : {1.f, 1.5f, .8f, 2.f}) tries.push_back({fx * (h.HalfDepth + d), fz * (h.HalfDepth + d), Wrap(h.Yaw + Pi)});
            for (const float d : {1.f, 1.5f})
            {
                tries.push_back({rx * (h.HalfWidth + d), rz * (h.HalfWidth + d), std::atan2(-rx, -rz)});
                tries.push_back({-rx * (h.HalfWidth + d), -rz * (h.HalfWidth + d), std::atan2(rx, rz)});
            }
            int why = 0;
            for (const Try& q : tries)
            {
                XMFLOAT3 s{h.P.x + q.X, h.P.y, h.P.z + q.Z};
                float y = 0;
                if (!GroundAt(s.x, s.z, h.P.y + .3f, y) || std::abs(y - h.P.y) > 1.f) { why = std::max(why, 1); continue; }
                s.y = y;
                if (InHouse(city, s.x, s.z, .25f)) { why = std::max(why, 2); continue; }
                if (FromWalks(town, s.x, s.z) < .8f) { why = std::max(why, 3); continue; }
                int bw = -1, bi = 0; float bd = 1e9f;
                for (const int w : town.Walks)
                {
                    const auto& W = mWalkPoints[static_cast<size_t>(w)];
                    for (size_t k = 0; k < W.size(); ++k)
                        if (std::abs(W[k].y - s.y) < 1.f) { const float e = Flat(W[k], s); if (e < bd) { bd = e; bw = w; bi = static_cast<int>(k); } }
                }
                if (bw < 0 || bd > 30.f || !Clear(town, s, mWalkPoints[static_cast<size_t>(bw)][static_cast<size_t>(bi)])) { bw = -1; bi = 0; ++unreached; }
                town.Works.push_back({s, q.Yaw, bw, bi, static_cast<int>(hi), -1});
                town.Doors.push_back({s, Wrap(q.Yaw + Pi), bw, bi, static_cast<int>(hi), -1});
                why = -1;
                break;
            }
            noGround += why == 1 ? 1 : 0; inHouse += why == 2 ? 1 : 0; onStair += why == 3 ? 1 : 0;
        }
        report << "\tno_place: no_ground=" << noGround << " in_house=" << inHouse << " on_stairway=" << onStair << "\tunreached=" << unreached;
        // spread over the city: each next one the farthest from those before (from the one nearest its middle)
        if (town.Works.size() > 2)
        {
            std::vector<size_t> order;
            std::vector<bool> used(town.Works.size(), false);
            size_t first = 0; float fd = 1e30f;
            for (size_t i = 0; i < town.Works.size(); ++i) { const float e = Flat(town.Works[i].P, cc.Middle); if (e < fd) { fd = e; first = i; } }
            order.push_back(first); used[first] = true;
            while (order.size() < town.Works.size())
            {
                size_t pick = 0; float far2 = -1;
                for (size_t i = 0; i < town.Works.size(); ++i)
                {
                    if (used[i]) continue;
                    float e = 1e30f;
                    for (const size_t o : order) e = std::min(e, Flat(town.Works[i].P, town.Works[o].P));
                    if (e > far2) { far2 = e; pick = i; }
                }
                order.push_back(pick); used[pick] = true;
            }
            std::vector<Spot> works, doors;
            for (const bool reached : {true, false})   // (the reached first: the head goes to those)
                for (const size_t o : order)
                    if ((town.Works[o].Walk >= 0) == reached) { works.push_back(town.Works[o]); doors.push_back(town.Doors[o]); }
            town.Works.swap(works); town.Doors.swap(doors);
        }
        // its nine
        const int firstPerson = static_cast<int>(mPeople.size());
        int guards = 0, carriers = 0;
        for (int i = 0; i < TownFolk; ++i)
        {
            const Who who = Nine(town.Style, i);
            const int kind = town.Style * 5 + who.Of;
            if (kind < 0 || kind >= KindCount || !mModels[static_cast<size_t>(kind)].Loaded) continue;
            Person p;
            p.Kind = kind; p.InTown = city; p.Role = who.Role;
            p.Seed = 0x9E3779B9u * static_cast<unsigned>(mPeople.size() + 7) ^ 0x85EBCA6Bu;
            for (int warm = 0; warm < 3; ++warm) Random(p);
            const int self = static_cast<int>(mPeople.size());
            if (p.Role == Worker || p.Role == Seller)
            {
                int s = -1;
                for (size_t k = 0; k < town.Works.size() && s < 0; ++k) if (town.Works[k].Taken == -1) s = static_cast<int>(k);
                if (s < 0) continue;
                Spot& spot = p.Role == Worker ? town.Works[static_cast<size_t>(s)] : town.Doors[static_cast<size_t>(s)];
                town.Works[static_cast<size_t>(s)].Taken = self; town.Doors[static_cast<size_t>(s)].Taken = self;
                p.AtSpot = s; p.P = spot.P; p.Yaw = spot.Yaw; p.Walk = spot.Walk; p.Index = spot.Index;
                town.Workers.push_back(self);
            }
            else if (p.Role == Guard)
            {
                if (guards >= static_cast<int>(town.Gates.size())) continue;
                const Spot& g = town.Gates[static_cast<size_t>(guards)];
                p.AtSpot = guards++; p.P = g.P; p.Yaw = g.Yaw; p.Walk = g.Walk; p.Index = 0;
            }
            else if (p.Role == Carrier)
            {
                const int w = town.Walks[static_cast<size_t>(carriers % static_cast<int>(town.Walks.size()))];
                const auto& W = mWalkPoints[static_cast<size_t>(w)];
                const bool top = (carriers / static_cast<int>(town.Walks.size())) % 2 == 1;
                ++carriers;
                p.Walk = w; p.Index = top ? static_cast<int>(W.size()) - 1 : 0; p.Dir = top ? -1 : 1;
                p.P = W[static_cast<size_t>(p.Index)];
                p.Yaw = YawTo(p.P, W[static_cast<size_t>(std::clamp(p.Index + p.Dir, 0, static_cast<int>(W.size()) - 1))]);
            }
            else
            {
                const int w = town.Walks[0];
                const auto& W = mWalkPoints[static_cast<size_t>(w)];
                p.Walk = w; p.Index = static_cast<int>(W.size()) / 2; p.P = W[static_cast<size_t>(p.Index)];
                p.Yaw = YawTo(p.P, W[static_cast<size_t>(p.Index) + 1]);
            }
            p.Ground = p.P.y;
            p.Palette.JointCount = static_cast<size_t>(mModels[static_cast<size_t>(kind)].Joints);
            mPeople.push_back(std::move(p));
        }
        int byRole[RoleCount] = {};
        for (int i = firstPerson; i < static_cast<int>(mPeople.size()); ++i) ++byRole[mPeople[static_cast<size_t>(i)].Role];
        report << "\thouses=" << (mHouses[static_cast<size_t>(city)].size() / 5) << "\tfronts=" << town.Works.size() << "\tgates=" << town.Gates.size()
               << "\tstreet=" << (town.Street.empty() ? "no" : "yes") << "\tpeople=" << (static_cast<int>(mPeople.size()) - firstPerson);
        for (int r = 0; r < RoleCount; ++r) report << "\t" << Roles[r] << "=" << byRole[r];
        PlaceReport.push_back(report.str());
    }

    float CityFolk::Random(Person& p) const
    {
        p.Seed = p.Seed * 1664525u + 1013904223u;
        return static_cast<float>(p.Seed >> 8) * (1.f / 16777216.f);
    }

    int CityFolk::Pick(Person& p, const std::vector<int>& clips) const
    {
        if (clips.empty()) return -1;
        return clips[std::min(clips.size() - 1, static_cast<size_t>(Random(p) * static_cast<float>(clips.size())))];
    }

    void CityFolk::Replan(Person& p)
    {
        p.Plan.clear(); p.At = 0; p.Point = 0; p.Begun = false; p.StepClock = 0;
        Town& town = mTowns[static_cast<size_t>(p.InTown)];
        switch (p.Role)
        {
        case Guard: PlanGuard(p, town); break;
        case Carrier: PlanCarrier(p, town); break;
        case Head: PlanHead(p, town); break;
        default: PlanWorker(p, town); break;
        }
        if (p.Plan.empty())
        {   // (nothing it can do: it stands a while)
            Step rest; rest.Do = Play; rest.Clip = mModels[static_cast<size_t>(p.Kind)].Rest[0]; rest.For = 4;
            p.Plan.push_back(rest);
        }
        ++p.Rounds;
    }

    void CityFolk::PlanGuard(Person& p, Town& town)
    {
        const Model& m = mModels[static_cast<size_t>(p.Kind)];
        const Spot& g = town.Gates[static_cast<size_t>(p.AtSpot)];
        const auto play = [&](int clip, int times, float seconds)
        { if (clip < 0) return; Step s; s.Do = Play; s.Clip = clip; s.Times = times; s.For = seconds; p.Plan.push_back(s); };
        Step turn; turn.Do = TurnTo; turn.Yaw = g.Yaw; p.Plan.push_back(turn);
        play(Pick(p, m.Look.empty() ? m.Rest : m.Look), 1, 0);
        play(Pick(p, m.Rest), 0, 3 + 4 * Random(p));
        play(Pick(p, m.Look.empty() ? m.Rest : m.Look), 1, 0);
        const auto& pace = town.Paces[static_cast<size_t>(p.AtSpot)];
        if (!pace.empty() && Random(p) < .45f)
        {   // (a few steps along the way and back)
            Step out; out.Do = WalkTo; out.Path = {pace[std::min(pace.size() - 1, static_cast<size_t>(Random(p) * static_cast<float>(pace.size())))]};
            p.Plan.push_back(out);
            play(Pick(p, m.Look.empty() ? m.Rest : m.Look), 1, 0);
            Step back; back.Do = WalkTo; back.Path = {g.P}; p.Plan.push_back(back);
            p.Plan.push_back(turn);
        }
    }

    void CityFolk::PlanCarrier(Person& p, Town&)
    {
        const Model& m = mModels[static_cast<size_t>(p.Kind)];
        const auto& W = mWalkPoints[static_cast<size_t>(p.Walk)];
        const int last = static_cast<int>(W.size()) - 1;
        if (p.Index >= last) p.Dir = -1;
        if (p.Index <= 0) p.Dir = 1;
        const int to = std::clamp(p.Index + p.Dir * (3 + static_cast<int>(Random(p) * 4.f)), 0, last);
        Step walk; walk.Do = WalkTo;
        for (int i = p.Index + p.Dir;; i += p.Dir) { walk.Path.push_back(W[static_cast<size_t>(i)]); if (i == to) break; }
        p.Plan.push_back(walk);
        p.Index = to;
        // at the stop: one of its moves (to set down, pick up, talk, rest, look about)
        std::vector<int> any;
        for (const auto* list : {&m.Work, &m.Talk, &m.Rest, &m.Look}) any.insert(any.end(), list->begin(), list->end());
        Step stop; stop.Do = Play; stop.Clip = Pick(p, any);
        const bool work = std::find(m.Work.begin(), m.Work.end(), stop.Clip) != m.Work.end();
        stop.Times = work ? 1 + static_cast<int>(Random(p) * 2.f) : 1;
        if (stop.Clip >= 0) p.Plan.push_back(stop);
        if (to == last || to == 0)
        {   // (at either end a longer rest, and back)
            Step rest; rest.Do = Play; rest.Clip = Pick(p, m.Rest); rest.For = 4 + 4 * Random(p);
            p.Plan.push_back(rest);
            p.Dir = -p.Dir;
        }
    }

    void CityFolk::PlanWorker(Person& p, Town& town)
    {
        const Model& m = mModels[static_cast<size_t>(p.Kind)];
        const bool seller = p.Role == Seller;
        auto& spots = seller ? town.Doors : town.Works;
        // now and then to another house (a worker), by the stairways
        if (!seller && p.Rounds > 0 && p.Rounds % 3 == 0 && spots[static_cast<size_t>(p.AtSpot)].Walk >= 0)
        {
            const Spot& from = spots[static_cast<size_t>(p.AtSpot)];
            const int n = static_cast<int>(spots.size());
            const int startAt = static_cast<int>(Random(p) * static_cast<float>(n));
            for (int k = 0; k < n; ++k)
            {
                const int s = (startAt + k) % n;
                if (s == p.AtSpot || town.Works[static_cast<size_t>(s)].Taken != -1 || town.Works[static_cast<size_t>(s)].Walk < 0) continue;
                const Spot& to = spots[static_cast<size_t>(s)];
                auto route = Route(town, from.Walk, from.Index, to.Walk, to.Index);
                if (route.empty()) continue;
                route.push_back(to.P);
                Step walk; walk.Do = WalkTo; walk.Path = std::move(route); p.Plan.push_back(walk);
                const int self = static_cast<int>(&p - mPeople.data());
                town.Works[static_cast<size_t>(p.AtSpot)].Taken = town.Doors[static_cast<size_t>(p.AtSpot)].Taken = -1;
                town.Works[static_cast<size_t>(s)].Taken = town.Doors[static_cast<size_t>(s)].Taken = self;
                p.AtSpot = s; p.Walk = to.Walk; p.Index = to.Index;
                break;
            }
        }
        const Spot& here = spots[static_cast<size_t>(p.AtSpot)];
        Step turn; turn.Do = TurnTo; turn.Yaw = here.Yaw; p.Plan.push_back(turn);
        const auto play = [&](int clip, int times, float seconds)
        { if (clip < 0) return; Step s; s.Do = Play; s.Clip = clip; s.Times = times; s.For = seconds; p.Plan.push_back(s); };
        if (seller)
        {
            play(Pick(p, m.Talk.empty() ? m.Rest : m.Talk), 1, 0);
            play(Pick(p, m.Rest), 0, 3 + 3 * Random(p));
            play(Pick(p, m.Talk.empty() ? m.Rest : m.Talk), 1, 0);
            if (!m.Work.empty() && Random(p) < .5f) play(Pick(p, m.Work), 1, 0);
            return;
        }
        const auto& work = m.Work.empty() ? m.Rest : m.Work;
        play(Pick(p, work), 2 + static_cast<int>(Random(p) * 3.f), 0);
        play(Pick(p, m.Rest), 0, 2 + 3 * Random(p));
        play(Pick(p, work), 2 + static_cast<int>(Random(p) * 2.f), 0);
        if (Random(p) < .35f) play(Pick(p, m.Look.empty() ? m.Rest : m.Look), 1, 0);
    }

    void CityFolk::PlanHead(Person& p, Town& town)
    {
        const Model& m = mModels[static_cast<size_t>(p.Kind)];
        const auto play = [&](int clip, int times, float seconds, int with)
        { if (clip < 0) return; Step s; s.Do = Play; s.Clip = clip; s.Times = times; s.For = seconds; s.With = with; p.Plan.push_back(s); };
        const int n = static_cast<int>(town.Workers.size());
        for (int k = 0; k < n; ++k)
        {
            const int who = town.Workers[static_cast<size_t>((p.Visit + k) % n)];
            const Person& w = mPeople[static_cast<size_t>(who)];
            if (!w.Plan.empty() && w.At < w.Plan.size() && w.Plan[w.At].Do == WalkTo) continue;   // (on its way: another)
            const Spot& s = (w.Role == Seller ? town.Doors : town.Works)[static_cast<size_t>(w.AtSpot)];
            if (s.Walk < 0) continue;   // (its place not reached by the stairways)
            auto route = Route(town, p.Walk, p.Index, s.Walk, s.Index);
            if (route.empty()) continue;
            const XMFLOAT3& by = mWalkPoints[static_cast<size_t>(s.Walk)][static_cast<size_t>(s.Index)];
            const float l = std::max(.01f, Flat(by, s.P));
            const float step = std::min(1.3f, l * .8f);
            const XMFLOAT3 meet{s.P.x + (by.x - s.P.x) / l * step, s.P.y, s.P.z + (by.z - s.P.z) / l * step};
            route.push_back(meet);
            Step walk; walk.Do = WalkTo; walk.Path = std::move(route); p.Plan.push_back(walk);
            Step turn; turn.Do = TurnTo; turn.Yaw = YawTo(meet, s.P); p.Plan.push_back(turn);
            const auto& talk = m.Talk.empty() ? m.Rest : m.Talk;
            play(Pick(p, talk), 1, 0, who);
            play(Pick(p, talk), 1, 0, who);
            play(Pick(p, m.Rest), 0, 1.5f + 2 * Random(p), -1);
            p.Visit = (p.Visit + k + 1) % n;
            p.Walk = s.Walk; p.Index = s.Index;
            return;
        }
        // (no one to go to: along its stairway a little, and a rest)
        const auto& W = mWalkPoints[static_cast<size_t>(p.Walk)];
        const int to = std::clamp(p.Index + (Random(p) < .5f ? -4 : 4), 0, static_cast<int>(W.size()) - 1);
        if (to != p.Index)
        {
            Step walk; walk.Do = WalkTo; walk.Path = Route(town, p.Walk, p.Index, p.Walk, to); p.Plan.push_back(walk);
            p.Index = to;
        }
        play(Pick(p, m.Rest), 0, 5, -1);
    }

    void CityFolk::Start(Person& p, int clip, float fade, bool loop)
    {
        if (clip < 0) return;
        if (p.Now == clip && loop && p.Loop) return;   // (already going on)
        p.Was = p.Now; p.WasT = p.NowT; p.Now = clip; p.NowT = 0; p.Fade = p.Was >= 0 ? 0.f : 1e9f; p.FadeFor = fade; p.Loop = loop; p.Rate = 1;
        ++p.Clips;
    }

    void CityFolk::Next(Person& p)
    {
        ++p.At; p.Point = 0; p.Begun = false; p.StepClock = 0;
        if (p.At >= p.Plan.size()) Replan(p);
    }

    void CityFolk::Move(size_t person, const WorldState& world, float dt)
    {
        Person& p = mPeople[person];
        const Model& m = mModels[static_cast<size_t>(p.Kind)];
        const XMFLOAT3& her = world.MainPlayer.Position;
        const float toHer = Flat(her, p.P);
        p.MetAgo += dt;
        // her near: it stops, turns to her (and bows, one who knows how)
        if (!p.Meeting && toHer < MeetRange && std::abs(her.y - p.Ground) < 3.f && p.MetAgo > MeetAgain)
        {
            p.Meeting = true; p.MeetClock = 0; p.Bowed = false;
            Start(p, Pick(p, m.Rest), .35f, true);
        }
        float turnTo = p.Yaw; bool turning = false;
        if (p.Meeting)
        {
            p.MeetClock += dt;
            turnTo = YawTo(p.P, her); turning = true;
            const float err = std::abs(Wrap(turnTo - p.Yaw));
            if (!p.Bowed && err < .35f && !m.Bow.empty() && p.Role != Guard) { Start(p, Pick(p, m.Bow), .3f, false); p.Bowed = true; }
            if (p.Bowed && !p.Loop && p.NowT >= m.Clips[static_cast<size_t>(p.Now)].Length) Start(p, Pick(p, m.Rest), .35f, true);
            if ((p.MeetClock > 3.5f && toHer > MeetRange + 1.5f) || p.MeetClock > 9.f)
            {
                p.Meeting = false; p.MetAgo = 0; p.Begun = false;   // (back to what it was doing: its step begun again)
                if (p.At < p.Plan.size() && p.Plan[p.At].Do == Play) p.StepClock = 0;
            }
        }
        else if (p.Listening >= 0)
        {   // a head talks to it: turned to it, standing
            const Person& h = mPeople[static_cast<size_t>(p.Listening)];
            const bool still = h.At < h.Plan.size() && h.Plan[h.At].With == static_cast<int>(person) && !h.Meeting;
            if (still)
            {
                turnTo = YawTo(p.P, h.P); turning = true;
                if (p.Now < 0 || std::find(m.Rest.begin(), m.Rest.end(), p.Now) == m.Rest.end()) Start(p, Pick(p, m.Rest), .4f, true);
            }
            else { p.Listening = -1; p.Begun = false; }
        }
        else if (p.At < p.Plan.size())
        {
            Step& s = p.Plan[p.At];
            if (s.Do == WalkTo)
            {
                if (!p.Begun) { Start(p, m.Walk, .3f, true); p.Begun = true; }
                if (p.Point >= s.Path.size()) Next(p);
                else
                {
                    const XMFLOAT3& target = s.Path[p.Point];
                    if (Flat(target, p.P) < .3f) { if (++p.Point >= s.Path.size()) Next(p); }
                    else
                    {
                        turnTo = YawTo(p.P, target); turning = true;
                        const float err = Wrap(turnTo - p.Yaw);
                        const Clip& walk = m.Clips[static_cast<size_t>(m.Walk)];
                        const float pace = walk.Pace > .4f ? std::min(walk.Pace, 1.9f) : 1.3f;   // (its feet's own pace: no sliding)
                        float speed = pace * std::clamp(std::cos(err), .15f, 1.f);
                        // (she in its way: it waits)
                        if (toHer < .9f && ((her.x - p.P.x) * std::sin(p.Yaw) + (her.z - p.P.z) * std::cos(p.Yaw)) > 0) speed = 0;
                        p.P.x += std::sin(p.Yaw) * speed * dt; p.P.z += std::cos(p.Yaw) * speed * dt;
                        p.Walked += speed * dt; p.Speed = speed;
                        p.Rate = std::clamp(speed / pace, .4f, 1.1f);
                    }
                }
            }
            else if (s.Do == TurnTo)
            {
                if (!p.Begun) { Start(p, Pick(p, m.Rest), .3f, true); p.Begun = true; }
                turnTo = s.Yaw; turning = true;
                if (std::abs(Wrap(s.Yaw - p.Yaw)) < .05f) { p.Yaw = s.Yaw; Next(p); }
            }
            else
            {
                if (!p.Begun)
                {
                    // (a head's talk to one gone from its place: not given)
                    if (s.With >= 0 && Flat(mPeople[static_cast<size_t>(s.With)].P, p.P) > 3.2f) { Next(p); }
                    else { Start(p, s.Clip, .3f, s.For > 0); p.TimesLeft = std::max(1, s.Times); p.Begun = true; p.StepClock = 0; }
                }
                if (p.Begun && p.At < p.Plan.size() && p.Plan[p.At].Do == Play)
                {
                    const Step& now = p.Plan[p.At];
                    p.StepClock += dt;
                    if (now.With >= 0)
                    {
                        Person& w = mPeople[static_cast<size_t>(now.With)];
                        if (!w.Meeting) w.Listening = static_cast<int>(person);
                    }
                    const Clip& c = m.Clips[static_cast<size_t>(p.Now)];
                    if (now.For > 0) { if (p.StepClock >= now.For) Next(p); }
                    else if (p.NowT >= c.Length)
                    {
                        if (--p.TimesLeft > 0) Start(p, now.Clip, .25f, false);
                        else Next(p);
                    }
                }
            }
        }
        if (turning)
        {
            const float rate = p.Meeting || p.Listening >= 0 ? 4.f : 3.5f;
            const float err = Wrap(turnTo - p.Yaw);
            p.Yaw = Wrap(p.Yaw + std::clamp(err, -rate * dt, rate * dt));
        }
        if (!turning || p.Speed <= 0 || p.Plan.empty() || p.At >= p.Plan.size() || p.Plan[p.At].Do != WalkTo) p.Speed = 0;
        // on the ground where it stands (its stairs' steps smoothed)
        float y = 0;
        if (GroundAt(p.P.x, p.P.z, p.Ground, y)) p.Ground += (y - p.Ground) * Toward(dt, 14.f);
        p.P.y = p.Ground;
        // its moves' clocks
        if (p.Now >= 0)
        {
            const Clip& c = m.Clips[static_cast<size_t>(p.Now)];
            const bool walking = p.Now == m.Walk;
            p.NowT += dt * (walking ? p.Rate : 1.f);
            if (p.NowT >= c.Length && p.Loop)
            {
                if (c.Walk) p.NowT = std::fmod(p.NowT, c.Length);   // (a walk's cycle: seamless)
                else { p.Was = p.Now; p.WasT = c.Length; p.NowT -= c.Length; p.Fade = 0; p.FadeFor = .25f; }
            }
            else if (!p.Loop) p.NowT = std::min(p.NowT, c.Length);
        }
        if (p.Was >= 0) p.WasT = std::min(p.WasT + dt, m.Clips[static_cast<size_t>(p.Was)].Length);
        p.Fade += dt;
    }

    void CityFolk::Pose(Person& p)
    {
        const Model& m = mModels[static_cast<size_t>(p.Kind)];
        if (p.Now < 0) return;
        static float a[DoorwaysMaxGpuSkinningJoints * 12], b[DoorwaysMaxGpuSkinningJoints * 12];
        const int J = m.Joints;
        const Clip& now = m.Clips[static_cast<size_t>(p.Now)];
        Sample(now.M, now.Frames, now.Fps, J, p.NowT, a);
        if (p.Was >= 0 && p.Fade < p.FadeFor)
        {
            const Clip& was = m.Clips[static_cast<size_t>(p.Was)];
            Sample(was.M, was.Frames, was.Fps, J, p.WasT, b);
            const float w = Ease(p.Fade / p.FadeFor);
            for (size_t q = 0; q < static_cast<size_t>(J) * 12; ++q) a[q] = b[q] + (a[q] - b[q]) * w;
        }
        for (int j = 0; j < J; ++j)
        {
            const float* r = a + static_cast<size_t>(j) * 12;
            p.Palette.FinalSkinningMatrices[j] = XMFLOAT4X4(r[0], r[1], r[2], 0, r[3], r[4], r[5], 0, r[6], r[7], r[8], 0, r[9], r[10], r[11], 1);
        }
        p.Palette.JointCount = static_cast<size_t>(J);
        XMStoreFloat4x4(&p.World, XMMatrixTranslation(0, -m.Foot, 0) * XMMatrixRotationY(p.Yaw - m.Facing) * XMMatrixTranslation(p.P.x, p.Ground, p.P.z));
        p.Posed = true;
    }

    void CityFolk::Update(const WorldState& world, const EaglesAscent& map, float dt)
    {
        if (!mLoaded || !world.RuntimeScene) return;
        mScene = world.RuntimeScene;
        if (!mPlaced) { Place(*world.RuntimeScene, map); mPlaced = true; }
        const XMFLOAT3& her = world.MainPlayer.Position;
        dt = std::clamp(dt, 0.f, .1f);
        for (size_t i = 0; i < mPeople.size(); ++i)
        {
            Person& p = mPeople[i];
            p.Awake = Flat(p.P, her) < WakeRange;
            if (!p.Awake) continue;
            Move(i, world, dt);
            Pose(p);
        }
    }

    void CityFolk::Draw(Renderer& renderer, const XMFLOAT3& eye, const XMMATRIX& viewProjection)
    {
        Drawn = 0;
        if (!mPlaced) return;
        for (const Person& p : mPeople)
        {
            if (!p.Awake || !p.Posed) continue;
            const float dx = p.P.x - eye.x, dy = p.Ground - eye.y, dz = p.P.z - eye.z;
            const float d2 = dx * dx + dy * dy + dz * dz;
            if (d2 > DrawRange * DrawRange) continue;
            const XMVECTOR c = XMVector4Transform(XMVectorSet(p.P.x, p.Ground + .9f, p.P.z, 1), viewProjection);
            const float w = XMVectorGetW(c);
            if (d2 > 9.f && (w < .1f || std::abs(XMVectorGetX(c) / w) > 1.4f || std::abs(XMVectorGetY(c) / w) > 1.6f)) continue;
            const Model& model = mModels[static_cast<size_t>(p.Kind)];
            Material m{};
            m.Diffuse = {1, 1, 1, 1}; m.DiffuseMap = model.Texture.Get(); m.NormalMap = model.Normal.Get();
            m.TexTransform = {1, 1, 0, 0}; m.MetallicFactor = 0; m.RoughnessFactor = .8f;
            m.SpecularColor = {0, 0, 0, 0}; m.DoubleSided = true;
            renderer.DrawDoorwaysGpuMeshSkinned(model.Mesh, XMLoadFloat4x4(&p.World), viewProjection, p.Palette, m);
            ++Drawn;
        }
        if (Drawn) renderer.BindDoorwaysSkinningDisabled();
    }

    void CityFolk::DrawShadows(Renderer& renderer, const XMFLOAT3& eye, const XMMATRIX& lightViewProjection)
    {
        Shadowed = 0;
        if (!mPlaced) return;
        for (const Person& p : mPeople)
        {
            if (!p.Awake || !p.Posed) continue;
            const float dx = p.P.x - eye.x, dy = p.Ground - eye.y, dz = p.P.z - eye.z;
            if (dx * dx + dy * dy + dz * dz > ShadowRange * ShadowRange) continue;
            const Model& model = mModels[static_cast<size_t>(p.Kind)];
            Material m{};
            m.DiffuseMap = model.Texture.Get(); m.TexTransform = {1, 1, 0, 0}; m.DoubleSided = true;
            const std::vector<Material> materials(model.Slots, m);
            if (renderer.DrawDoorwaysGpuMeshSkinnedShadow(model.Mesh, XMLoadFloat4x4(&p.World), lightViewProjection, p.Palette, materials) > 0) ++Shadowed;
        }
        if (Shadowed) renderer.BindDoorwaysSkinningDisabled();
    }

    CityFolk::Seen CityFolk::Look(int person) const
    {
        Seen s;
        if (person < 0 || person >= static_cast<int>(mPeople.size())) return s;
        const Person& p = mPeople[static_cast<size_t>(person)];
        const Model& m = mModels[static_cast<size_t>(p.Kind)];
        s.Kind = p.Kind; s.City = p.InTown; s.Role = p.Role; s.P = {p.P.x, p.Ground, p.P.z}; s.Yaw = p.Yaw;
        if (p.Now >= 0) s.Clip = m.Clips[static_cast<size_t>(p.Now)].Kind + ":" + m.Clips[static_cast<size_t>(p.Now)].What;
        s.Meeting = p.Meeting;
        s.Walking = !p.Meeting && p.Listening < 0 && p.At < p.Plan.size() && p.Plan[p.At].Do == WalkTo;
        s.Walked = p.Walked; s.Clips = p.Clips; s.MetAgo = p.MetAgo;
        return s;
    }
}
