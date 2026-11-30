#include "AscentSouls.h"

#include "DoorwaysLoading.h"
#include "DoorwaysRuntimeScene.h"
#include "DoorwaysWalkableSurfaceQuery.h"
#include "EaglesAscent.h"
#include "GameConstants.h"
#include "NyxaraSouls.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <deque>
#include <unordered_set>

namespace CaucasianEagle
{
    using namespace Doorways;
    using namespace DirectX;

    namespace
    {
        constexpr float BodyRadius = .35f, BodyHeight = 1.6f;   // hers: the room where one hangs, for her to stand in
        constexpr float TopCell = .35f;                          // m: a tower's top gone over in cells this wide
        constexpr float TopStep = .35f;                          // m up or down at most between two cells she walks across
        constexpr float TopOut = 3.f;                            // m past its stair's round: as far as a top is gone over
        constexpr float TowerApart = .9f;                        // m at least between two on a tower's top (where it is big enough)
        constexpr float RingAcross = 4.5f;                       // m at most off a ring's middle line (its way: 7.8 m to each side)
        constexpr float RingShift = 7.f;                         // m along it, each try further, where the first place will not do
        constexpr float GapClear = 6.f;                          // m clear of a gap's ends
        constexpr float CityStep = 2.f;                          // m between the places tried along a city's ways up
        constexpr float CityApart = 6.f;                         // m at least between two in a city

        // the same number for the same words (as the jars have it): the same places every time
        float Hash(const std::string& s, unsigned salt)
        {
            unsigned h = 2166136261u ^ (salt * 16777619u);
            for (const char c : s) { h ^= static_cast<unsigned char>(c); h *= 16777619u; }
            h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
            return static_cast<float>(h >> 8) / 16777216.f;
        }

        float Apart2(const XMFLOAT3& a, const XMFLOAT3& b)
        {
            const float dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
            return dx * dx + dy * dy + dz * dz;
        }

        // n of 'found', spread out: the first the nearest 'from', each next the furthest from all those chosen; none
        // nearer another than 'least'
        std::vector<size_t> Spread(const std::vector<XMFLOAT3>& found, size_t n, const XMFLOAT3& from, float least)
        {
            std::vector<size_t> chosen;
            if (found.empty() || n == 0) return chosen;
            size_t first = 0;
            for (size_t i = 1; i < found.size(); ++i)
                if (Apart2(found[i], from) < Apart2(found[first], from)) first = i;
            chosen.push_back(first);
            std::vector<float> nearest(found.size(), 1e30f);
            while (chosen.size() < n)
            {
                const XMFLOAT3& last = found[chosen.back()];
                size_t pick = 0; float most = -1;
                for (size_t i = 0; i < found.size(); ++i)
                {
                    nearest[i] = (std::min)(nearest[i], Apart2(found[i], last));
                    if (nearest[i] > most) { most = nearest[i]; pick = i; }
                }
                if (most < least * least) break;
                chosen.push_back(pick);
            }
            return chosen;
        }
    }

    void AscentSouls::Lay(const DoorwaysRuntimeScene& scene, const EaglesAscent& map)
    {
        mPlaces.clear(); Report.clear(); Asked = 0;
        // walkable ground between lo and hi; room there for her to stand
        const auto ground = [&](float x, float z, float lo, float hi, float& y)
        {
            const auto hit = QueryDoorwaysRuntimeSceneWalkableGroundInHeightRange(scene, x, z, lo, hi);
            if (!hit.Hit) return false;
            y = hit.GroundY;
            return true;
        };
        const auto room = [&](float x, float y, float z) { return !IsDoorwaysRuntimeSceneBlockedForPlayer(scene, {x, y + .05f, z}, BodyRadius, BodyHeight); };
        const auto add = [&](const std::string& id, const XMFLOAT3& foot, int where, int of)
        {
            Place pl;
            pl.Id = id; pl.P = {foot.x, foot.y + Hover, foot.z}; pl.Where = where; pl.Of = of;
            mPlaces.push_back(pl);
        };

        // ---- the towers' tops: the floor round each gone over in cells; of those she can walk to from where its stair
        // comes out (across cells, none a step of more than TopStep from the next), TowerSouls spread over it
        for (size_t k = 0; k < map.TowerStairs.size(); ++k)
        {
            Doorways::LoadingTick();   // (the loading screen lives through this: DoorwaysLoading.h)
            const auto& t = map.TowerStairs[k];
            const std::string name = "tower" + std::to_string(k);
            Asked += TowerSouls;
            float headY = 0;
            if (!ground(t.TopAt.x, t.TopAt.z, t.TopAt.y - .6f, t.TopAt.y + .6f, headY)) { Report.push_back(name + "\t0\tno_floor_at_its_top"); continue; }
            const float out = t.R + TopOut;
            const int n = static_cast<int>(std::ceil(out / TopCell)), side = 2 * n + 1;
            const auto cellX = [&](int i) { return t.X + static_cast<float>(i - n) * TopCell; };
            const auto cellZ = [&](int j) { return t.Z + static_cast<float>(j - n) * TopCell; };
            std::vector<float> floorY(static_cast<size_t>(side) * static_cast<size_t>(side), -1e9f);
            for (int j = 0; j < side; ++j)
                for (int i = 0; i < side; ++i)
                {
                    const float x = cellX(i), z = cellZ(j);
                    if (std::hypot(x - t.X, z - t.Z) > out) continue;
                    float y = 0;
                    if (ground(x, z, headY - .6f, headY + .6f, y) && room(x, y, z)) floorY[static_cast<size_t>(j * side + i)] = y;
                }
            // (from the fit cell nearest the stair's head: its own may have a rail beside it)
            int start = -1; float best = 1.2f * 1.2f;
            for (int j = 0; j < side; ++j)
                for (int i = 0; i < side; ++i)
                {
                    if (floorY[static_cast<size_t>(j * side + i)] < -1e8f) continue;
                    const float dx = cellX(i) - t.TopAt.x, dz = cellZ(j) - t.TopAt.z;
                    if (dx * dx + dz * dz < best) { best = dx * dx + dz * dz; start = j * side + i; }
                }
            if (start < 0) { Report.push_back(name + "\t0\tno_room_at_its_stairs_head"); continue; }
            std::vector<char> seen(floorY.size(), 0);
            std::deque<int> todo{start};
            seen[static_cast<size_t>(start)] = 1;
            std::vector<XMFLOAT3> found;
            while (!todo.empty())
            {
                const int c = todo.front(); todo.pop_front();
                const int i = c % side, j = c / side;
                const float y = floorY[static_cast<size_t>(c)];
                found.push_back({cellX(i), y, cellZ(j)});
                const int steps[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
                for (const auto& s : steps)
                {
                    const int a = i + s[0], b = j + s[1];
                    if (a < 0 || b < 0 || a >= side || b >= side) continue;
                    const int d = b * side + a;
                    if (seen[static_cast<size_t>(d)] || floorY[static_cast<size_t>(d)] < -1e8f || std::abs(floorY[static_cast<size_t>(d)] - y) > TopStep) continue;
                    seen[static_cast<size_t>(d)] = 1;
                    todo.push_back(d);
                }
            }
            // (the fire towers' tops, inside their crowns, are small, 3 to 4 square metres: there they stand closer)
            std::vector<size_t> chosen; float apart = TowerApart;
            for (const float least : {TowerApart, .75f, .6f, .45f})
            {
                apart = least;
                chosen = Spread(found, TowerSouls, {t.TopAt.x, headY, t.TopAt.z}, least);
                if (static_cast<int>(chosen.size()) >= TowerSouls) break;
            }
            for (size_t i = 0; i < chosen.size(); ++i) add(name + "." + std::to_string(i), found[chosen[i]], Tower, static_cast<int>(k));
            char apartText[32]; std::snprintf(apartText, sizeof apartText, "%.2f", apart);
            Report.push_back(name + "\t" + std::to_string(chosen.size()) + "\tfloor_cells=" + std::to_string(found.size()) + "\tapart_m=" + apartText + "\t" + t.Style);
        }

        // ---- the rings: evenly along each, a little give each way, across its way; where that will not do (no ground,
        // no room, a gap), further along or back, nearer its middle
        for (size_t r = 0; r < map.Rings().size() && r < 3; ++r)
        {
            Doorways::LoadingTick();   // (the loading screen lives through this: DoorwaysLoading.h)
            const auto& line = map.Rings()[r];
            const int want = RingSouls[r];
            Asked += want;
            if (line.size() < 2) { Report.push_back("ring" + std::to_string(r) + "\t0\tno_line"); continue; }
            std::vector<float> run(line.size(), 0.f);
            for (size_t i = 1; i < line.size(); ++i) run[i] = run[i - 1] + std::sqrt(Apart2(line[i], line[i - 1]));
            const float length = run.back();
            int placed = 0;
            for (int i = 0; i < want; ++i)
            {
                const std::string id = "ring" + std::to_string(r) + "." + std::to_string(i);
                const float wish = (static_cast<float>(i) + .5f + (Hash(id, 1) - .5f) * .6f) * length / static_cast<float>(want);
                const float across = (Hash(id, 2) * 2 - 1) * RingAcross;
                bool done = false;
                for (int attempt = 0; attempt < 13 && !done; ++attempt)
                {
                    const float along = std::clamp(wish + static_cast<float>((attempt + 1) / 2) * RingShift * (attempt % 2 ? 1.f : -1.f), 0.f, length);
                    const size_t s = (std::min)(line.size() - 2, static_cast<size_t>(std::upper_bound(run.begin(), run.end(), along) - run.begin()) - 1);
                    const float piece = (std::max)(1e-3f, run[s + 1] - run[s]), u = std::clamp((along - run[s]) / piece, 0.f, 1.f);
                    const XMFLOAT3& a = line[s];
                    const XMFLOAT3& b = line[s + 1];
                    const float px = a.x + (b.x - a.x) * u, py = a.y + (b.y - a.y) * u, pz = a.z + (b.z - a.z) * u;
                    const float dx = b.x - a.x, dz = b.z - a.z, flat = (std::max)(1e-3f, std::hypot(dx, dz));
                    const float rx = dz / flat, rz = -dx / flat;
                    for (const float o : {across, across * .5f, 0.f})
                    {
                        const float x = px + rx * o, z = pz + rz * o;
                        bool gap = false;
                        for (const auto& g : map.RingGaps)
                            if (g.Ring == static_cast<int>(r) && std::hypot(x - g.P.x, z - g.P.z) < g.Width * .5f + GapClear) gap = true;
                        float y = 0;
                        if (gap || !ground(x, z, py - 3.f, py + 3.f, y) || !room(x, y, z)) continue;
                        add(id, {x, y, z}, Ring, static_cast<int>(r));
                        ++placed; done = true;
                        break;
                    }
                }
            }
            Report.push_back("ring" + std::to_string(r) + "\t" + std::to_string(placed) + "\tof\t" + std::to_string(want) + "\tlength=" + std::to_string(static_cast<int>(length)));
        }

        // ---- the cities: along both its ways up (its streets, flights and terraces) every CityStep m where she can stand;
        // CitySouls of those spread over it, the first by the street where the ring comes through it
        for (size_t c = 0; c < map.CliffCities.size(); ++c)
        {
            Doorways::LoadingTick();   // (the loading screen lives through this: DoorwaysLoading.h)
            const auto& city = map.CliffCities[c];
            const std::string name = "city" + std::to_string(c);
            Asked += CitySouls;
            std::vector<XMFLOAT3> found;
            for (const auto& walk : map.CityWalks)
            {
                if (walk.City != city.Ring) continue;
                for (size_t i = 1; i < walk.P.size(); ++i)
                {
                    const XMFLOAT3& a = walk.P[i - 1];
                    const XMFLOAT3& b = walk.P[i];
                    const int pieces = (std::max)(1, static_cast<int>(std::sqrt(Apart2(a, b)) / CityStep));
                    for (int k = 0; k < pieces; ++k)
                    {
                        const float u = static_cast<float>(k) / static_cast<float>(pieces);
                        const float x = a.x + (b.x - a.x) * u, y0 = a.y + (b.y - a.y) * u, z = a.z + (b.z - a.z) * u;
                        float y = 0;
                        if (ground(x, z, y0 - 1.5f, y0 + 1.5f, y) && room(x, y, z)) found.push_back({x, y, z});
                    }
                }
            }
            const auto chosen = Spread(found, CitySouls, city.P, CityApart);
            for (size_t i = 0; i < chosen.size(); ++i) add(name + "." + std::to_string(i), found[chosen[i]], City, static_cast<int>(c));
            Report.push_back(name + "\t" + std::to_string(chosen.size()) + "\tplaces_tried_fit=" + std::to_string(found.size()) + "\t" + city.Style);
        }
        mLaid = true;
    }

    std::vector<int> AscentSouls::Touch(const XMFLOAT3& from, const XMFLOAT3& to, float reach, float below, float above)
    {
        std::vector<int> taken;
        const float dx = to.x - from.x, dy = to.y - from.y, dz = to.z - from.z, length = std::sqrt(dx * dx + dy * dy + dz * dz);
        if (length > Jump) return taken;   // (she was put elsewhere: she did not go there)
        const int steps = (std::max)(1, static_cast<int>(std::ceil(length / .25f)));
        const float box = length + reach + 1;
        for (size_t i = 0; i < mPlaces.size(); ++i)
        {
            Place& pl = mPlaces[i];
            if (pl.Taken || std::abs(pl.P.x - to.x) > box || std::abs(pl.P.z - to.z) > box || std::abs(pl.P.y - to.y) > box + below + above) continue;
            for (int k = 0; k <= steps; ++k)
            {
                const float u = static_cast<float>(k) / static_cast<float>(steps);
                const float x = from.x + dx * u, y = from.y + dy * u, z = from.z + dz * u;
                if (std::hypot(pl.P.x - x, pl.P.z - z) <= reach && pl.P.y >= y - below && pl.P.y <= y + above)
                {
                    pl.Taken = true;
                    taken.push_back(static_cast<int>(i));
                    break;
                }
            }
        }
        return taken;
    }

    void AscentSouls::Show(NyxaraSouls& souls, const XMFLOAT3& her, const XMFLOAT3& eye, int element)
    {
        const float in = StandNear * StandNear, away = (StandNear + 15) * (StandNear + 15), seen = BeaconFar * BeaconFar;
        for (auto& pl : mPlaces)
        {
            if (pl.Taken) continue;
            const float d = Apart2(pl.P, her);
            if (pl.Key < 0 && d < in) pl.Key = souls.Stand(pl.P, element);
            else if (pl.Key >= 0 && d > away) { souls.Unstand(pl.Key); pl.Key = -1; }
            if (pl.Key < 0 && Apart2(pl.P, eye) < seen) souls.Beacon(pl.P, element);
        }
    }

    std::vector<std::string> AscentSouls::TakenIds() const
    {
        std::vector<std::string> ids;
        for (const auto& pl : mPlaces) if (pl.Taken) ids.push_back(pl.Id);
        return ids;
    }

    void AscentSouls::Restore(const std::vector<std::string>& taken, NyxaraSouls& souls)
    {
        const std::unordered_set<std::string> named(taken.begin(), taken.end());
        for (auto& pl : mPlaces)
        {
            pl.Taken = named.count(pl.Id) > 0;
            if (pl.Taken && pl.Key >= 0) { souls.Unstand(pl.Key); pl.Key = -1; }
        }
    }

    int AscentSouls::Left() const
    {
        return static_cast<int>(std::count_if(mPlaces.begin(), mPlaces.end(), [](const Place& pl) { return !pl.Taken; }));
    }
}
