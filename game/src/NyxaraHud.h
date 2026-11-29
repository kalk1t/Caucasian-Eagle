#pragma once

// Caucasian Eagle gameplay HUD: snapshot published by NyxaraKit, drawn by DrawNyxaraHud.

struct DoorwaysHudRenderContext;
namespace CaucasianEagle { class Ui; }

namespace Doorways
{
    // Presentation-only snapshot for the Nyxara HUD (filled by NyxaraKit, drawn by HudRenderer).
    struct NyxaraHudState
    {
        bool Valid = false;
        float Flight = 1, FlightCharge = 0; bool Flying = false;   // her flying energy 0..1; the take-off hold 0..1 (Space held); she is in flight
        bool FlightDash = false;                            // F works in flight too (the twisted dash); else its slot is dim there
        float Cooldown[3] = {}, CooldownMax[3] = {4, 7, 9};
        bool SkillsVC = false;                              // V and C are hers (their slots are shown)
        float GuardCooldown = 0, GuardCooldownMax = 7, GuardLeft = 0;   // her wing shield (E): resting; its rest; 1..0 of its time left while up
        float SoulRest = 0, SoulRestMax = 15; bool SoulOut = false;    // her soul (Q): resting, 15 s from her return to it (or its loss); its rest; it stands away from her
        bool ComboOpen = false; float ComboWindow = 0;      // LMB / RMB follow-ups available
        const wchar_t* ComboLeft = L""; const wchar_t* ComboRight = L"";
        const wchar_t* Action = L"";                         // current action name
        bool Guarding = false, Boosting = false, Swapped = false, Slashing = false, Heavy = false, Swapping = false;
        bool OnTarget = false, HitKill = false; float HitMark = 0;   // the mark is on an enemy; an arrow just hit (1 fading to 0); it felled it
        bool TargetVisible = false; float TargetX = 0, TargetY = 0, TargetSize = 0;   // the enemy the arrows will go to, on the screen (0..1)
        bool Bow = false, Shooting = false; float Aim = 0;   // the bow is out; arrows are flying; 0..1 she is aiming (the mark shows)
        const wchar_t* Notice = L""; float NoticeTimer = 0;
        // Her combo counter (2026-11-27, the owner: "also make little combo counter for the combinations you will create
        // for combat"; her three in one, the Character Lab's 4 to 9): while a string of hers goes on and a moment after,
        // its moves (from the second), the blows of it that landed, the time left to go on with it, and its last moves,
        // each marked by its way (0 sharp, 1 heavy, 2 flowing) in that way's colour in the gear she wears.
        static constexpr int ChainMarksMost = 10;
        bool Chain = false;
        int ChainMoves = 0, ChainHits = 0;   // its moves; its blows that landed (each creature struck, once a blow)
        float ChainLeft = 0;                 // 1..0 the time left to go on with it (1 in a move)
        float ChainFade = 0;                 // 1 while it goes on, then falling to 0
        float ChainPop = 0, ChainHitPop = 0; // 1 as a move of it begins / a blow of it lands, falling to 0
        int ChainMarks[ChainMarksMost]{}; int ChainMarkCount = 0;   // its last moves' ways, oldest first
        float ChainColour[3][3]{};           // the three ways' colours (0..1, as the screen shows them)
        struct Enemy { float X = 0, Y = 0, Health = 0, Flash = 0; bool Visible = false; };
        Enemy Enemies[8]; int EnemyCount = 0;                // X/Y in 0..1 screen space
        // Her souls and the way her bars are drawn (2026-11-29; the owner: "instead of number counting souls i want her to
        // have a loading bar where souls are filling the windy effect soul bar, then fire and icy as it needs ... create 3
        // soulbar system and i will choose one, those should match her healthbar and fly energy bar"). VitalsStyle 0: her
        // bars as they were, no soul bar (the game until 0.5.5); 1 GILDED, 2 RINGS (the owner's choice: the game's since 0.5.5), 3 BLADES: her health,
        // her flying energy and her souls drawn alike (DrawNyxaraHud). SoulElement: the element she gathers (0 wind, 1 fire,
        // 2 ice; 3: all three are hers); SoulFill 0..1 of its bar; SoulColours: each element's deepest, body and hottest
        // colour as the screen shows them (NyxaraSouls::Colours, of the souls she gathers). The HUD makes the rest: a
        // flare at the bar's end as a soul fills it, and as SoulElement goes on to the next, the full bar's flash and the
        // name of what she became.
        static constexpr int VitalsStyles = 3;
        int VitalsStyle = 0;
        int SoulElement = 0;
        float SoulFill = 0;
        float SoulColours[3][3][3]{{{.02f, .29f, .23f}, {.23f, 1.f, .73f}, {.61f, 1.f, .85f}},
                                   {{1.f, .08f, .02f}, {1.f, .27f, .03f}, {1.f, .68f, .25f}},
                                   {{.07f, .25f, 1.f}, {.26f, .49f, 1.f}, {.67f, .83f, 1.f}}};
        // Her potions beside her bars (the game's, 0.5.5; the owner: "also put z potions close to health bar system"): so
        // many of so many, and the key that drinks one; under her name to the right of her RINGS (the other systems: to the
        // right of them). Potions under 0: none shown (the Character Lab).
        int Potions = -1, PotionsMost = 5, PotionKey = 'Z';
    };
    inline NyxaraHudState& NyxaraHud()
    {
        static NyxaraHudState state;
        return state;
    }

    // Draws Nyxara's part of the HUD: vitals, skill bar, combo prompt, enemy bars and the move name.
    void DrawNyxaraHud(CaucasianEagle::Ui& ui, const DoorwaysHudRenderContext& context);
}
