#ifndef NOMINMAX
#define NOMINMAX
#endif
#include "AscentMap.h"

#include "DoorwaysRuntimePathResolver.h"
#include "DoorwaysUiFontMetrics.h"
#include "HudAtlas.h"
#include "Renderer.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>

using namespace DirectX;

namespace CaucasianEagle
{
    namespace
    {
        constexpr const char* MapPicture = "assets/ui/Map/AscentMap.jpg";
        constexpr const char* MapExtent = "assets/ui/Map/AscentMap.txt";
        constexpr float PanelWidth = 318;       // layout units: the panel at the right
        constexpr float Tiny = 1.55f, Small = 1.9f, Name = 2.4f;
        constexpr Color Sea{24 / 255.f, 46 / 255.f, 64 / 255.f, 1};   // (the picture's own edge: build_ascent_map.py's deep sea at 0.7)
        constexpr Color WayGold{1.f, .80f, .38f, 1}, RingLine{.93f, .90f, .78f, 1}, CaveLine{.86f, .42f, .26f, 1};
        constexpr Color PathLine{.80f, .95f, .62f, 1};   // (the walk paths between the rings, 2026-12-01: a footpath's dashes)
        constexpr Color GroupRed{.92f, .30f, .26f, 1}, CaveOrange{1.f, .58f, .24f, 1};
        // the cliff cities' and the stables' colours (2026-11-28): the winds' (the first ring's grey stone), fire's, frost's
        constexpr Color CityTints[3] = {{.95f, .88f, .70f, 1}, {1.f, .52f, .24f, 1}, {.64f, .87f, 1.f, 1}};
        Color CityTint(int i) { return CityTints[std::clamp(i, 0, 2)]; }
        constexpr Color PinGold{1.f, .90f, .64f, 1};   // (her pin and the line to it: Palette::GoldLight)

        // The radar's glass, as parts of its rim's radius. The rim's art (HudArt::MapRim) is a gold ring 0.956 to 1 of
        // its radius with a dark line and a shadow inside it; drawn twice more in black, smaller, it makes a dark bezel
        // from 0.866 to 0.956 (measured on the atlas: at least 0.9 opaque all the way). The picture is drawn out to the
        // bezel's middle, where its stepped edge (a texel or two) is hidden; lines and signs end at the bezel's inner edge.
        // (AscentMap::RadarSeen, the bezel's inner edge, and RadarOnRim, its middle, are the header's.)
        constexpr float RadarBezel[2] = {.957f, .915f}, RadarPicture = .911f;
        constexpr float RadarRowPixels = 1.7f;   // a strip of the picture is the whole texel rows nearest under this height

        // a line kept inside a rectangle (Liang-Barsky); false: none of it is
        bool ClipLine(float& x0, float& y0, float& x1, float& y1, float l, float t, float r, float b)
        {
            const float dx = x1 - x0, dy = y1 - y0;
            float u0 = 0, u1 = 1;
            const float p[4] = {-dx, dx, -dy, dy}, q[4] = {x0 - l, r - x0, y0 - t, b - y0};
            for (int i = 0; i < 4; ++i)
            {
                if (std::abs(p[i]) < 1e-6f) { if (q[i] < 0) return false; continue; }
                const float u = q[i] / p[i];
                if (p[i] < 0) u0 = (std::max)(u0, u); else u1 = (std::min)(u1, u);
                if (u0 > u1) return false;
            }
            const float ax = x0 + dx * u0, ay = y0 + dy * u0, bx = x0 + dx * u1, by = y0 + dy * u1;
            x0 = ax; y0 = ay; x1 = bx; y1 = by;
            return true;
        }

        std::wstring Metres(float m)
        {
            const int v = static_cast<int>(std::lround(m));
            std::wstring s = std::to_wstring(std::abs(v));
            for (int i = static_cast<int>(s.size()) - 3; i > 0; i -= 3) s.insert(static_cast<size_t>(i), L",");
            return (v < 0 ? L"-" : L"") + s + L" m";
        }
    }

    bool AscentMap::Load(Renderer& renderer, std::string& error)
    {
        if (mPicture) return true;
        std::ifstream file(Doorways::ResolveDoorwaysRuntimePath(MapExtent));
        std::string line; bool extent = false;
        while (std::getline(file, line))
        {
            std::istringstream in(line); std::string tag; in >> tag;
            if (tag == "EXTENT") extent = static_cast<bool>(in >> mX0 >> mX1 >> mZ0 >> mZ1);
        }
        if (!extent || mX1 <= mX0 || mZ1 <= mZ0) { error = std::string("the mountain's map is missing or damaged: ") + MapExtent; return false; }
        unsigned width = 0, height = 0;
        if (!renderer.LoadUiTexture(MapPicture, mPicture, width, height)) { error = std::string("the mountain's map picture is missing: ") + MapPicture; return false; }
        mW = static_cast<float>(width); mH = static_cast<float>(height);
        return true;
    }

    float AscentMap::FitScale() const
    {   // the whole picture in the map's area
        return (std::min)(mAreaW / (mX1 - mX0), mAreaH / (mZ1 - mZ0)) * .96f;
    }

    void AscentMap::Clamp()
    {
        mWantScale = std::clamp(mWantScale, FitScale(), MostScale());
        // the middle stays over the picture: at the fit it is the picture's middle
        const float halfW = mAreaW * .5f / mWantScale, halfH = mAreaH * .5f / mWantScale;
        const float mx = (mX0 + mX1) * .5f, mz = (mZ0 + mZ1) * .5f;
        // (taken out to the whole it stays in the middle; closer in, its edge may come halfway across the screen)
        const float keep = .9f - .45f * std::clamp((mWantScale / FitScale() - 1) / 1.5f, 0.f, 1.f);
        const float roomX = (std::max)(0.f, (mX1 - mX0) * .5f - halfW * keep), roomZ = (std::max)(0.f, (mZ1 - mZ0) * .5f - halfH * keep);
        mWantX = std::clamp(mWantX, mx - roomX, mx + roomX);
        mWantZ = std::clamp(mWantZ, mz - roomZ, mz + roomZ);
    }

    void AscentMap::Show(const XMFLOAT3& her)
    {
        if (!mPicture) return;   // (no picture, no extent: the game shows the mountain in 3D instead)
        Open = true; mDragging = false; mGoX = mGoZ = 0;
        mWantX = mCX = her.x; mWantZ = mCZ = her.z;
        mWantScale = mScale = .55f;   // (about 1.6 km of the mountain across a 1080 p screen's map: her surroundings)
        Clamp(); mCX = mWantX; mCZ = mWantZ; mScale = mWantScale;
    }

    void AscentMap::ShowAt(float x, float z, float span)
    {   // (its area is known once it has been updated: a test opens it, and again a few frames on)
        if (!mPicture) return;
        Open = true; mDragging = false; mGoX = mGoZ = 0;
        mWantX = mCX = x; mWantZ = mCZ = z;
        mWantScale = mScale = span > 0 ? (std::min)(mAreaW, mAreaH) / span : FitScale();
        Clamp(); mCX = mWantX; mCZ = mWantZ; mScale = mWantScale;
    }

    XMFLOAT2 AscentMap::ToScreen(float x, float z) const
    {
        return {mAreaX + mAreaW * .5f + (x - mCX) * mScale, mAreaY + mAreaH * .5f - (z - mCZ) * mScale};
    }

    XMFLOAT2 AscentMap::ToWorld(float sx, float sy) const
    {
        return {mCX + (sx - mAreaX - mAreaW * .5f) / mScale, mCZ - (sy - mAreaY - mAreaH * .5f) / mScale};
    }

    bool AscentMap::WorldAt(float sx, float sy, float& x, float& z) const
    {
        if (!Open || sx < mAreaX || sx >= mAreaX + mAreaW || sy < mAreaY || sy >= mAreaY + mAreaH) return false;
        const XMFLOAT2 w = ToWorld(sx, sy);
        if (w.x < mX0 || w.x > mX1 || w.y < mZ0 || w.y > mZ1) return false;
        x = w.x; z = w.y;
        return true;
    }

    void AscentMap::Update(float x, float y, bool down, bool click, float wheel, float keyX, float keyZ, float zoomKeys, bool home,
                           const XMFLOAT3& her, float realDt, float screenW, float screenH, float S)
    {
        if (!Open) return;
        mAreaX = 0; mAreaY = 0; mAreaW = (std::max)(100.f, screenW - PanelWidth * S); mAreaH = (std::max)(100.f, screenH);
        const bool over = x >= mAreaX && x < mAreaX + mAreaW && y >= mAreaY && y < mAreaY + mAreaH;
        mPointerX = x; mPointerY = y;
        // drag: the world point under the pointer stays under it
        if (click && over) { mDragging = true; mLastX = x; mLastY = y; mGoX = mGoZ = 0; }
        if (mDragging)
        {
            if (!down || x < 0) mDragging = false;
            else
            {
                const float dx = (x - mLastX) / mScale, dz = (y - mLastY) / mScale;
                mWantX -= dx; mWantZ += dz; mCX -= dx; mCZ += dz;
                if (realDt > 1e-4f)
                {
                    const float k = (std::min)(1.f, realDt * 16);
                    mGoX += (-dx / realDt - mGoX) * k; mGoZ += (dz / realDt - mGoZ) * k;
                }
                mLastX = x; mLastY = y;
            }
        }
        else if (std::abs(mGoX) + std::abs(mGoZ) > 1e-3f)
        {   // runs on after a drag, slowing
            mWantX += mGoX * realDt; mWantZ += mGoZ * realDt;
            const float keep = std::exp(-realDt * 4.5f);
            mGoX *= keep; mGoZ *= keep;
        }
        // the wheel (and + / -): closer or further about the pointer (about the middle without one)
        const float notches = wheel + zoomKeys * realDt * 4.f;
        if (notches != 0)
        {
            const float ax = over ? x : mAreaX + mAreaW * .5f, ay = over ? y : mAreaY + mAreaH * .5f;
            const float before = mWantScale;
            mWantScale = std::clamp(mWantScale * std::pow(1.3f, notches), FitScale(), MostScale());
            // the point under the pointer, as the wanted view has it, stays there
            const float px = mWantX + (ax - mAreaX - mAreaW * .5f) / before, pz = mWantZ - (ay - mAreaY - mAreaH * .5f) / before;
            mWantX = px - (ax - mAreaX - mAreaW * .5f) / mWantScale;
            mWantZ = pz + (ay - mAreaY - mAreaH * .5f) / mWantScale;
        }
        if (keyX != 0 || keyZ != 0) { const float speed = 700.f / mWantScale; mWantX += keyX * speed * realDt; mWantZ += keyZ * speed * realDt; mGoX = mGoZ = 0; }
        if (home) { mWantX = her.x; mWantZ = her.z; mGoX = mGoZ = 0; mWantScale = (std::max)(mWantScale, .55f); }
        Clamp();
        // shown: eased to what is wanted (the drag itself is followed at once)
        const float k = (std::min)(1.f, realDt * 12);
        mScale += (mWantScale - mScale) * k;
        if (!mDragging) { mCX += (mWantX - mCX) * k; mCZ += (mWantZ - mCZ) * k; }
    }

    void AscentMap::Draw(Ui& ui, const Data& d)
    {
        if (!Open) return;
        using namespace Palette;
        const float S = ui.S, W = ui.W, Hh = ui.H;
        mAreaW = (std::max)(100.f, W - PanelWidth * S); mAreaH = (std::max)(100.f, Hh);
        const float l = mAreaX, t = mAreaY, r = mAreaX + mAreaW, b = mAreaY + mAreaH;

        // ---- the picture
        ui.Rect(0, 0, W, Hh, Sea);
        if (mPicture)
        {   // the whole texels that cover the area, each where the lines over it have its place (the engine draws whole
            // texels: a part cut at the area's edge was up to half a texel off them, and swam as the map moved); what
            // of them is past the area's right edge is under the panel
            const XMFLOAT2 tl = ToWorld(l, t), br = ToWorld(r, b);   // (x left, z top) and (x right, z bottom)
            const float tx = (mX1 - mX0) / mW, tz = (mZ1 - mZ0) / mH;   // metres a texel
            const float u0 = std::clamp(std::floor((tl.x - mX0) / tx), 0.f, mW), u1 = std::clamp(std::ceil((br.x - mX0) / tx), 0.f, mW);
            const float v0 = std::clamp(std::floor((mZ1 - tl.y) / tz), 0.f, mH), v1 = std::clamp(std::ceil((mZ1 - br.y) / tz), 0.f, mH);
            if (u1 > u0 && v1 > v0)
            {
                const XMFLOAT2 from = ToScreen(mX0 + u0 * tx, mZ1 - v0 * tz), to = ToScreen(mX0 + u1 * tx, mZ1 - v1 * tz);
                ui.ImagePart(mPicture.Get(), {u0, v0, u1 - u0, v1 - v0}, from.x, from.y, to.x - from.x, to.y - from.y);
            }
            ui.Rect(r, 0, W - r, Hh, Sea);
        }

        // ---- lines: the rings, the walk paths between them, the caves, the way
        const auto path = [&](const std::vector<XMFLOAT3>& line, float thickness, Color c, float dash)
        {
            if (line.size() < 2) return;
            XMFLOAT2 a = ToScreen(line[0].x, line[0].z);
            float run = 0;
            for (size_t i = 1; i < line.size(); ++i)
            {
                const XMFLOAT2 q = ToScreen(line[i].x, line[i].z);
                const float len = std::hypot(q.x - a.x, q.y - a.y);
                if (len < 2.5f && i + 1 < line.size()) continue;   // (far out: many samples to a pixel)
                run += len;
                const bool on = dash <= 0 || std::fmod(run, dash * 2) < dash;
                float x0 = a.x, y0 = a.y, x1 = q.x, y1 = q.y;
                if (on && ClipLine(x0, y0, x1, y1, l, t, r, b)) ui.Line(x0, y0, x1, y1, thickness, c);
                a = q;
            }
        };
        if (d.Rings)
            for (const auto& ring : *d.Rings) { path(ring, 3.6f * S, Black.Fade(.35f), 0); path(ring, 1.6f * S, RingLine.Fade(.85f), 0); }
        for (const auto* walk : d.Paths)
            if (walk) { path(*walk, 3.f * S, Black.Fade(.45f), 0); path(*walk, 1.5f * S, PathLine.Fade(.95f), 3.5f * S); }
        if (d.Caves)
            for (const auto& cave : *d.Caves) { path(cave, 4.5f * S, Black.Fade(.45f), 0); path(cave, 2.6f * S, CaveLine.Fade(.9f), 4 * S); }
        if (d.Trail) { path(*d.Trail, 5.2f * S, Black.Fade(.5f), 0); path(*d.Trail, 2.6f * S, WayGold, 0); }

        // ---- the marks
        const float zoomed = std::clamp((mScale - FitScale()) / (.6f - FitScale() + 1e-4f), 0.f, 1.f);   // 0 the whole, 1 close
        const Mark* hover = nullptr; float hoverD = 18 * S;
        Mark pin;   // (her pin: what the pointer over it shows)
        if (d.Pinned)
        {   // a line of dashes from her to it, and its sign
            const XMFLOAT2 a = ToScreen(d.Her.x, d.Her.z), p = ToScreen(d.Pin.x, d.Pin.z);
            float x0 = a.x, y0 = a.y, x1 = p.x, y1 = p.y;
            if (ClipLine(x0, y0, x1, y1, l, t, r, b))
            {
                const float len = std::hypot(x1 - x0, y1 - y0), on = 9 * S, gap = 6 * S;
                // (the dashes counted from her, so that they stand still as the map is moved)
                const float lead = std::hypot(x0 - a.x, y0 - a.y);
                for (float at = -std::fmod(lead, on + gap); at < len; at += on + gap)
                {
                    const float f0 = (std::max)(0.f, at) / (std::max)(len, 1e-3f), f1 = (std::min)(len, at + on) / (std::max)(len, 1e-3f);
                    if (f1 <= f0) continue;
                    ui.Line(x0 + (x1 - x0) * f0, y0 + (y1 - y0) * f0, x0 + (x1 - x0) * f1, y0 + (y1 - y0) * f1, 3.6f * S, Black.Fade(.4f));
                    ui.Line(x0 + (x1 - x0) * f0, y0 + (y1 - y0) * f0, x0 + (x1 - x0) * f1, y0 + (y1 - y0) * f1, 1.8f * S, PinGold.Fade(.9f));
                }
            }
            if (p.x > l - 30 * S && p.x < r + 30 * S && p.y > t - 30 * S && p.y < b + 30 * S)
            {
                const float pulse = .5f + .5f * std::sin(ui.Time * 3.2f);
                ui.Icon(HudArt::Glow, p.x, p.y, (58 + 16 * pulse) * S, PinGold.Fade(.45f));
                ui.Icon(HudArt::Glow, p.x, p.y, 40 * S, Black.Fade(.7f));
                ui.Icon(HudArt::Marker, p.x, p.y, 34 * S, White);
                const float pd = std::hypot(p.x - mPointerX, p.y - mPointerY);
                if (mPointerX >= 0 && mPointerX < r && pd < hoverD)
                {
                    hoverD = pd; hover = &pin;
                    pin.Title = L"Her pin";
                    pin.Line = Metres(std::hypot(d.Pin.x - d.Her.x, d.Pin.z - d.Her.z)) + L" from her  -  a double click takes it off";
                }
            }
        }
        for (const auto& m : d.Marks)
        {
            const XMFLOAT2 p = ToScreen(m.P.x, m.P.z);
            if (p.x < l - 30 * S || p.x > r + 30 * S || p.y < t - 30 * S || p.y > b + 30 * S) continue;
            const float pd = std::hypot(p.x - mPointerX, p.y - mPointerY);
            if (mPointerX >= 0 && mPointerX < r && pd < hoverD) { hoverD = pd; hover = &m; }
            const auto sign = [&](const HudArt::Sprite& icon, float size, Color c)
            {
                ui.Icon(HudArt::Glow, p.x, p.y, size * 2.1f, Black.Fade(.75f));
                ui.Icon(icon, p.x, p.y, size, c);
            };
            switch (m.What)
            {
            case Nest: sign(HudArt::IconWings, 24 * S, Gold); break;
            case NestSaved:
                ui.Icon(HudArt::Glow, p.x, p.y, 70 * S, GoldLight.Fade(.35f + .15f * std::sin(ui.Time * 3)));
                sign(HudArt::IconWings, 28 * S, GoldLight); break;
            case Boss: sign(HudArt::IconSkull, 26 * S, Red); break;
            case BossBeaten: sign(HudArt::IconSkull, 20 * S, Dim); break;
            case Summit: sign(HudArt::IconMountain, 28 * S, White); break;
            case Start: sign(HudArt::IconAnchor, 22 * S, Moon); break;
            case City:
                ui.Icon(HudArt::Glow, p.x, p.y, 76 * S, CityTint(m.Count).Fade(.28f));
                sign(HudArt::IconFort, 30 * S, CityTint(m.Count)); break;
            case Stable: sign(HudArt::IconTower, 17 * S, CityTint(m.Count)); break;
            case Group: case CaveGroup:
            {
                const Color c = m.What == CaveGroup ? CaveOrange : GroupRed;
                const float rr = (4.5f + 1.2f * (std::min)(m.Count, 4)) * S * (.75f + .25f * zoomed);
                ui.Icon(HudArt::Glow, p.x, p.y, rr * 4.f, Black.Fade(.6f));
                ui.Icon(HudArt::Pip, p.x, p.y, rr * 2.f, c);
                if (zoomed > .35f && m.Count > 1) ui.Centered(std::to_wstring(m.Count), p.x + rr * 1.9f, p.y - rr * 2.4f, Tiny * S, c.Fade(zoomed));
                break;
            }
            }
            // names beside the nests when close enough
            if ((m.What == Nest || m.What == NestSaved || m.What == Summit) && zoomed > .25f)
                ui.Text(m.Title, p.x + 18 * S, p.y - 9 * S, Tiny * S, (m.What == Summit ? White : GoldLight).Fade(.85f * zoomed));
            if (m.What == City)      // (a city's name at any zoom: the owner looks for them)
            {
                ui.Text(m.Title, p.x + 23 * S + 1 * S, p.y - 10 * S + 1 * S, Small * S, Black.Fade(.8f));
                ui.Text(m.Title, p.x + 23 * S, p.y - 10 * S, Small * S, CityTint(m.Count));
            }
        }

        // ---- her: the way she faces, a ring that breathes
        {
            const XMFLOAT2 p = ToScreen(d.Her.x, d.Her.z);
            const XMFLOAT2 c{std::clamp(p.x, l + 16 * S, r - 16 * S), std::clamp(p.y, t + 16 * S, b - 16 * S)};
            const bool inside = c.x == p.x && c.y == p.y;
            const float pulse = .5f + .5f * std::sin(ui.Time * 3.2f);
            if (inside)
            {   // the camera's view as a pale wedge before her
                const float a0 = d.LookYaw - .45f, a1 = d.LookYaw + .45f, reach = 46 * S;
                ui.Line(p.x, p.y, p.x + std::sin(a0) * reach, p.y - std::cos(a0) * reach, 1.5f * S, Soul.Fade(.45f));
                ui.Line(p.x, p.y, p.x + std::sin(a1) * reach, p.y - std::cos(a1) * reach, 1.5f * S, Soul.Fade(.45f));
                ui.Icon(HudArt::Glow, p.x, p.y, (46 + 18 * pulse) * S, Soul.Fade(.45f));
                ui.Icon(HudArt::Glow, p.x, p.y, 30 * S, Black.Fade(.7f));
                ui.Icon(HudArt::IconArrow, p.x, p.y, 24 * S, White, d.HerYaw);
            }
            else ui.Icon(HudArt::IconChevron, c.x, c.y, 20 * S, Soul.Fade(.7f + .3f * pulse), std::atan2(p.x - c.x, -(p.y - c.y)));   // (off the map's edge: the way to her)
        }

        // ---- the pointer: what it is over
        if (mPointerX >= l && mPointerX < r && mPointerY >= t && mPointerY < b && !mDragging)
        {
            std::wstring title, line;
            if (hover) { title = hover->Title; line = hover->Line; }
            if (!title.empty())
            {
                const float w = (std::max)(ui.Width(title, Small * S), ui.Width(line, Tiny * S)) + 24 * S;
                const float h = ui.Height(Small * S) + (line.empty() ? 0 : ui.Height(Tiny * S) + 4 * S) + 16 * S;
                float x = mPointerX + 18 * S, y = mPointerY + 14 * S;
                if (x + w > r - 6 * S) x = mPointerX - 18 * S - w;
                if (y + h > b - 6 * S) y = mPointerY - 14 * S - h;
                ui.Nine(HudArt::Panel, x, y, w, h, White);
                ui.Text(title, x + 12 * S, y + 8 * S, Small * S, GoldLight);
                if (!line.empty()) ui.Text(line, x + 12 * S, y + 10 * S + ui.Height(Small * S), Tiny * S, Ink);
            }
        }

        // ---- the north, and the scale
        {
            const float x = l + 40 * S, y = t + 92 * S;
            ui.Icon(HudArt::Glow, x, y, 64 * S, Black.Fade(.55f));
            ui.Icon(HudArt::IconArrow, x, y + 4 * S, 22 * S, White, 0);
            ui.Centered(L"N", x, y - 32 * S, Small * S, White);
            // a round length that is 80 to 200 px long
            float metres = 10;
            for (const float step : {10.f, 20.f, 50.f, 100.f, 200.f, 250.f, 500.f, 1000.f, 2000.f}) { metres = step; if (step * mScale >= 80 * S) break; }
            const float len = metres * mScale, sx = l + 24 * S, sy = b - 34 * S;
            ui.Rect(sx - 8 * S, sy - 26 * S, len + 16 * S + 70 * S, 40 * S, Black.Fade(.5f));
            ui.Rect(sx, sy, len, 3 * S, White);
            ui.Rect(sx, sy - 6 * S, 2 * S, 9 * S, White); ui.Rect(sx + len - 2 * S, sy - 6 * S, 2 * S, 9 * S, White);
            ui.Text(metres >= 1000 ? std::to_wstring(static_cast<int>(metres / 1000)) + L" km" : std::to_wstring(static_cast<int>(metres)) + L" m", sx + len + 10 * S, sy - 12 * S, Tiny * S, Ink);
        }

        // ---- the title
        {
            ui.Sprite(HudArt::GradV, l, t, mAreaW, 74 * S, Black.Fade(.65f));
            ui.SpacedCentered(L"THE EAGLE'S ASCENT", l + mAreaW * .5f, t + 12 * S, Name * S, 4 * S, Gold);
            const std::wstring keys = L"Drag: move the map     Double click: her pin     Wheel: closer, further     Space: to her     Tab: the mountain in 3D     M: close";
            // (a narrow window: the line made smaller to fit the map's area)
            const float fit = (std::min)(1.f, (mAreaW - 24 * S) / (std::max)(1.f, ui.Width(keys, Tiny * S)));
            ui.Centered(keys, l + mAreaW * .5f, t + 44 * S, Tiny * S * fit, Ink);
        }

        // ---- the panel: where she is, what the pointer is over, her pin, what the signs mean
        {
            const float pw = PanelWidth * S, x = W - pw;
            ui.Rect(x, 0, pw, Hh, {.02f, .03f, .045f, .93f});
            ui.Rect(x, 0, 2 * S, Hh, Gold.Fade(.35f));
            // (all of it within the screen's height: in a low window, or with a large interface, it is drawn smaller; and
            // each part keeps its place whatever the one above it shows)
            constexpr float SignRows = 13;
            const float lineU = ui.Height(Tiny) + 7;
            const float tall = 22 + lineU + (ui.Height(Name) + 4) + lineU + (lineU + 10)        // her
                             + lineU + (ui.Height(Small) + 2) + lineU + (lineU + 14)            // under the pointer
                             + lineU + (ui.Height(Small) + 2) + (lineU + 14)                    // her pin
                             + (lineU + 2) + SignRows * (lineU + 3) + 10;                       // the signs
            const float P = S * (std::min)(1.f, Hh / (tall * S));
            const float pad = 18 * P;
            float y = 22 * P;
            const float line = ui.Height(Tiny * P) + 7 * P;
            ui.Spaced(L"NYXARA", x + pad, y, Tiny * P, 3 * P, Gold); y += line;
            ui.Text(Metres((std::max)(0.f, d.Her.y)) + L"  of  " + Metres(d.Summit), x + pad, y, Name * P, Ink); y += ui.Height(Name * P) + 4 * P;
            if (d.ZoneAt) ui.Text(d.ZoneAt(d.Her.y), x + pad, y, Tiny * P, Dim);
            y += line;
            ui.Text(d.Flying ? L"On her wings" : L"On foot", x + pad, y, Tiny * P, Dim); y += line + 10 * P;

            ui.Spaced(L"UNDER THE POINTER", x + pad, y, Tiny * P, 3 * P, Gold); y += line;
            if (mPointerX >= l && mPointerX < r && mPointerY >= t && mPointerY < b)
            {
                float at = y;
                const XMFLOAT2 w = ToWorld(mPointerX, mPointerY);
                const float h = d.Land ? d.Land(w.x, w.y) : -1e9f;
                if (h > -1e8f && h > 0) ui.Text(Metres(h) + L" high", x + pad, at, Small * P, Ink);
                else ui.Text(L"The sea", x + pad, at, Small * P, Moon);
                at += ui.Height(Small * P) + 2 * P;
                if (h > 0 && d.ZoneAt) { ui.Text(d.ZoneAt(h), x + pad, at, Tiny * P, Dim); at += line; }
                const float dist = std::hypot(w.x - d.Her.x, w.y - d.Her.z);
                ui.Text(Metres(dist) + L" from her", x + pad, at, Tiny * P, Dim);
            }
            else ui.Text(L"-", x + pad, y, Small * P, Faint);
            y += ui.Height(Small * P) + 2 * P + line + line + 14 * P;

            ui.Spaced(L"HER PIN", x + pad, y, Tiny * P, 3 * P, Gold); y += line;
            if (d.Pinned)
            {   // how far it is from her over the ground, and how much higher or lower its ground is than she
                const float rise = d.Pin.y - d.Her.y;
                ui.Text(Metres(std::hypot(d.Pin.x - d.Her.x, d.Pin.z - d.Her.z)) + L" from her", x + pad, y, Small * P, PinGold);
                ui.Text(std::abs(rise) < .5f ? std::wstring(L"As high as she is") : Metres(std::abs(rise)) + (rise > 0 ? L" higher than she is" : L" lower than she is"),
                        x + pad, y + ui.Height(Small * P) + 2 * P, Tiny * P, Dim);
            }
            else ui.Text(L"A double click on the map puts it", x + pad, y, Tiny * P, Dim);
            y += ui.Height(Small * P) + 2 * P + line + 14 * P;

            ui.Spaced(L"THE SIGNS", x + pad, y, Tiny * P, 3 * P, Gold); y += line + 2 * P;
            const auto legend = [&](const HudArt::Sprite* icon, Color c, const wchar_t* what, int kind)
            {
                const float cx = x + pad + 12 * P, cy = y + ui.Height(Tiny * P) * .5f;
                if (kind == 1) { ui.Rect(cx - 11 * P, cy - 2.5f * P, 22 * P, 5 * P, Black.Fade(.6f)); ui.Rect(cx - 11 * P, cy - 1.3f * P, 22 * P, 2.6f * P, c); }
                else if (kind == 2) { ui.Rect(cx - 11 * P, cy - 1 * P, 9 * P, 2.6f * P, c); ui.Rect(cx + 2 * P, cy - 1 * P, 9 * P, 2.6f * P, c); }
                else if (kind == 4)   // (a footpath: short dashes on a dark line)
                {
                    ui.Rect(cx - 11 * P, cy - 2 * P, 22 * P, 4 * P, Black.Fade(.55f));
                    for (int k = 0; k < 3; ++k) ui.Rect(cx - 11 * P + static_cast<float>(k) * 8 * P, cy - .9f * P, 5 * P, 1.8f * P, c);
                }
                else if (kind == 3) ui.Icon(HudArt::Pip, cx, cy, 12 * P, c);
                else if (icon) ui.Icon(*icon, cx, cy, 20 * P, c);
                ui.Text(what, x + pad + 32 * P, y, Tiny * P, Ink);
                y += line + 3 * P;
            };
            legend(&HudArt::IconArrow, White, L"Nyxara, the way she faces", 0);
            legend(&HudArt::Marker, White, L"Her pin: a double click", 0);
            legend(nullptr, WayGold, L"The way up", 1);
            legend(nullptr, RingLine, L"The rings round the mountain", 1);
            legend(nullptr, PathLine, L"Footpaths up between the rings", 4);
            legend(nullptr, CaveLine, L"Caves, under the rock", 2);
            legend(&HudArt::IconWings, Gold, L"Eagle Nest: H saves", 0);
            legend(&HudArt::IconSkull, Red, L"A boss", 0);
            legend(nullptr, GroupRed, L"Creatures waiting", 3);
            legend(nullptr, CaveOrange, L"Creatures in a cave", 3);
            legend(&HudArt::IconMountain, White, L"Amiran's summit", 0);
            legend(&HudArt::IconFort, CityTint(0), L"A city by a ring", 0);
            legend(&HudArt::IconTower, CityTint(0), L"A stable: a ring's horse", 0);
        }
    }

    void AscentMap::DrawRadar(Ui& ui, const Data& d, const Radar& rd)
    {
        using namespace Palette;
        mRadarDrawn = {};
        if (rd.R < 8 || rd.Reach < 1) return;
        const float S = rd.S, R = rd.R, cx = rd.X, cy = rd.Y;
        const float seen = R * RadarSeen, glass = R * RadarPicture, onRim = R * RadarOnRim;
        const float k = seen / rd.Reach;                                  // px a metre
        const float up = rd.NorthUp ? 0.f : d.LookYaw, c = std::cos(up), s = std::sin(up);
        mRadarDrawn.Up = up; mRadarDrawn.Scale = k;
        // a place of the world on the glass, px from its middle: what lies the way 'up' looks is above it
        const auto place = [&](float x, float z) { const float dx = x - d.Her.x, dz = z - d.Her.z; return XMFLOAT2{(dx * c - dz * s) * k, -(dx * s + dz * c) * k}; };

        ui.Sprite(HudArt::MapDisc, cx - R, cy - R, 2 * R, 2 * R, White);

        // ---- the picture: strips of whole texel rows, each as long as the glass is wide at its middle, turned with the
        // glass about the glass's middle; each has one more row toward the middle, under the next strip, so that no gap
        // between two turned strips can show. Past the picture's edge: the sea's colour.
        if (mPicture)
        {
            const float tx = (mX1 - mX0) / mW, tz = (mZ1 - mZ0) / mH;     // metres a texel
            const float qx = k * tx, qy = k * tz;                         // px a texel
            const float uh = (d.Her.x - mX0) / tx, vh = (mZ1 - d.Her.z) / tz;   // her, in texels (v down: south)
            const int rows = (std::max)(1, static_cast<int>(RadarRowPixels / qy));
            const float reachV = glass / qy;
            const int width = static_cast<int>(mW), height = static_cast<int>(mH);
            // a point of the picture's own frame (px east and south of her) on the screen
            const auto turned = [&](float mx, float my) { return XMFLOAT2{cx + mx * c + my * s, cy - mx * s + my * c}; };
            for (int v0 = static_cast<int>(std::floor((vh - reachV) / static_cast<float>(rows))) * rows; static_cast<float>(v0) < vh + reachV; v0 += rows)
            {
                const float ym = (static_cast<float>(v0) + static_cast<float>(rows) * .5f - vh) * qy;   // its middle, px south of her
                if (std::abs(ym) >= glass) continue;
                const float half = std::sqrt(glass * glass - ym * ym) / qx;                       // half the glass's width there, texels
                const int ua = static_cast<int>(std::lround(uh - half)), ub = static_cast<int>(std::lround(uh + half));
                const int va = ym < 0 ? v0 : v0 - 1, vb = ym < 0 ? v0 + rows + 1 : v0 + rows;
                if (ub <= ua) continue;
                const int ca = (std::max)(ua, 0), cb = (std::min)(ub, width), cva = (std::max)(va, 0), cvb = (std::min)(vb, height);
                if (ca != ua || cb != ub || cva != va || cvb != vb)
                {   // (the picture ends here: the sea under what is left of the strip)
                    const float my = (static_cast<float>(va + vb) * .5f - vh) * qy;
                    const XMFLOAT2 a = turned((static_cast<float>(ua) - uh) * qx, my), b = turned((static_cast<float>(ub) - uh) * qx, my);
                    ui.Line(a.x, a.y, b.x, b.y, static_cast<float>(vb - va) * qy, Sea);
                }
                if (cb <= ca || cvb <= cva) continue;
                const float w = static_cast<float>(cb - ca) * qx, h = static_cast<float>(cvb - cva) * qy;
                const XMFLOAT2 mid = turned((static_cast<float>(ca + cb) * .5f - uh) * qx, (static_cast<float>(cva + cvb) * .5f - vh) * qy);
                ui.ImagePart(mPicture.Get(), {static_cast<float>(ca), static_cast<float>(cva), static_cast<float>(cb - ca), static_cast<float>(cvb - cva)},
                             mid.x - w * .5f, mid.y - h * .5f, w, h, White, -up);
                ++mRadarDrawn.Rows;
            }
        }

        // ---- the lines: what of each is in the glass
        const auto piece = [&](const XMFLOAT2& a, const XMFLOAT2& b, float thickness, Color colour)
        {   // (the part of a to b within 'seen' of the middle)
            const float dx = b.x - a.x, dy = b.y - a.y, A = dx * dx + dy * dy;
            if (A < 1e-6f) return;
            const float B = a.x * dx + a.y * dy, C = a.x * a.x + a.y * a.y - seen * seen, D = B * B - A * C;
            if (D <= 0) return;
            const float root = std::sqrt(D), t0 = (std::max)(0.f, (-B - root) / A), t1 = (std::min)(1.f, (-B + root) / A);
            if (t1 <= t0) return;
            ui.Line(cx + a.x + dx * t0, cy + a.y + dy * t0, cx + a.x + dx * t1, cy + a.y + dy * t1, thickness, colour);
            ++mRadarDrawn.Lines;
        };
        const float box = rd.Reach * 1.02f;   // (metres: a piece wholly further than this from her east, west, north or south is not in the glass)
        const auto line = [&](const std::vector<XMFLOAT3>& points, float thickness, Color colour, float dash)
        {   // 'dash' > 0: that many metres drawn and as many left out by turns, counted from the line's start
            if (points.size() < 2) return;
            size_t from = 0; float run = 0; bool placed = false; XMFLOAT2 a{};
            for (size_t i = 1; i < points.size(); ++i)
            {
                const XMFLOAT3& p = points[from]; const XMFLOAT3& q = points[i];
                const bool last = i + 1 == points.size();
                const bool out = ((std::min)(p.x, q.x) - d.Her.x > box) || (d.Her.x - (std::max)(p.x, q.x) > box) || ((std::min)(p.z, q.z) - d.Her.z > box) || (d.Her.z - (std::max)(p.z, q.z) > box);
                const float metres = std::hypot(q.x - p.x, q.z - p.z);
                if (out) { run += metres; from = i; placed = false; continue; }
                if (metres * k < 2.5f && !last) continue;   // (several samples to a few pixels: one piece of them)
                if (!placed) a = place(p.x, p.z);
                const XMFLOAT2 b = place(q.x, q.z);
                if (dash <= 0 || std::fmod(run, dash * 2) < dash) piece(a, b, thickness, colour);
                run += metres; from = i; a = b; placed = true;
            }
        };
        if (d.Rings)
            for (const auto& ring : *d.Rings) { line(ring, 3.f * S, Black.Fade(.35f), 0); line(ring, 1.4f * S, RingLine.Fade(.9f), 0); }
        for (const auto* walk : d.Paths)
            if (walk) { line(*walk, 2.8f * S, Black.Fade(.45f), 0); line(*walk, 1.4f * S, PathLine.Fade(.95f), 5.f); }
        if (d.Caves)
            for (const auto& cave : *d.Caves) { line(cave, 3.6f * S, Black.Fade(.45f), 0); line(cave, 2.f * S, CaveLine.Fade(.9f), 5.f); }
        if (d.Trail) { line(*d.Trail, 4.2f * S, Black.Fade(.5f), 0); line(*d.Trail, 2.2f * S, WayGold, 0); }

        // ---- the signs, as on the map and smaller; one goes out as it comes to the glass's edge
        const auto fade = [&](const XMFLOAT2& p) { return std::clamp((seen - 2 * S - std::hypot(p.x, p.y)) / (7 * S), 0.f, 1.f); };
        const auto sign = [&](const XMFLOAT2& p, const HudArt::Sprite& icon, float size, Color colour, float a)
        {
            ui.Icon(HudArt::Glow, cx + p.x, cy + p.y, size * 1.9f, Black.Fade(.7f * a));
            ui.Icon(icon, cx + p.x, cy + p.y, size, colour.Fade(a));
            ++mRadarDrawn.Signs;
        };
        const auto awake = [&](int group) { return group >= 0 && std::any_of(rd.Creatures.begin(), rd.Creatures.end(), [&](const Awake& w) { return w.GroupId == group; }); };
        for (const auto& m : d.Marks)
        {
            if (std::abs(m.P.x - d.Her.x) > box || std::abs(m.P.z - d.Her.z) > box) continue;
            const XMFLOAT2 p = place(m.P.x, m.P.z);
            const float a = fade(p);
            if (a <= 0) continue;
            switch (m.What)
            {
            case Nest: sign(p, HudArt::IconWings, 16 * S, Gold, a); break;
            case NestSaved:
                ui.Icon(HudArt::Glow, cx + p.x, cy + p.y, 40 * S, GoldLight.Fade(a * (.35f + .15f * std::sin(ui.Time * 3))));
                sign(p, HudArt::IconWings, 18 * S, GoldLight, a); break;
            case Boss: if (!awake(m.GroupId)) sign(p, HudArt::IconSkull, 17 * S, Red, a); break;
            case BossBeaten: sign(p, HudArt::IconSkull, 13 * S, Dim, a); break;
            case Summit: sign(p, HudArt::IconMountain, 18 * S, White, a); break;
            case Start: sign(p, HudArt::IconAnchor, 15 * S, Moon, a); break;
            case City: sign(p, HudArt::IconFort, 19 * S, CityTint(m.Count), a); break;
            case Stable: sign(p, HudArt::IconTower, 12 * S, CityTint(m.Count), a); break;
            case Group: case CaveGroup:
                if (!awake(m.GroupId)) sign(p, HudArt::Pip, (7.f + 1.6f * static_cast<float>((std::min)(m.Count, 4))) * S, m.What == CaveGroup ? CaveOrange : GroupRed, a);
                break;
            }
        }
        // the creatures awake, where they are now: a red dot each that beats, a boss's larger
        for (const auto& w : rd.Creatures)
        {
            const XMFLOAT2 p = place(w.P.x, w.P.z);
            const float a = fade(p);
            if (a <= 0) continue;
            const float size = (w.Boss ? 13.f : 9.f) * S * (1 + .12f * std::sin(ui.Time * 7));
            ui.Icon(HudArt::Glow, cx + p.x, cy + p.y, size * 2.4f, Red.Fade(.45f * a));
            ui.Icon(HudArt::Pip, cx + p.x, cy + p.y, size, Red.Fade(a));
            ++mRadarDrawn.Creatures;
        }

        // ---- her pin: dashes from her toward it; its sign in the glass
        XMFLOAT2 pinWay{}; float pinFar = 0; bool pinOut = false;
        if (d.Pinned)
        {
            const XMFLOAT2 p = place(d.Pin.x, d.Pin.z);
            pinFar = std::hypot(p.x, p.y);
            if (pinFar > 1e-3f) pinWay = {p.x / pinFar, p.y / pinFar};
            pinOut = pinFar > seen - 11 * S;
            const float to = (std::min)(pinFar - (pinOut ? 0.f : 11 * S), seen), on = 5 * S, gap = 4 * S;
            for (float at = 13 * S; at < to; at += on + gap)
            {
                const float end = (std::min)(to, at + on);
                ui.Line(cx + pinWay.x * at, cy + pinWay.y * at, cx + pinWay.x * end, cy + pinWay.y * end, 3.2f * S, Black.Fade(.4f));
                ui.Line(cx + pinWay.x * at, cy + pinWay.y * at, cx + pinWay.x * end, cy + pinWay.y * end, 1.6f * S, PinGold.Fade(.95f));
            }
            mRadarDrawn.Pin = true; mRadarDrawn.PinInGlass = !pinOut;
            if (!pinOut)
            {
                const float pulse = .5f + .5f * std::sin(ui.Time * 3.2f);
                // (a dark ground under it, as on the maps: it stands out of the way's gold line when it is on it)
                ui.Icon(HudArt::Glow, cx + p.x, cy + p.y, (38 + 10 * pulse) * S, PinGold.Fade(.5f));
                ui.Icon(HudArt::Glow, cx + p.x, cy + p.y, 30 * S, Black.Fade(.75f));
                ui.Icon(HudArt::Marker, cx + p.x, cy + p.y, 30 * S, White);
                mRadarDrawn.PinX = p.x; mRadarDrawn.PinY = p.y;
            }
        }

        // ---- her, in the middle: the way she faces; with the north up, the view's wedge before her as on the map
        if (rd.NorthUp)
        {
            const float a0 = d.LookYaw - .45f, a1 = d.LookYaw + .45f, reach = 34 * S;
            ui.Line(cx, cy, cx + std::sin(a0) * reach, cy - std::cos(a0) * reach, 1.3f * S, Soul.Fade(.5f));
            ui.Line(cx, cy, cx + std::sin(a1) * reach, cy - std::cos(a1) * reach, 1.3f * S, Soul.Fade(.5f));
        }
        ui.Icon(HudArt::Glow, cx, cy, 34 * S, Soul.Fade(.35f));
        ui.Icon(HudArt::Glow, cx, cy, 24 * S, Black.Fade(.7f));
        ui.Icon(HudArt::IconArrow, cx, cy, 19 * S, White, d.HerYaw - up);

        // ---- the bezel and the rim over the picture's edge
        for (const float part : RadarBezel) ui.Sprite(HudArt::MapRim, cx - R * part, cy - R * part, 2 * R * part, 2 * R * part, Black);
        ui.Sprite(HudArt::MapRim, cx - R, cy - R, 2 * R, 2 * R, White);

        // ---- on the rim: the north, dots at the east, the south and the west; the next Eagle Nest and her pin while
        // they are out of the glass
        {
            const float nx = -s, ny = -c;   // the north, on the glass
            const float pixels = 11 * S / Doorways::DoorwaysUiFontHeight;
            for (int q = 1; q < 4; ++q)
            {   // (a quarter turn each, clockwise: the east, the south, the west)
                const float a = static_cast<float>(q) * XM_PIDIV2, ex = nx * std::cos(a) - ny * std::sin(a), ey = nx * std::sin(a) + ny * std::cos(a);
                ui.Icon(HudArt::Pip, cx + ex * onRim, cy + ey * onRim, 5 * S, Gold.Fade(.9f));
            }
            ui.Icon(HudArt::Glow, cx + nx * onRim, cy + ny * onRim, 20 * S, Black.Fade(.8f));
            ui.Centered(L"N", cx + nx * onRim, cy + ny * onRim - ui.Height(pixels) * .5f, pixels, GoldLight);
        }
        if (rd.HasNest)
        {
            const XMFLOAT2 p = place(rd.Nest.x, rd.Nest.z);
            const float far2 = std::hypot(p.x, p.y), a = 1 - fade(p);
            mRadarDrawn.Nest = true; mRadarDrawn.NestInGlass = a < 1;
            if (a > 0 && far2 > 1e-3f)
            {
                ui.Icon(HudArt::Glow, cx + p.x / far2 * onRim, cy + p.y / far2 * onRim, 26 * S, Black.Fade(.75f * a));
                ui.Icon(HudArt::IconWings, cx + p.x / far2 * onRim, cy + p.y / far2 * onRim, 15 * S, Gold.Fade(a));
            }
        }
        if (d.Pinned && pinOut && pinFar > 1e-3f)
        {   // an arrowhead on the rim, pointing out to it
            const float pulse = .5f + .5f * std::sin(ui.Time * 3.2f), at = onRim + 1.5f * S * pulse;
            ui.Icon(HudArt::Glow, cx + pinWay.x * at, cy + pinWay.y * at, 30 * S, Black.Fade(.8f));
            ui.Icon(HudArt::Glow, cx + pinWay.x * at, cy + pinWay.y * at, 26 * S, PinGold.Fade(.35f + .25f * pulse));
            ui.Icon(HudArt::IconChevron, cx + pinWay.x * at, cy + pinWay.y * at, 17 * S, PinGold, std::atan2(pinWay.x, -pinWay.y));
            mRadarDrawn.PinX = pinWay.x * onRim; mRadarDrawn.PinY = pinWay.y * onRim;
        }
    }
}
