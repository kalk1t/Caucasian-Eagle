#define NOMINMAX
#include "NyxaraHud.h"

#include "DoorwaysRenderContexts.h"
#include "GameUi.h"
#include "Renderer.h"
#include "SoulHudAtlas.h"
#include "WorldState.h"

#include <d3d11.h>
#include <wrl/client.h>

#include <algorithm>
#include <cmath>
#include <cwchar>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

// Nyxara's part of the HUD. Presentation only: it reads the NyxaraHud() snapshot and the combat
// vitals text and owns no gameplay state (the little it keeps is for animation: the health trail,
// the hit flash and the flash of a skill that has just come back).
//
//   bottom left    emblem, health with a trail of what was just lost, energy, which sword is in which hand
//   bottom centre  eight skill slots in three groups (attacks, eagle skills, utility) with key badges
//   above the bar  the combo prompt and the name of the move just made
//   in the world   health bars over enemies
//   screen edge    red when health is low or she was just hit
//
// Her bars, three ways (2026-11-29; the owner: "create 3 soulbar system and i will choose one, those should match her
// healthbar and fly energy bar, so create 3 different system for all of those three"), as NyxaraHudState::VitalsStyle
// asks (0: as they were, no soul bar):
//   1 GILDED  her bars as they were, framed in gold, and under them a third like them, her souls', the element she
//             gathers going along inside it; the three elements' marks at the end of her name's row
//   2 RINGS   round her emblem: her souls' ring right round it, filling as a clock's hands go; her health a thick arc
//             outside it, from low on the left over the top to low on the right, her flying energy a thin one outside
//             that; gold rims; the three marks in the gap under it
//   3 BLADES  a diamond for her emblem; her bars leaning forward like blades, her flying energy in twelve feathers, her
//             souls' bar edged in the light of the element she gathers; the three marks at the end of her name's row
// In each, the element she gathers is in her souls' fill (its body and its light going along it, as fast as its
// element: wind fast, ice slow), a soul reaching her flares at its end, a full bar breathes; as the element goes on to
// the next she became it: the full bar flashes, and what she became shows over the middle of the screen a moment; the
// element she is lights her emblem, and its mark; once all three are hers her souls' bar shows the three, a third each.
namespace
{
    using namespace CaucasianEagle;
    using namespace CaucasianEagle::Palette;
    using HudState = Doorways::NyxaraHudState;
    constexpr float HudPi = 3.14159265f;

    // her soul bar's art (art/ui/build_soul_hud.py), loaded the first time a system with it is drawn
    Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> gSoulArt;
    bool gSoulArtTried = false;
    ID3D11ShaderResourceView* SoulArt(Renderer& renderer)
    {
        if (!gSoulArtTried)
        {
            gSoulArtTried = true;
            unsigned int width = 0, height = 0;
            if (!renderer.LoadUiTexture(SoulHudArt::Path, gSoulArt, width, height))
                OutputDebugStringA("[UI WARN] her soul bar's art is missing (assets/ui/Hud/SoulHud.png): its fills are drawn plain\n");
        }
        return gSoulArt.Get();
    }
    const SoulHudArt::Part* const SoulBody[3] = {&SoulHudArt::WindBody, &SoulHudArt::FireBody, &SoulHudArt::IceBody};
    const SoulHudArt::Part* const SoulLight[3] = {&SoulHudArt::WindLight, &SoulHudArt::FireLight, &SoulHudArt::IceLight};
    const SoulHudArt::Part* const SoulMark[3] = {&SoulHudArt::MarkWind, &SoulHudArt::MarkFire, &SoulHudArt::MarkIce};
    constexpr float BodyFlow[3] = {70, 26, 9}, LightFlow[3] = {190, 64, 26};   // texels a second its fill goes along (wind fast, ice slow)
    const wchar_t* const BecameName[3] = {L"THE HIGHLANDS", L"AMIRANI'S FIRE", L"MOONLIT"};

    // what the bar shows of her souls (followed smoothly), a soul's flare, and her becoming an element
    struct SoulShow { float Shown = 0, Last = 0, Flare = 0, Become = 0; int Element = -1, Became = -1; };
    SoulShow gSoul;
    constexpr float BecomeSeconds = 2.8f;
    void FollowSouls(const HudState& hud, float dt)
    {
        SoulShow& s = gSoul;
        const float fill = std::clamp(hud.SoulFill, 0.f, 1.f);
        if (hud.SoulElement != s.Element)
        {
            if (s.Element >= 0 && hud.SoulElement == s.Element + 1) { s.Become = BecomeSeconds; s.Became = s.Element; }
            else s.Become = 0;
            s.Shown = 0; s.Last = fill; s.Element = hud.SoulElement;
        }
        if (fill > s.Last + 1e-4f) s.Flare = 1;
        s.Last = fill;
        s.Shown = fill < s.Shown ? fill : s.Shown + (fill - s.Shown) * std::min(1.f, dt * 7);
        s.Flare = std::max(0.f, s.Flare - dt * 2.4f);
        s.Become = std::max(0.f, s.Become - dt);
    }
    float Flash() { return gSoul.Became >= 0 ? std::clamp((gSoul.Become - (BecomeSeconds - .7f)) / .7f, 0.f, 1.f) : 0.f; }   // (the full bar's flash)

    Color Tone(const HudState& hud, int element, int which, float alpha = 1)   // (which: 0 its deepest, 1 its body, 2 its hottest)
    {
        const float* c = hud.SoulColours[std::clamp(element, 0, 2)][std::clamp(which, 0, 2)];
        return {c[0], c[1], c[2], alpha};
    }
    Color Blend(Color a, Color b, float k) { return {a.R + (b.R - a.R) * k, a.G + (b.G - a.G) * k, a.B + (b.B - a.B) * k, a.A + (b.A - a.A) * k}; }
    Color WingsTint(const HudState& hud, bool low)
    {
        const int is = std::min(hud.SoulElement, 3) - 1;
        return low ? Color{1.f, .62f, .58f, 1} : is >= 0 ? Blend(Silver, Tone(hud, is, 2), .5f) : Silver;
    }

    // A fill of the soul bar's art over (x, y, w, h): 'perPixel' of its texels to a pixel along it, its rows 'row' to
    // 'row' + 'rows' (all of them: rows 0), gone 'shift' texels along (it repeats), tinted.
    void Fill(Ui& ui, ID3D11ShaderResourceView* art, const SoulHudArt::Part& part, float x, float y, float w, float h, float shift, Color tint, float perPixel,
              float row = 0, float rows = 0)
    {
        if (!art || w <= .25f || h <= 0) return;
        if (rows <= 0) rows = part.H - row;
        float u = std::fmod(shift, part.W);
        if (u < 0) u += part.W;
        float left = w * perPixel, at = x;
        for (int piece = 0; piece < 3 && left > .25f; ++piece)
        {
            const float take = std::min(left, part.W - u), drawn = take / perPixel;
            ui.ImagePart(art, {part.X + u, part.Y + row, take, rows}, at, y, drawn, h, tint);
            at += drawn; left -= take; u = 0;
        }
    }
    // What her souls' bar shows: the element she gathers and how full; while the flash of her becoming one lasts, that
    // element's bar full; once all three are hers, all three side by side (Three).
    struct SoulView { int Element = 0; float Fill = 0; bool Three = false; };
    SoulView ViewOf(const HudState& hud)
    {
        if (gSoul.Became >= 0 && Flash() > 0) return {gSoul.Became, 1.f, false};
        if (hud.SoulElement >= 3) return {2, 1.f, true};
        return {std::clamp(hud.SoulElement, 0, 2), gSoul.Shown, false};
    }
    // An element's fill over (x, y, w, h): its body and its light going along. barH: the bar's height in pixels (its
    // art's whole height); row, rows: the texel rows of its art drawn (all: rows 0).
    void FillOf(Ui& ui, ID3D11ShaderResourceView* art, const HudState& hud, int element, float x, float y, float w, float h, float barH, float row = 0,
                float rows = 0)
    {
        const int e = std::clamp(element, 0, 2);
        if (!art) { ui.Rect(x, y, w, h, Tone(hud, e, 1)); return; }
        const float per = SoulBody[e]->H / barH, t = ui.Time;
        Fill(ui, art, *SoulBody[e], x, y, w, h, t * BodyFlow[e], Tone(hud, e, 1), per, row, rows);
        Fill(ui, art, *SoulLight[e], x, y, w, h, t * LightFlow[e] + 300, Tone(hud, e, 2, .9f), per, row, rows);
    }
    // Her souls' fill of (x, y, w, h) as ViewOf has it: its end bright (brighter as a soul reaches her), the whole
    // breathing when full, the flash of her becoming the element over all of it.
    void SoulFill(Ui& ui, ID3D11ShaderResourceView* art, const HudState& hud, float x, float y, float w, float h)
    {
        const SoulView v = ViewOf(hud);
        if (v.Three)
            for (int k = 0; k < 3; ++k)
            {
                const float x0 = x + w * static_cast<float>(k) / 3, x1 = x + w * static_cast<float>(k + 1) / 3;
                FillOf(ui, art, hud, k, x0, y, x1 - x0, h, h);
                if (k > 0) ui.Rect(x0 - .5f * ui.S, y, ui.S, h, Black.Fade(.6f));
            }
        else if (const float fw = w * std::clamp(v.Fill, 0.f, 1.f); fw > .25f)
        {
            FillOf(ui, art, hud, v.Element, x, y, fw, h, h);
            if (v.Fill >= .999f) ui.Rect(x, y, fw, h, Tone(hud, v.Element, 2, .12f + .1f * std::sin(ui.Time * 5.f)));
            else
            {
                ui.Rect(x + fw - 1.5f * ui.S, y, 1.5f * ui.S, h, White.Fade(.55f + .45f * gSoul.Flare));
                ui.Icon(HudArt::Glow, x + fw, y + h * .5f, h * (2.4f + 3.f * gSoul.Flare), Tone(hud, v.Element, 2, .45f + .5f * gSoul.Flare));
            }
        }
        if (const float f = Flash(); f > 0) ui.Rect(x, y, w, h, Blend(Tone(hud, gSoul.Became, 2), White, .5f).Fade(f));
    }

    // An element's mark at (cx, cy); and the three in their states: hers lit, the one she gathers breathing, the rest faint
    // (the one she has just become a moment larger).
    void Mark(Ui& ui, ID3D11ShaderResourceView* art, int element, float cx, float cy, float size, Color c)
    {
        if (art) { const auto& m = *SoulMark[std::clamp(element, 0, 2)]; ui.ImagePart(art, {m.X, m.Y, m.W, m.H}, cx - size * .5f, cy - size * .5f, size, size, c); }
        else ui.Icon(HudArt::Diamond, cx, cy, size * .6f, c);
    }
    void MarkOf(Ui& ui, ID3D11ShaderResourceView* art, const HudState& hud, int k, float cx, float cy, float size)
    {
        const bool hers = k < hud.SoulElement, now = k == hud.SoulElement;
        const float pop = gSoul.Became == k ? 1 + .7f * Flash() : 1.f;
        ui.Icon(HudArt::Glow, cx, cy, size * 1.9f, Black.Fade(.5f));   // (a shade under it: it reads over snow and sky)
        if (hers) ui.Icon(HudArt::Glow, cx, cy, size * 2.2f, Tone(hud, k, 1, .5f));
        Mark(ui, art, k, cx, cy, size * pop,   // (hers: between its body and its hottest, which near white would look unlit)
             hers ? Blend(Tone(hud, k, 1), Tone(hud, k, 2), .45f) : now ? Tone(hud, k, 1, .55f + .4f * (.5f + .5f * std::sin(ui.Time * 4.f))) : Faint.Fade(.75f));
    }
    void Marks(Ui& ui, ID3D11ShaderResourceView* art, const HudState& hud, float x, float cy, float size, float gap)
    {
        for (int k = 0; k < 3; ++k) MarkOf(ui, art, hud, k, x + size * .5f + static_cast<float>(k) * (size + gap), cy, size);
    }

    // As a bar fills and she becomes its element: what she became, over the middle of the screen a moment, in its light.
    void BecomeTitle(Ui& ui, ID3D11ShaderResourceView* art, const HudState& hud)
    {
        if (gSoul.Become <= 0 || gSoul.Became < 0) return;
        const float S = ui.S, since = BecomeSeconds - gSoul.Become, a = std::clamp(since / .35f, 0.f, 1.f) * std::clamp(gSoul.Become / .8f, 0.f, 1.f);
        const float cx = ui.W * .5f, y = ui.H * .19f;
        const int e = gSoul.Became;
        ui.Icon(HudArt::Glow, cx, y + 10 * S, 360 * S, Black.Fade(.45f * a));
        ui.Icon(HudArt::Glow, cx, y - 20 * S, (90 + 70 * std::min(since, 1.f)) * S, Tone(hud, e, 1, .4f * a));
        Mark(ui, art, e, cx, y - 20 * S, (38 + 10 * std::sin(std::min(since, 1.f) * HudPi)) * S, Tone(hud, e, 2, a));
        ui.SpacedCentered(L"SHE BECOMES", cx, y + 6 * S, 1.6f * S, 4 * S, Ink.Fade(.8f * a));
        ui.SpacedCentered(BecameName[e], cx, y + 22 * S, 3.2f * S, 6 * S, Tone(hud, e, 2, a));
    }

    // ---- 1 GILDED
    float Gilded(Ui& ui, ID3D11ShaderResourceView* art, const HudState& hud, float health, float trail, bool low, float pulse)
    {
        constexpr float Margin = 22, Emblem = 92, HealthWidth = 214, HealthHeight = 17, EnergyWidth = 168, EnergyHeight = 10, SoulWidth = 168, SoulHeight = 12;
        constexpr float MarkSize = 18, MarkGap = 4;
        const float S = ui.S, H = ui.H;
        const float ex = Margin * S, ey = H - (Margin + Emblem) * S, es = Emblem * S;
        const int is = std::min(hud.SoulElement, 3) - 1;   // (the element she is: -1 none yet)
        if (is >= 0) ui.Icon(HudArt::Glow, ex + es * .5f, ey + es * .5f, es * 1.9f, Tone(hud, is, 1, .45f + .08f * std::sin(ui.Time * 1.5f)));
        if (low) ui.Icon(HudArt::Glow, ex + es * .5f, ey + es * .5f, es * 1.7f, Red.Fade(.35f + .3f * pulse));
        ui.Sprite(HudArt::Medallion, ex, ey, es, es);
        if (is >= 0) ui.Icon(HudArt::Glow, ex + es * .5f, ey + es * .5f, es * .95f, Tone(hud, is, 1, .5f + .08f * std::sin(ui.Time * 1.5f)));   // (its dark core lit)
        ui.Icon(HudArt::IconWings, ex + es * .5f, ey + es * .5f, es * .66f, WingsTint(hud, low));
        const float vx = ex + es + 12 * S;
        ui.Spaced(L"NYXARA", vx, ey + 3 * S, 2.05f * S, 3 * S, Silver);
        Marks(ui, art, hud, vx + (HealthWidth - 3 * MarkSize - 2 * MarkGap) * S, ey + 13 * S, MarkSize * S, MarkGap * S);   // (the three, at her name's row's end)
        const float hy = ey + 26 * S;
        ui.Bar(vx, hy, HealthWidth * S, HealthHeight * S, health, low ? Red : Soul, trail);
        const float ny = hy + (HealthHeight + 5) * S;
        ui.Bar(vx, ny, EnergyWidth * S, EnergyHeight * S, hud.Flight, hud.Flight < .1f ? Red : Moon, 0, true);
        if (hud.FlightCharge > 0) ui.Rect(vx, ny + (EnergyHeight + 1) * S, EnergyWidth * S * std::min(1.f, hud.FlightCharge), 2 * S, Gold);
        // her souls: a bar framed as her health is, the element she gathers going along inside it
        const float sy = ny + (EnergyHeight + 6) * S, sw = SoulWidth * S, sh = SoulHeight * S;
        const float rim = sh * 4.f / (HudArt::BarFrame.H - 2 * HudArt::BarFrame.Margin);
        ui.Rect(vx + rim * .5f, sy + rim * .5f, sw - rim, sh - rim, Well);
        SoulFill(ui, art, hud, vx + rim, sy + rim, sw - 2 * rim, sh - 2 * rim);
        ui.Three(HudArt::BarFrame, vx, sy, sw, sh, White);
        ui.Text(hud.Action && hud.Action[0] ? hud.Action : L"TWO SWORDS", vx, sy + (SoulHeight + 5) * S, 1.55f * S, hud.Action && hud.Action[0] ? Ink : Faint);
        return vx + HealthWidth * S + 16 * S;   // (as wide as her old bars: her skill bar stays in the middle)
    }

    // her potions in a row from (x, y): the key that drinks one, then each she can carry, lit if she has it; its right end
    float PotionRow(Ui& ui, const HudState& hud, float x, float y)
    {
        if (hud.Potions < 0) return x;
        const float S = ui.S, kh = 19 * S, icon = 17 * S;
        const wchar_t* key = Ui::KeyLabel(L"Z", hud.PotionKey);
        const float kw = ui.KeyWidth(key, kh);
        ui.Key(key, x + kw * .5f, y, kh, hud.Potions > 0 ? White : Faint);
        for (int i = 0; i < hud.PotionsMost; ++i)
            ui.Icon(HudArt::IconPotion, x + kw + 6 * S + (static_cast<float>(i) + .5f) * icon, y + kh * .5f, icon, i < hud.Potions ? Red : Faint.Fade(.6f));
        return x + kw + 6 * S + static_cast<float>(hud.PotionsMost) * icon;
    }

    // ---- 2 RINGS
    // An arc round (cx, cy) from angle a0 (radians: 0 to the right, going round as a clock's hands do), 'span' of them
    // on, so thick; each piece of it as 'paint' says (asked its share of the way along, 0..1).
    template <typename Paint>
    void Arc(Ui& ui, float cx, float cy, float r, float thick, float a0, float span, Paint paint)
    {
        if (span <= 1e-4f || r <= 0) return;
        const int pieces = std::max(2, static_cast<int>(std::ceil(span / .045f)));
        const float da = span / static_cast<float>(pieces), over = .4f / r;   // (each piece a hair longer: no seam between them)
        for (int i = 0; i < pieces; ++i)
        {
            const float a = a0 + da * static_cast<float>(i) - over, b = a0 + da * static_cast<float>(i + 1) + over;
            ui.Line(cx + std::cos(a) * r, cy + std::sin(a) * r, cx + std::cos(b) * r, cy + std::sin(b) * r, thick,
                    paint((static_cast<float>(i) + .5f) / static_cast<float>(pieces)));
        }
    }
    float Rings(Ui& ui, ID3D11ShaderResourceView* art, const HudState& hud, float health, float trail, bool low, float pulse)
    {
        constexpr float Margin = 22, Outer = 70, HealthR = 55, HealthT = 9, FlightR = 66, FlightT = 4.5f, SoulR = 41, SoulT = 7;
        const float S = ui.S, H = ui.H, t = ui.Time;
        const float cx = (Margin + Outer) * S, cy = H - (Margin + Outer - 6) * S;
        const float a0 = HudPi * 5 / 6, span = HudPi * 4 / 3;   // (from low on the left, over the top, to low on the right: 240 degrees)
        const int is = std::min(hud.SoulElement, 3) - 1;
        const auto flat = [](Color c) { return [c](float) { return c; }; };
        ui.Icon(HudArt::Glow, cx, cy, (Outer * 2 + 46) * S, Black.Fade(.55f));   // (a shade under it all: it reads over snow)
        if (is >= 0) ui.Icon(HudArt::Glow, cx, cy, (SoulR * 2 + 36) * S, Tone(hud, is, 1, .28f + .08f * std::sin(t * 1.5f)));
        if (low) ui.Icon(HudArt::Glow, cx, cy, (Outer * 2 + 24) * S, Red.Fade(.3f + .3f * pulse));
        // her health: its track, what was just lost, what is left (lighter toward its end), gold rims along it
        const Color hc = low ? Red : Soul;
        Arc(ui, cx, cy, HealthR * S, (HealthT + 3) * S, a0, span, flat(Black.Fade(.6f)));
        Arc(ui, cx, cy, HealthR * S, HealthT * S, a0, span, flat(Well));
        if (trail > health) Arc(ui, cx, cy, HealthR * S, HealthT * S, a0 + span * health, span * (trail - health), flat(Color{1.f, .93f, .78f, .85f}));
        Arc(ui, cx, cy, HealthR * S, HealthT * S, a0, span * health, [&](float k) { return Blend(Blend(hc, Black, .25f), Blend(hc, White, .18f), k); });
        Arc(ui, cx, cy, (HealthR + HealthT * .5f + .8f) * S, 1.3f * S, a0, span, flat(Gold.Fade(.8f)));
        Arc(ui, cx, cy, (HealthR - HealthT * .5f - .8f) * S, 1.1f * S, a0, span, flat(Gold.Fade(.55f)));
        // her flying energy: a thin arc outside it; the take-off's gold outside that while Space is held
        Arc(ui, cx, cy, FlightR * S, (FlightT + 2) * S, a0, span, flat(Black.Fade(.55f)));
        Arc(ui, cx, cy, FlightR * S, FlightT * S, a0, span, flat(Well));
        Arc(ui, cx, cy, FlightR * S, FlightT * S, a0, span * std::clamp(hud.Flight, 0.f, 1.f), flat(hud.Flight < .1f ? Red : Moon));
        if (hud.FlightCharge > 0) Arc(ui, cx, cy, (FlightR + 4.5f) * S, 2 * S, a0, span * std::min(1.f, hud.FlightCharge), flat(Gold));
        // her souls: the ring right round her emblem, filling from its top as a clock's hands go, its element going round it
        // (all three hers: a third of it each)
        const SoulView v = ViewOf(hud);
        const float top = -HudPi * .5f, whole = 2 * HudPi;
        Arc(ui, cx, cy, SoulR * S, (SoulT + 3) * S, 0, whole, flat(Black.Fade(.6f)));
        Arc(ui, cx, cy, SoulR * S, SoulT * S, 0, whole, flat(Well));
        const auto flowing = [&](int element, float from, float length)   // that element's light going round from 'from', so far
        {
            const Color deep = Tone(hud, element, 0), body = Tone(hud, element, 1), hot = Tone(hud, element, 2);
            const float flow = element == 0 ? 6.f : element == 1 ? 3.f : 1.4f, waves = element == 0 ? 7.f : element == 1 ? 5.f : 3.f;
            Arc(ui, cx, cy, SoulR * S, SoulT * S, from, length, [&](float along)
            {
                const float at = along * length;   // (its own angle: what goes round it stays put as the ring fills)
                const float w1 = .5f + .5f * std::sin(at * waves - t * flow), w2 = .5f + .5f * std::sin(at * waves * 2.3f + t * flow * 1.7f);
                return Blend(Blend(deep, body, .55f + .45f * w1), hot, .5f * w1 * w2);
            });
        };
        if (v.Three)
            for (int third = 0; third < 3; ++third) flowing(third, top + whole * static_cast<float>(third) / 3, whole / 3);
        else
        {
            flowing(v.Element, top, whole * std::clamp(v.Fill, 0.f, 1.f));
            if (v.Fill >= .999f) Arc(ui, cx, cy, SoulR * S, SoulT * S, 0, whole, flat(Tone(hud, v.Element, 2, .12f + .1f * std::sin(t * 5.f))));
        }
        if (const float f = Flash(); f > 0) Arc(ui, cx, cy, SoulR * S, SoulT * S, 0, whole, flat(Blend(Tone(hud, gSoul.Became, 2), White, .5f).Fade(f)));
        Arc(ui, cx, cy, (SoulR + SoulT * .5f + .8f) * S, 1.2f * S, 0, whole, flat(Gold.Fade(.7f)));
        Arc(ui, cx, cy, (SoulR - SoulT * .5f - .8f) * S, 1.f * S, 0, whole, flat(Gold.Fade(.5f)));
        // the ends of what fills them, bright
        const auto end = [&](float r, float a, float size, Color c) { ui.Icon(HudArt::Glow, cx + std::cos(a) * r, cy + std::sin(a) * r, size, c); };
        if (health > .005f) end(HealthR * S, a0 + span * health, HealthT * 2.6f * S, Blend(hc, White, .4f).Fade(.8f));
        if (hud.Flight > .005f) end(FlightR * S, a0 + span * std::min(hud.Flight, 1.f), FlightT * 3.f * S, Moon.Fade(.75f));
        if (!v.Three && v.Fill > .005f && v.Fill < .999f)
            end(SoulR * S, top + whole * v.Fill, SoulT * (2.6f + 3.f * gSoul.Flare) * S, Tone(hud, v.Element, 2, .6f + .4f * gSoul.Flare));
        // her emblem in the middle; the three elements' marks in the gap under it, left to right
        const float es = (SoulR * 2 - SoulT - 8) * S;
        ui.Sprite(HudArt::Medallion, cx - es * .5f, cy - es * .5f, es, es);
        if (is >= 0) ui.Icon(HudArt::Glow, cx, cy, es * .95f, Tone(hud, is, 1, .5f + .08f * std::sin(t * 1.5f)));   // (its dark core lit)
        ui.Icon(HudArt::IconWings, cx, cy, es * .64f, WingsTint(hud, low));
        for (int k = 0; k < 3; ++k)
        {
            const float a = HudPi * .5f + (1 - static_cast<float>(k)) * .44f;
            MarkOf(ui, art, hud, k, cx + std::cos(a) * HealthR * S, cy + std::sin(a) * HealthR * S, 17 * S);
        }
        // her name and what she does, to its right
        const float tx = cx + (Outer + 10) * S, ty = cy - 20 * S;
        ui.Spaced(L"NYXARA", tx, ty, 2.05f * S, 3 * S, Silver);
        ui.Text(hud.Action && hud.Action[0] ? hud.Action : L"TWO SWORDS", tx, ty + 24 * S, 1.55f * S, hud.Action && hud.Action[0] ? Ink : Faint);
        const float potions = PotionRow(ui, hud, tx, ty + 46 * S);   // (her potions, Z, under her name)
        return std::max(tx + std::max(ui.SpacedWidth(L"NYXARA", 2.05f * S, 3 * S), 120 * S), potions) + 12 * S;
    }

    // ---- 3 BLADES
    // A bar leaning forward (each row of it set on by 'lean' of a pixel for each pixel it is over its foot), so far along
    // it; 'paint' draws each row: (x, y, w, h, its share of the height from the top, its index, the rows).
    template <typename Paint>
    void Leaning(float x, float y, float w, float h, float fill, float lean, Paint paint)
    {
        const int rows = std::max(1, static_cast<int>(std::lround(h)));
        const float rowH = h / static_cast<float>(rows), fw = w * std::clamp(fill, 0.f, 1.f);
        if (fw <= .25f) return;
        for (int i = 0; i < rows; ++i)
        {
            const float ry = y + rowH * static_cast<float>(i), shift = (h - rowH * (static_cast<float>(i) + .5f)) * lean;
            paint(x + shift, ry, fw, rowH, (static_cast<float>(i) + .5f) / static_cast<float>(rows), i, rows);
        }
    }
    void LeaningRect(Ui& ui, float x, float y, float w, float h, float fill, float lean, Color c)
    {
        Leaning(x, y, w, h, fill, lean, [&](float rx, float ry, float rw, float rh, float, int, int) { ui.Rect(rx, ry, rw, rh, c); });
    }
    void LeaningFrame(Ui& ui, float x, float y, float w, float h, float lean, Color edge)
    {   // dark under it, its well, gold (or its own) along its top and foot and up its two leaning ends
        const float S = ui.S, o = 2 * S, rise = h * lean;
        LeaningRect(ui, x - o - o * lean, y - o, w + 2 * o, h + 2 * o, 1, lean, Black.Fade(.6f));
        LeaningRect(ui, x, y, w, h, 1, lean, Well);
        ui.Rect(x + rise - S, y - 1.2f * S, w + 2 * S, 1.2f * S, edge);
        ui.Rect(x - S, y + h, w + 2 * S, 1.2f * S, edge.Fade(.7f));
        ui.Line(x - .8f * S, y + h + .6f * S, x + rise - .8f * S, y - .6f * S, 1.2f * S, edge);
        ui.Line(x + w + .8f * S, y + h + .6f * S, x + w + rise + .8f * S, y - .6f * S, 1.2f * S, edge);
    }
    float Blades(Ui& ui, ID3D11ShaderResourceView* art, const HudState& hud, float health, float trail, bool low, float pulse)
    {
        constexpr float Margin = 22, Emblem = 80, Lean = .42f, HealthWidth = 214, HealthHeight = 15;
        constexpr int Feathers = 12;
        constexpr float FeatherWidth = 14.5f, FeatherGap = 3.5f, FeatherHeight = 7, SoulWidth = 190, SoulHeight = 11, MarkSize = 18, MarkGap = 4;
        const float S = ui.S, H = ui.H, t = ui.Time;
        // her emblem: a diamond (dark in gold, the element she is in it), her wings over it
        const float es = Emblem * S, ecx = Margin * S + es * .5f, ecy = H - (Margin + 8) * S - es * .5f;
        const int is = std::min(hud.SoulElement, 3) - 1;
        const auto diamond = [&](float size, Color c) { const float d = size * .25f; ui.Line(ecx - d, ecy - d, ecx + d, ecy + d, size * .7071f, c); };
        if (low) ui.Icon(HudArt::Glow, ecx, ecy, es * 1.8f, Red.Fade(.35f + .3f * pulse));
        if (is >= 0) ui.Icon(HudArt::Glow, ecx, ecy, es * 2.f, Tone(hud, is, 1, .45f + .08f * std::sin(t * 1.5f)));
        diamond(es + 7 * S, Black.Fade(.55f));
        diamond(es, Gold);
        diamond(es - 5 * S, Color{.03f, .05f, .06f, 1});
        if (is >= 0) diamond(es - 13 * S, Tone(hud, is, 0, .6f));
        ui.Icon(HudArt::IconWings, ecx, ecy, es * .58f, WingsTint(hud, low));
        // the bars, leaning, to its right
        const float vx = ecx + es * .5f + 10 * S, top = ecy - es * .5f + 2 * S;
        ui.Spaced(L"NYXARA", vx + 8 * S, top - 2 * S, 2.05f * S, 3 * S, Silver);
        const float hy = top + 20 * S, hw = HealthWidth * S, hh = HealthHeight * S;
        Marks(ui, art, hud, vx + hw + hh * Lean - (3 * MarkSize + 2 * MarkGap) * S, top + 8 * S, MarkSize * S, MarkGap * S);   // (the three, at her name's row's end)
        const Color hc = low ? Red : Soul;
        LeaningFrame(ui, vx, hy, hw, hh, Lean, Gold.Fade(.85f));
        if (trail > health)
            Leaning(vx, hy, hw, hh, trail, Lean, [&](float rx, float ry, float rw, float rh, float, int, int)
            { ui.Rect(rx + hw * health, ry, rw - hw * health, rh, Color{1.f, .93f, .78f, .85f}); });
        Leaning(vx, hy, hw, hh, health, Lean, [&](float rx, float ry, float rw, float rh, float k, int, int)
        { ui.Rect(rx, ry, rw, rh, Blend(Blend(hc, White, .3f), Blend(hc, Black, .32f), k)); });
        if (health > .005f && health < .999f)
            ui.Line(vx + hw * health, hy + hh, vx + hw * health + hh * Lean, hy, 1.6f * S, White.Fade(.6f));
        // her flying energy: twelve feathers of it, each filling in turn
        const float fy = hy + hh + 6 * S;
        for (int j = 0; j < Feathers; ++j)
        {
            const float sx = vx + static_cast<float>(j) * (FeatherWidth + FeatherGap) * S, fw = FeatherWidth * S, fh = FeatherHeight * S;
            const float part = std::clamp(hud.Flight * Feathers - static_cast<float>(j), 0.f, 1.f);
            const Color c = hud.Flight < .1f ? Red : Moon;
            LeaningRect(ui, sx - S - S * Lean, fy - S, fw + 2 * S, fh + 2 * S, 1, Lean, Black.Fade(.55f));
            LeaningRect(ui, sx, fy, fw, fh, 1, Lean, Well);
            Leaning(sx, fy, fw, fh, part, Lean, [&](float rx, float ry, float rw, float rh, float k, int, int)
            { ui.Rect(rx, ry, rw, rh, Blend(Blend(c, White, .25f), Blend(c, Black, .25f), k)); });
        }
        if (hud.FlightCharge > 0) ui.Rect(vx, fy + (FeatherHeight + 2) * S, Feathers * (FeatherWidth + FeatherGap) * S * std::min(1.f, hud.FlightCharge), 2 * S, Gold);
        // her souls: a bar edged in the light of the element she gathers, it going along inside (all three hers: a third each)
        const SoulView v = ViewOf(hud);
        const float sy = fy + (FeatherHeight + 7) * S, sw = SoulWidth * S, sh = SoulHeight * S;
        LeaningFrame(ui, vx, sy, sw, sh, Lean, v.Three ? Gold.Fade(.9f) : Blend(Tone(hud, v.Element, 2), Gold, .25f).Fade(.9f));
        const auto fillRows = [&](int element, float from, float to)   // that element's fill from 'from' to 'to' of the bar's length
        {
            Leaning(vx + sw * from, sy, sw * (to - from), sh, 1, Lean, [&](float rx, float ry, float rw, float rh, float, int i, int rows)
            {
                const float band = SoulBody[0]->H / static_cast<float>(rows);
                FillOf(ui, art, hud, element, rx, ry, rw, rh, sh, band * static_cast<float>(i), band);
            });
        };
        if (v.Three)
            for (int third = 0; third < 3; ++third) fillRows(third, static_cast<float>(third) / 3, static_cast<float>(third + 1) / 3);
        else if (v.Fill > .002f)
        {
            const float fill = std::clamp(v.Fill, 0.f, 1.f);
            fillRows(v.Element, 0, fill);
            if (fill >= .999f) LeaningRect(ui, vx, sy, sw, sh, 1, Lean, Tone(hud, v.Element, 2, .12f + .1f * std::sin(t * 5.f)));
            else
            {
                ui.Line(vx + sw * fill, sy + sh, vx + sw * fill + sh * Lean, sy, 1.6f * S, White.Fade(.55f + .45f * gSoul.Flare));
                ui.Icon(HudArt::Glow, vx + sw * fill + sh * Lean * .5f, sy + sh * .5f, sh * (2.4f + 3.f * gSoul.Flare), Tone(hud, v.Element, 2, .45f + .5f * gSoul.Flare));
            }
        }
        if (const float f = Flash(); f > 0) LeaningRect(ui, vx, sy, sw, sh, 1, Lean, Blend(Tone(hud, gSoul.Became, 2), White, .5f).Fade(f));
        ui.Text(hud.Action && hud.Action[0] ? hud.Action : L"TWO SWORDS", vx + 6 * S, sy + sh + 6 * S, 1.55f * S, hud.Action && hud.Action[0] ? Ink : Faint);
        return vx + std::max({hw + hh * Lean, Feathers * (FeatherWidth + FeatherGap) * S, sw + sh * Lean}) + 16 * S;
    }

    // Her bars as the chosen system draws them, and what she became over the middle a moment: their right edge.
    float DrawVitals(Ui& ui, const DoorwaysHudRenderContext& context, const HudState& hud, float health, float trail, bool low, float pulse)
    {
        FollowSouls(hud, ui.Delta);
        ID3D11ShaderResourceView* art = SoulArt(context.Renderer);
        float right = 0;
        switch (std::clamp(hud.VitalsStyle, 1, HudState::VitalsStyles))
        {
        case 1: right = Gilded(ui, art, hud, health, trail, low, pulse); break;
        case 2: right = Rings(ui, art, hud, health, trail, low, pulse); break;
        default: right = Blades(ui, art, hud, health, trail, low, pulse); break;
        }
        if (std::clamp(hud.VitalsStyle, 1, HudState::VitalsStyles) != 2) right = PotionRow(ui, hud, right, ui.H - 62 * ui.S) + 12 * ui.S;   // (RINGS has them under her name)
        BecomeTitle(ui, art, hud);
        return right;
    }
}

void Doorways::DrawNyxaraHud(CaucasianEagle::Ui& ui, const DoorwaysHudRenderContext& context)
{
    using namespace CaucasianEagle;
    using namespace CaucasianEagle::Palette;
    const auto& hud = NyxaraHud();
    const float W = ui.W, H = ui.H, S = ui.S;

    // ---- layout, in layout units
    constexpr float Margin = 22, Emblem = 92, HealthWidth = 214, HealthHeight = 17, EnergyWidth = 168, EnergyHeight = 10;
    constexpr float SlotSize = 62, SlotGap = 7, GroupGap = 17, IconSize = 38, KeyHeight = 19, BelowSlots = 26;
    constexpr float LowHealth = .3f, TrailPerSecond = .35f, TrailDelay = .45f, ReadyFlash = .5f, HitFlash = .45f;
    constexpr float TextTiny = 1.55f, TextSmall = 1.9f, TextName = 2.05f;

    // soft shade under the HUD so it reads over bright ground
    ui.Sprite(HudArt::GradV, 0, H - 190 * S, W, 190 * S, Black.Fade(.62f));

    // ---------------------------------------------------------------- vitals
    int hp = 100, en = 100;
    swscanf_s(context.World.CombatFeedback.Vitals.c_str(), L"HP %d EN %d", &hp, &en);
    const float health = std::clamp(hp / 100.f, 0.f, 1.f), energy = std::clamp(en / 100.f, 0.f, 1.f);
    static float trail = 1, trailHold = 0, hit = 0, lastHealth = 1;
    if (health < lastHealth - .001f) { hit = HitFlash; trailHold = TrailDelay; }
    lastHealth = health;
    trailHold = std::max(0.f, trailHold - ui.Delta);
    if (trail < health) trail = health;
    else if (trailHold <= 0) trail = std::max(health, trail - TrailPerSecond * ui.Delta);
    hit = std::max(0.f, hit - ui.Delta);
    const bool low = health < LowHealth;
    const float pulse = .5f + .5f * std::sin(ui.Time * 6.f);

    const float edge = (low ? .22f + .16f * pulse : 0) + .45f * hit / HitFlash;
    if (edge > 0) ui.Sprite(HudArt::Vignette, 0, 0, W, H, Red.Fade(std::min(edge, .7f)));

    (void)hp;       // (the bar alone: owner, 2026-11-20, "in nyxara's healthbar remove the number 100 and just leave bar there")
    (void)energy;   // the thin bar is her flying energy (2026-11-18); while Space is held on foot a gold line under it fills to the take-off
    float vitalsRight = 0;
    if (hud.VitalsStyle > 0)
        vitalsRight = DrawVitals(ui, context, hud, health, trail, low, pulse);   // (her health, flight and souls as the chosen system draws them)
    else
    {
        const float ex = Margin * S, ey = H - (Margin + Emblem) * S, es = Emblem * S;
        if (low) ui.Icon(HudArt::Glow, ex + es * .5f, ey + es * .5f, es * 1.7f, Red.Fade(.35f + .3f * pulse));
        ui.Sprite(HudArt::Medallion, ex, ey, es, es);
        ui.Icon(HudArt::IconWings, ex + es * .5f, ey + es * .5f, es * .66f, low ? Color{1.f, .62f, .58f, 1} : Silver);

        const float vx = ex + es + 12 * S;
        ui.Spaced(L"NYXARA", vx, ey + 9 * S, TextName * S, 3 * S, Silver);
        const float hy = ey + 34 * S;
        ui.Bar(vx, hy, HealthWidth * S, HealthHeight * S, health, low ? Red : Soul, trail);
        const float ny = hy + (HealthHeight + 6) * S;
        ui.Bar(vx, ny, EnergyWidth * S, EnergyHeight * S, hud.Flight, hud.Flight < .1f ? Red : Moon, 0, true);
        if (hud.FlightCharge > 0) ui.Rect(vx, ny + (EnergyHeight + 1) * S, EnergyWidth * S * std::min(1.f, hud.FlightCharge), 2 * S, CaucasianEagle::Palette::Gold);
        // what she does now (her two swords are always in her hands)
        const float wy = ny + (EnergyHeight + 7) * S;
        ui.Text(hud.Action && hud.Action[0] ? hud.Action : L"TWO SWORDS", vx, wy, TextTiny * S, hud.Action && hud.Action[0] ? Ink : Faint);
        vitalsRight = vx + HealthWidth * S + 16 * S;
    }

    // ---------------------------------------------------------------- skill bar
    struct Slot { const wchar_t* Key; const wchar_t* Name; const HudArt::Sprite* Art; float Cooldown, Max; bool Active, Glow; Color Accent; int Group; bool Off = false; };
    const bool noSlide = hud.Flying && !hud.FlightDash;   // (F is her slide, from the ground: in flight its slot is dim)
    const Slot slots[] = {
        {Ui::KeyLabel(L"LMB", VK_LBUTTON), L"LEFT", &HudArt::IconSlash, 0, 1, hud.Slashing, false, Silver, 0},
        {Ui::KeyLabel(L"RMB", VK_RBUTTON), L"RIGHT", &HudArt::IconHeavy, 0, 1, hud.Heavy, false, Silver, 0},
        {Ui::KeyLabel(L"F", 'F'), hud.Flying && hud.FlightDash ? L"DASH" : L"SLIDE", &HudArt::IconDash, hud.Cooldown[0], hud.CooldownMax[0], false, false, Soul, 1, noSlide},
        {Ui::KeyLabel(L"V", 'V'), L"SWORDS", &HudArt::IconStorm, hud.Cooldown[1], hud.CooldownMax[1], false, false, Soul, 1},
        {Ui::KeyLabel(L"C", 'C'), L"STORM", &HudArt::IconLeap, hud.Cooldown[2], hud.CooldownMax[2], false, false, Soul, 1},   // the feather storm (a leap)
        {Ui::KeyLabel(L"Q", 'Q'), hud.SoulOut ? L"RETURN" : L"SOUL", &HudArt::IconSoul, hud.SoulRest, hud.SoulRestMax, hud.SoulOut, false, Soul, 1,
         hud.Flying && !hud.SoulOut},   // her soul (THREAD STEP): lit while it stands away from her (Q takes her back); left from the ground only
        {Ui::KeyLabel(L"E", 'E'), L"SHIELD", &HudArt::IconGuard, hud.GuardCooldown, hud.GuardCooldownMax, hud.Guarding, false, Moon, 2},
        {Ui::KeyLabel(L"SHIFT", VK_SHIFT), L"BOOST", &HudArt::IconBoost, 0, 1, hud.Boosting, false, Moon, 2}};
    std::vector<Slot> shown;   // (V and C only when she has them)
    for (const auto& slot : slots)
        if (hud.SkillsVC || (std::wcscmp(slot.Name, L"SWORDS") != 0 && std::wcscmp(slot.Name, L"STORM") != 0)) shown.push_back(slot);
    const int count = static_cast<int>(shown.size());
    const float size = SlotSize * S;
    const float barWidth = (count * SlotSize + (count - 3) * SlotGap + 2 * GroupGap) * S;
    const float sx = std::max(vitalsRight, (W - barWidth) * .5f), sy = H - (Margin + BelowSlots) * S - size;
    static float ready[12] = {}, lastCooldown[12] = {};
    float x = sx;
    for (int i = 0; i < count; ++i)
    {
        const auto& slot = shown[static_cast<size_t>(i)];
        if (i > 0) x += (slot.Group != shown[static_cast<size_t>(i) - 1].Group ? GroupGap : SlotGap) * S;
        const bool cooling = slot.Cooldown > 0;
        if (lastCooldown[i] > 0 && !cooling) ready[i] = ReadyFlash;
        lastCooldown[i] = slot.Cooldown;
        ready[i] = std::max(0.f, ready[i] - ui.Delta);

        if (slot.Glow) ui.Sprite(HudArt::SlotGlow, x, sy, size, size, GoldLight.Fade(.55f + .35f * pulse));
        else if (slot.Active) ui.Sprite(HudArt::SlotGlow, x, sy, size, size, slot.Accent.Fade(.9f));
        if (ready[i] > 0) ui.Sprite(HudArt::SlotGlow, x, sy, size, size, White.Fade(ready[i] / ReadyFlash));
        ui.Sprite(HudArt::Slot, x, sy, size, size);
        const float grow = slot.Active ? 1.08f : 1.f;
        ui.Icon(*slot.Art, x + size * .5f, sy + size * .47f, IconSize * S * grow, cooling || slot.Off ? Faint : slot.Active || slot.Glow ? White : slot.Accent);
        if (cooling)
        {   // the well darkens from the top and clears as the skill comes back
            const float rim = 5 * S, f = std::clamp(slot.Cooldown / slot.Max, 0.f, 1.f);
            ui.Rect(x + rim, sy + rim, size - 2 * rim, (size - 2 * rim) * f, Black.Fade(.62f));
            std::wostringstream seconds; seconds << std::fixed << std::setprecision(slot.Cooldown < 1 ? 1 : 0) << slot.Cooldown;
            ui.Centered(seconds.str(), x + size * .5f, sy + (size - ui.Height(3.f * S)) * .5f - 2 * S, 3.f * S, Ink);
        }
        ui.Key(slot.Key, x + size * .5f, sy + size - KeyHeight * S * .45f, KeyHeight * S, slot.Off ? Faint : slot.Glow ? GoldLight : White);
        ui.Centered(slot.Name, x + size * .5f, sy + size + KeyHeight * S * .62f, 1.4f * S, cooling || slot.Off ? Faint : Dim);
        x += size;
    }

    // ---------------------------------------------------------------- combo prompt and move name
    float noticeY = sy - 36 * S;
    if (hud.ComboOpen)
    {
        const float key = 20 * S, pad = 12 * S, row = 26 * S;
        const float keyColumn = std::max(ui.KeyWidth(L"LMB", key), ui.KeyWidth(L"RMB", key));
        const float pw = keyColumn + 10 * S + std::max(ui.Width(hud.ComboLeft, TextSmall * S), ui.Width(hud.ComboRight, TextSmall * S)) + 2 * pad;
        const float ph = 2 * row + 2 * pad + 6 * S, px = sx, py = sy - ph - 16 * S;
        ui.Nine(HudArt::Panel, px, py, pw, ph);
        ui.Spaced(L"COMBO", px + 2 * S, py - ui.Height(TextTiny * S) - 5 * S, TextTiny * S, 3 * S, GoldLight);
        const wchar_t* keys[2] = {Ui::KeyLabel(L"LMB", VK_LBUTTON), Ui::KeyLabel(L"RMB", VK_RBUTTON)}; const wchar_t* names[2] = {hud.ComboLeft, hud.ComboRight};
        for (int i = 0; i < 2; ++i)
        {
            const float ry = py + pad + static_cast<float>(i) * row;
            ui.Key(keys[i], px + pad + keyColumn * .5f, ry, key, GoldLight);
            ui.Text(names[i], px + pad + keyColumn + 10 * S, ry + (key * .86f - ui.Height(TextSmall * S)) * .5f, TextSmall * S, Ink);
        }
        const float timer = std::clamp(hud.ComboWindow, 0.f, 1.f);                    // time left to follow up
        ui.Rect(px + pad, py + ph - pad * .5f - 3 * S, (pw - 2 * pad), 3 * S, Well);
        ui.Rect(px + pad, py + ph - pad * .5f - 3 * S, (pw - 2 * pad) * timer, 3 * S, GoldLight);
        noticeY = std::min(noticeY, py - 34 * S);
    }
    if (hud.NoticeTimer > 0 && hud.Notice && hud.Notice[0])
    {
        const float fade = std::clamp(hud.NoticeTimer / .25f, 0.f, 1.f), cx = sx + barWidth * .5f;
        ui.SpacedCentered(hud.Notice, cx, noticeY, TextSmall * S, 3 * S, Ink.Fade(fade));
        ui.Sprite(HudArt::Divider, cx - 120 * S, noticeY + ui.Height(TextSmall * S) + 1 * S, 240 * S, 15 * S, White.Fade(.8f * fade));
    }

    // ---------------------------------------------------------------- her combo counter (her three in one)
    if (hud.Chain && hud.ChainFade > 0 && hud.ChainMoves >= 2)
    {   // at the right, a third of the way down: the moves of her string, large (a moment larger as one begins), COMBO;
        // the time left to go on with it; its last moves, oldest first, each by its way (the crescent sharp, as on her
        // left click's slot; the sword heavy, as on her right click's; the swirl flowing), in its way's colour; and the
        // blows of it that landed
        constexpr float Number = 3.6f, NumberPop = 1.1f, Mark = 17, MarkGap = 3, LineWidth = 104;
        const float fade = std::clamp(hud.ChainFade, 0.f, 1.f), right = W - (Margin + 34) * S, top = H * .34f;
        const auto way = [&](int w, float a) { const float* c = hud.ChainColour[std::clamp(w, 0, 2)]; return Color{c[0], c[1], c[2], a}; };
        const int newest = hud.ChainMarkCount > 0 ? hud.ChainMarks[hud.ChainMarkCount - 1] : 0;
        const float big = (Number + NumberPop * hud.ChainPop) * S;
        const std::wstring moves = std::to_wstring(hud.ChainMoves);
        const float numberH = ui.Height(Number * S), numberY = top + numberH - ui.Height(big);
        const float shadow = 1.5f * S;   // (each part over its shadow, and all over a soft shade: it reads over snow and sky)
        ui.Icon(HudArt::Glow, right - 58 * S, top + 50 * S, 210 * S, Black.Fade(.5f * fade));
        ui.Icon(HudArt::Glow, right - ui.Width(moves, big) * .5f, numberY + ui.Height(big) * .55f, (44 + 18 * hud.ChainPop) * S, way(newest, .45f * fade));
        ui.RightAligned(moves, right + shadow, numberY + shadow, big, Black.Fade(.55f * fade));
        ui.RightAligned(moves, right, numberY, big, White.Fade(fade));
        const float wordY = top + numberH + 2 * S, wordX = right - ui.SpacedWidth(L"COMBO", TextTiny * S, 3 * S);
        ui.Spaced(L"COMBO", wordX + shadow, wordY + shadow, TextTiny * S, 3 * S, Black.Fade(.6f * fade));
        ui.Spaced(L"COMBO", wordX, wordY, TextTiny * S, 3 * S, way(newest, fade));
        const float lineY = wordY + ui.Height(TextTiny * S) + 6 * S, lineW = LineWidth * S, left = std::clamp(hud.ChainLeft, 0.f, 1.f);
        ui.Rect(right - lineW, lineY, lineW, 2 * S, Well.Fade(.85f * fade));
        ui.Rect(right - lineW * left, lineY, lineW * left, 2 * S, way(newest, fade));
        const float mark = Mark * S, markY = lineY + 8 * S + mark * .5f;
        for (int i = 0; i < hud.ChainMarkCount; ++i)
        {
            const int w = hud.ChainMarks[i];
            const bool last = i == hud.ChainMarkCount - 1;
            const float cx = right - mark * .5f - static_cast<float>(hud.ChainMarkCount - 1 - i) * (mark + MarkGap * S);
            const HudArt::Sprite& art = w == 0 ? HudArt::IconSlash : w == 1 ? HudArt::IconHeavy : HudArt::IconStorm;
            const float drawn = mark * (last ? 1 + .3f * hud.ChainPop : .86f);
            ui.Icon(art, cx + shadow, markY + shadow, drawn, Black.Fade(.65f * fade));
            ui.Icon(art, cx, markY, drawn, way(w, fade * (last ? 1.f : .8f)));
        }
        if (hud.ChainHits > 0)
        {
            const std::wstring hits = std::to_wstring(hud.ChainHits) + (hud.ChainHits == 1 ? L" HIT" : L" HITS");
            const float hitText = (TextSmall + .5f * hud.ChainHitPop) * S;   // (not size: the skill bar's)
            ui.RightAligned(hits, right + shadow, markY + mark * .5f + 6 * S + shadow, hitText, Black.Fade(.55f * fade));
            ui.RightAligned(hits, right, markY + mark * .5f + 6 * S, hitText, Ink.Fade(fade * (.75f + .25f * hud.ChainHitPop)));
        }
    }

    // ---------------------------------------------------------------- the bow's mark, at the middle of the screen
    if (hud.Bow)
    {
        const Color hot{1.f, .36f, .30f, 1};
        const auto bar = [&](float bx, float by, float bw, float bh, Color c)
        { ui.Rect(bx - S, by - S, bw + 2 * S, bh + 2 * S, Black.Fade(.5f * c.A)); ui.Rect(bx, by, bw, bh, c); };
        if (hud.TargetVisible)
        {   // four corners round the enemy the arrows will go to: red with the mark on it, pale when she is not aiming
            const float cx = hud.TargetX * W, cy = hud.TargetY * H, r = std::max(16 * S, hud.TargetSize * H), arm = r * .45f, t = 2 * S;
            const Color c = hud.OnTarget ? hot : Soul.Fade(.75f);
            for (const float kx : {-1.f, 1.f})
                for (const float ky : {-1.f, 1.f})
                {
                    const float px = cx + kx * r, py = cy + ky * r;
                    bar(kx < 0 ? px : px - arm, py - t * .5f, arm, t, c); bar(px - t * .5f, ky < 0 ? py : py - arm, t, arm, c);
                }
        }
        if (hud.Aim > .05f)
        {   // the mark at the middle of the screen: it closes as she draws, and is red on an enemy
            const float cx = W * .5f, cy = H * .5f, gap = (hud.OnTarget ? 3 : 5 + 9 * (1 - hud.Aim)) * S, len = 9 * S, t = 2 * S;
            const Color mark = (hud.OnTarget ? hot : White).Fade(.9f * hud.Aim);
            bar(cx - gap - len, cy - t * .5f, len, t, mark); bar(cx + gap, cy - t * .5f, len, t, mark);
            bar(cx - t * .5f, cy - gap - len, t, len, mark); bar(cx - t * .5f, cy + gap, t, len, mark);
            bar(cx - t * .5f, cy - t * .5f, t, t, mark);
        }
        if (hud.HitMark > 0)
        {   // an arrow hit: four slanting ticks at the middle (round the enemy when she is not aiming), gold when it felled it
            const float cx = hud.Aim > .5f || !hud.TargetVisible ? W * .5f : hud.TargetX * W, cy = hud.Aim > .5f || !hud.TargetVisible ? H * .5f : hud.TargetY * H;
            const Color c = (hud.HitKill ? GoldLight : White).Fade(hud.HitMark);
            const float d = 3 * S, grow = (hud.HitKill ? 13 : 9) * S + 6 * S * (1 - hud.HitMark);
            for (const float kx : {-1.f, 1.f})
                for (const float ky : {-1.f, 1.f})
                    for (int i = 0; i < 4; ++i)
                    {
                        const float o = grow + static_cast<float>(i) * d;
                        ui.Rect(cx + kx * o - d * .5f, cy + ky * o - d * .5f, d, d, c);
                    }
        }
    }

    // (no enemy health bars over the kit's own shades since 2026-11-20, the owner: "in game, just hide all monster's
    // health bar"; see Journey::DrawMonsters)

    if (context.ShowPerformance && context.Performance.Valid)
    {
        std::wostringstream fps; fps << std::fixed << std::setprecision(0) << context.Performance.Fps << L" FPS";
        ui.RightAligned(fps.str(), W - (Margin + 172) * S, 10 * S, TextTiny * S, Dim); // left of the minimap
    }
}
