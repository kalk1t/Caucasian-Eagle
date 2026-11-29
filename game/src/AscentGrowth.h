#pragma once

// How Nyxara grows on the Eagle's Ascent (0.5.3, the owner 2026-11-22), and her window there (the I key).
//
// "we will only have 3 gears ... we dont need 9level system anymore". She sets out in her own gear (0); her souls give
// her a whole gear each time her bar is full (0.5.5, the owner 2026-11-29, in place of her sets of quests and their
// crystals: "fully remove quests and crystal economy ... we have souls now"), in this order:
//   1 THE HIGHLANDS    120 wind souls   (THE HIGHLANDS' third tier of wings, swords and armour)    her blue, and wind
//   2 AMIRANI'S FIRE   120 fire souls   (AMIRANI'S FIRE's second tier)                             fire
//   3 MOONLIT          120 ice souls    (MOONLIT's third tier)                                     ice and crystal
// She always wears the newest. A gear is her look, her attacks' light and her combo (her flair: NyxaraKit::SetFlair,
// her three in one, the Character Lab's 7th: GearFlair; her skills' light NyxaraKit::SetTrialTheme), and her strength: how long she
// flies, the damage she deals and takes (GameConstants: Gear...), and a little taller with each (Form).
// The state is Growth::State::Gear and Growth::State::Souls (those of the element she gathers): EaglesAscentGame keeps
// them and saves them; her souls are AscentSouls (those that stand about), Wayside (those in jars) and NyxaraSouls.

#include "Growth.h"

#include <string>

namespace CaucasianEagle
{
    class Ui;

    namespace AscentGrowth
    {
        constexpr int ItemCount = 3;   // Growth::Wings, Growth::Swords, Growth::Armour
        constexpr int GearCount = 4;   // 0 her own, then the three

        int Form(const Growth::State& state);              // her gear, 0..3 (how tall she stands)
        float Damage(const Growth::State& state);          // of every blow she deals (1 at the start)
        float DamageTaken(const Growth::State& state);     // of every blow she takes
        float FlightSeconds(int gear);

        const wchar_t* GearTitle(int gear);                // "AS SHE SET OUT", "THE HIGHLANDS", ...
        const wchar_t* GearEarned(int gear);               // "", "Hers with 120 wind souls.", ...
        std::wstring GearItem(int gear, int item);         // "Wings of the royal eagle", ...
        void GearLook(int gear, int& example, int& tier);  // NyxaraLooks: its example (0-based) and tier (0 her own)
        void GearStyle(int gear, int& theme, int& level);  // NyxaraKit::SetTrialTheme's
        // NyxaraKit::SetFlair's, and its combo (NyxaraKit::FlairCombo): each gear's 7th, her three in one (GearFlairStyle);
        // before her first gear plain, no light at all, THE HIGHLANDS' 7th laid under it
        void GearFlair(int gear, int& flairGear, int& style, bool& own, bool& plain);
        struct Tint { float R, G, B; };
        Tint GearColour(int gear);                         // her own grey, THE HIGHLANDS gold, the fire's embers, moonlight

        // her state made whole: gear 0..3, her souls and potions in their bounds
        void Clamp(Growth::State& state);

        struct View
        {
            Growth::State Now;
            float Fade = 0;              // 0 closed .. 1 open
            float Flash = 0;             // 1 a gear just given .. 0
            bool AtNest = false;
            int PotionHeal = 0;
            float SoulFill = 0;          // 0..1 her bar of the element she gathers (Now.Gear), as the HUD shows it
            float SoulColour[3][3] = {}; // each element's light, as a screen shows it (NyxaraSouls::Colours: its body)
        };
        void Draw(Ui& ui, const View& view);
    }
}
