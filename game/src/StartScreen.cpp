#include "StartScreen.h"

#include "DoorwaysGame.h"
#include "DoorwaysGamepad.h"
#include "DoorwaysRenderContexts.h"
#include "GameConstants.h"
#include "GameUi.h"
#include "Guide.h"
#include "Journey.h"
#include "Renderer.h"
#include "Settings.h"
#include "Sound.h"

#include <Windows.h>
#include <d3d11.h>
#include <wrl/client.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <string>

// The start screen, drawn by the game in the same panel, gold and ink as Nyxara's windows and her menu.
// The engine calls Draw every frame while its main menu's root would show (DoorwaysGameSession::OwnStartScreen);
// the game's Update does not run then, so the keys and the mouse are read here.
namespace CaucasianEagle::StartScreen
{
    using Doorways::GameSession;
    using Doorways::IsDoorwaysKeyDown;

    namespace
    {
        constexpr int Rows = 5;                     // play, settings, guide, credits, leave
        constexpr int KeyCount = 11;
        const int Keys[KeyCount] = {'W', VK_UP, 'S', VK_DOWN, VK_RETURN, VK_SPACE, VK_ESCAPE, 'A', VK_LEFT, 'D', VK_RIGHT};

        Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> gPicture;
        unsigned gPictureWidth = 0, gPictureHeight = 0;
        bool gPictureTried = false;

        int gRow = 0;
        bool gGuide = false;                        // the guide is open over the menu (Credits opens its last page)
        int gGuidePage = 0;
        float gGuideFade = 0;
        bool gKeys[KeyCount] = {};
        bool gMouse = false;
        float gMouseX = -1, gMouseY = -1;
        bool gArmed = false;                        // keys held when the screen appeared must be let go first
        bool gForced = false, gForcedRead = false;  // capture mode
        const wchar_t* gSubtitle = nullptr;         // SetPlay: another way into the game than the road
        const wchar_t* gPlayLabel = nullptr;
        const wchar_t* gPlayNote = nullptr;
        float gLoadingBar = 0;                      // the loading screen's bar as shown (eased toward the start's progress)

        // the panel at the right, the start screen's and the loading screen's (the picture's eagle shrine is at the left,
        // its summit at the top right)
        constexpr float Width = 450, Row = 50, Gap = 6, Pad = 18, Head = 150, Foot = 46, Tiny = 1.55f, Small = 2.05f, Title = 3.1f;

        // the picture, scaled to cover the screen
        void Backdrop(const DoorwaysHudRenderContext& context, Ui& ui)
        {
            if (!gPictureTried)
            {
                gPictureTried = true;
                context.Renderer.LoadUiTexture(StartScreenPicture, gPicture, gPictureWidth, gPictureHeight);
            }
            ui.Rect(0, 0, ui.W, ui.H, Palette::Black);
            if (gPicture && gPictureWidth > 0 && gPictureHeight > 0)
            {
                const float scale = (std::max)(ui.W / static_cast<float>(gPictureWidth), ui.H / static_cast<float>(gPictureHeight));
                const float w = static_cast<float>(gPictureWidth) * scale, h = static_cast<float>(gPictureHeight) * scale;
                ui.Image(gPicture.Get(), static_cast<float>(gPictureWidth), static_cast<float>(gPictureHeight), (ui.W - w) * .5f, (ui.H - h) * .5f, w, h, Palette::White);
            }
        }

        // the panel and its head: the wings, the game's name, the words under it
        void Panel(Ui& ui, float& x, float& y, float& w, float& h)
        {
            using namespace Palette;
            const float S = ui.S;
            w = Width * S; h = (Head + Rows * (Row + Gap) + Foot) * S;
            x = ui.W - w - 64 * S; y = (ui.H - h) * .56f;
            ui.Rect(x, y, w, h, Black.Fade(.45f));
            ui.Nine(HudArt::Panel, x, y, w, h, White);
            ui.Icon(HudArt::IconWings, x + w * .5f, y + 40 * S, 46 * S, Silver);
            ui.SpacedCentered(L"CAUCASIAN EAGLE", x + w * .5f, y + 70 * S, Title * S, 3 * S, GoldLight);
            ui.Centered(gSubtitle ? gSubtitle : L"The road to Amirani", x + w * .5f, y + 106 * S, Small * S, Dim);
            ui.Rect(x + Pad * S, y + 134 * S, w - 2 * Pad * S, 1 * S, Gold.Fade(.35f));
        }

        // who made it, always in sight
        void MadeBy(Ui& ui)
        {
            using namespace Palette;
            const float S = ui.S, by = ui.H - 58 * S;
            ui.Rect(0, by - 10 * S, ui.W, 68 * S, Black.Fade(.5f));
            ui.Spaced(L"A GAME BY GIORGI SAMKHARADZE", 64 * S, by, Tiny * S, 2.5f * S, GoldLight);
            ui.Text(L"Built in Doorways, a custom engine founded by Giorgi Samkharadze in February 2026", 64 * S, by + 18 * S, Tiny * S, Dim);
            ui.RightAligned(std::wstring(L"version ") + std::wstring(GameVersion, GameVersion + std::char_traits<char>::length(GameVersion)), ui.W - 64 * S, by + 18 * S, Tiny * S, Faint);
        }

        // What the line under the loading bar says, by the step of the start going on: the engine's steps by their names
        // (App::Initialize, LoadDoorwaysRuntimeScene), the game's by those its Prepare gives them.
        const wchar_t* LoadingLine(const std::string& step)
        {
            struct Entry { const char* Step; const wchar_t* Line; };
            static const Entry entries[] = {
                {"InitializeDoorwaysRuntimeScene", nullptr}, {"scene: mesh", nullptr}, {"scene: bounds", nullptr},   // (the land: below)
                {"scene: collision", L"its ground and its walls"},
                {"ascent: map", L"the ways up the mountain"}, {"ascent: nyxara", L"Nyxara"}, {"ascent: kit", L"her swords and her wings"},
                {"ascent: models", L"towers, nests and cities"}, {"ascent: jars", L"clay jars and souls"}, {"ascent: grass", L"the grass"},
                {"ascent: trees", L"the trees"}, {"ascent: folk", L"the townspeople"}, {"ascent: horses", L"her horses"},
                {"ascent: creatures", L"the creatures"}, {"ascent: places", L"the creatures' places and the rock faces"},
                {"ascent: laying jars", L"the clay jars along the ways"}, {"ascent: laying souls", L"the souls on the towers and the rings"},
                {"ascent: last", L"the last things"},
                {"road: nyxara", L"Nyxara"}, {"road: mountain", L"the Mountain of Amirani"}, {"road: kit", L"her swords and her wings"},
                {"road: nature", L"grass and trees"}, {"road: journey", L"the road to Telavi"}};
            for (const Entry& e : entries)
                if (step == e.Step) return e.Line ? e.Line : gPlayLabel ? L"the mountain" : L"the road";
            return L"the engine";
        }
    }

    void SetPlay(const wchar_t* subtitle, const wchar_t* label, const wchar_t* note) { gSubtitle = subtitle; gPlayLabel = label; gPlayNote = note; }

    void Draw(const DoorwaysHudRenderContext& context, HudTextRenderer& text, bool focused)
    {
        using namespace Palette;
        auto& session = GameSession();
        Ui ui(context, text);
        const float S = ui.S;
        const bool shown = focused;                 // the window is in front

        if (!gForcedRead)
        {   // testing: CAUCASIAN_EAGLE_GUIDE=N on the start screen holds the guide open on page N
            gForcedRead = true;
            char value[16] = {}; size_t length = 0;
            if (getenv_s(&length, value, GuideEnvironmentVariable) == 0 && length > 1 && std::atoi(value) > 0)
            { gForced = true; gGuide = true; gGuidePage = std::clamp(std::atoi(value) - 1, 0, Guide::PageCount - 1); }
        }
        {   // testing (tools/start-shot.ps1): CAUCASIAN_EAGLE_START_SHOT=<a .bmp's path>: the start screen as it is drawn
            // CAUCASIAN_EAGLE_START_SHOT_AFTER seconds (6) after it first shows, the guide's page or the settings window
            // held open in it by their own variables: the game's own frame (the session's FrameCapture); then the program
            // ends. (A picture of the window taken from outside is another program's work, and some antivirus programs
            // stop a script that does it.)
            static std::wstring shot; static bool read = false; static float clock = 0, after = 6;
            if (!read)
            {
                read = true;
                wchar_t value[512] = {};
                if (const DWORD length = GetEnvironmentVariableW(L"CAUCASIAN_EAGLE_START_SHOT", value, 512); length > 0 && length < 512) shot = value;
                wchar_t seconds[32] = {};
                if (const DWORD length = GetEnvironmentVariableW(L"CAUCASIAN_EAGLE_START_SHOT_AFTER", seconds, 32); length > 0 && length < 32)
                    after = std::clamp(static_cast<float>(_wtof(seconds)), .5f, 120.f);
            }
            if (!shot.empty())
            {
                const float before = clock;
                clock += ui.Delta;
                if (before < after && clock >= after) session.FrameCapture = shot;
                if (clock >= after + 1.5f) PostQuitMessage(0);
            }
        }

        Backdrop(context, ui);   // ---- the picture, scaled to cover the screen

        // ---- input (the settings window, while open, takes it all)
        const bool settings = Settings::IsOpen();
        if (settings) { focused = false; gArmed = false; }
        bool pressed[KeyCount] = {};
        bool anyDown = false;
        for (int i = 0; i < KeyCount; ++i)
        {
            const bool down = focused && IsDoorwaysKeyDown(Keys[i]);
            anyDown = anyDown || down;
            pressed[i] = gArmed && down && !gKeys[i];
            gKeys[i] = down;
        }
        const bool mouseDown = focused && (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
        const bool clicked = gArmed && mouseDown && !gMouse;
        gMouse = mouseDown;
        if (!anyDown && !mouseDown && !settings) gArmed = true;
        float mx = -1, my = -1;
        if (focused)
        {
            POINT point{};
            if (GetCursorPos(&point) && ScreenToClient(GetForegroundWindow(), &point)) { mx = static_cast<float>(point.x); my = static_cast<float>(point.y); }
        }

        const bool moved = std::abs(mx - gMouseX) + std::abs(my - gMouseY) > .5f;   // resting on a row, the pointer leaves W and S alone
        gMouseX = mx; gMouseY = my;

        // ---- the panel at the right
        struct Entry { const wchar_t* Label; const wchar_t* Note; };
        const bool progress = !gPlayLabel && GetJourney().HasProgress();
        const Entry entries[Rows] = {
            {gPlayLabel ? gPlayLabel : progress ? L"Continue the journey" : L"Begin the journey", gPlayLabel ? gPlayNote : progress ? L"last arena won" : L"the road to Telavi"},
            {L"Settings", L"picture, sound, mouse"}, {L"Guide", L"how to play, what it needs"},
            {L"Credits", L"who made it"}, {L"Leave the game", L""}};
        float x = 0, y = 0, w = 0, h = 0;
        Panel(ui, x, y, w, h);

        int take = -1;
        float cy = y + Head * S;
        for (int i = 0; i < Rows; ++i)
        {
            const float cx = x + Pad * S, cw = w - 2 * Pad * S, ch = Row * S;
            if (!gGuide && mx >= cx && mx <= cx + cw && my >= cy && my <= cy + ch)
            {
                if ((moved || clicked) && gRow != i) { gRow = i; Sound::PlayUi("ui/move", .5f); }
                if (clicked) take = i;
            }
            const bool selected = i == gRow;
            ui.Rect(cx, cy, cw, ch, Well.Fade(selected ? .92f : .6f));
            const Color edge = selected ? GoldLight.Fade(.75f + .25f * std::sin(ui.Time * 4)) : Gold.Fade(.25f);
            const float line = (selected ? 2 : 1) * S;
            ui.Rect(cx, cy, cw, line, edge); ui.Rect(cx, cy + ch - line, cw, line, edge);
            ui.Rect(cx, cy, line, ch, edge); ui.Rect(cx + cw - line, cy, line, ch, edge);
            ui.Icon(HudArt::Diamond, cx + 20 * S, cy + ch * .5f, (selected ? 13 : 9) * S, (selected ? GoldLight : Faint));
            const Color ink = i == Rows - 1 ? (selected ? Red : Dim) : (selected ? Ink : Dim);
            ui.Text(entries[i].Label, cx + 40 * S, cy + (ch - ui.Height(Small * S)) * .5f, Small * S, ink);
            // (the note only where it fits beside the label: "Climb the Eagle's Ascent" ran into its note)
            if (cx + 40 * S + ui.Width(entries[i].Label, Small * S) + 16 * S + ui.Width(entries[i].Note, Tiny * S) <= cx + cw - 14 * S)
                ui.RightAligned(entries[i].Note, cx + cw - 14 * S, cy + (ch - ui.Height(Tiny * S)) * .5f, Tiny * S, selected ? Dim : Faint);
            cy += (Row + Gap) * S;
        }
        ui.Centered(L"W  S  or the mouse      ENTER  take", x + w * .5f, cy + 12 * S, Tiny * S, Dim);

        MadeBy(ui);   // ---- who made it, always in sight

        // ---- keys
        if (gGuide)
        {
            const int turn = (pressed[9] || pressed[10] ? 1 : 0) - (pressed[7] || pressed[8] ? 1 : 0);
            const int page = std::clamp(gGuidePage + turn, 0, Guide::PageCount - 1);
            if (page != gGuidePage) { gGuidePage = page; Sound::PlayUi("ui/page", .6f); }
            if ((pressed[6] || pressed[4]) && !gForced) { gGuide = false; Sound::PlayUi("ui/close", .7f); }
        }
        else
        {
            const int move = (pressed[2] || pressed[3] ? 1 : 0) - (pressed[0] || pressed[1] ? 1 : 0);
            if (move != 0) { gRow = (gRow + move + Rows) % Rows; Sound::PlayUi("ui/move", .5f); }
            if (pressed[4] || pressed[5]) take = gRow;
            using Start = Doorways::DoorwaysGameSession::Start;
            switch (take)
            {
            case 0: session.StartRequest = Start::Play; gArmed = false; break;
            case 1: Settings::Open(); gArmed = false; break;                  // the game's own window; the engine's screens are not used
            case 2: gGuide = true; gGuidePage = 0; Sound::PlayUi("ui/open", .7f); break;
            case 3: gGuide = true; gGuidePage = Guide::PageCount - 1; Sound::PlayUi("ui/open", .7f); break;   // the last page says who made it
            case 4: session.StartRequest = Start::Exit; break;
            default: break;
            }
        }
        gGuideFade = std::clamp(gGuideFade + (gGuide ? 1.f : -1.f) * ui.Delta / JournalFadeSeconds, 0.f, 1.f);
        Guide::Draw(ui, gGuidePage, gGuideFade);
        Settings::Draw(ui, shown, true);
    }

    std::vector<Doorways::DoorwaysLoadingStep> LoadingSteps(bool ascent)
    {
        // Seconds each step took where it was measured (2026-11-29, tools/load-test.ps1, a warm disk; the whole start
        // 15.5 s): the first start's bar is reckoned from these, every later one from that computer's own last start
        // (the engine keeps them beside the player's settings: DoorwaysLoading.h). A step not named here counts as
        // long as it takes.
        std::vector<Doorways::DoorwaysLoadingStep> steps = {
            {"InitWindow", .01f}, {"mRenderer.Initialize", .24f}, {"InitializeSettings", .15f}, {"mRenderer.BuildShaders", 3.5f},
            {"mRenderer.BuildGeometry", .03f}, {"mRenderer.BuildTextures", .18f}, {"InitializeDoorwaysRuntimeScene", .18f}};
        if (ascent)
            steps.insert(steps.end(), {{"scene: mesh", .71f}, {"scene: collision", .16f}, {"ascent: map", .3f}, {"ascent: nyxara", .75f},
                {"ascent: kit", .05f}, {"ascent: models", .35f}, {"ascent: jars", .04f}, {"ascent: grass", .02f}, {"ascent: trees", 2.56f},
                {"ascent: folk", .46f}, {"ascent: horses", .1f}, {"ascent: creatures", .37f}, {"ascent: places", 2.14f},
                {"ascent: laying jars", .29f}, {"ascent: laying souls", 2.83f}, {"ascent: last", .05f}});
        else   // (the road: 8 s)
            steps.insert(steps.end(), {{"scene: mesh", .1f}, {"scene: collision", .04f}, {"road: nyxara", .79f}, {"road: mountain", .19f},
                {"road: nature", .03f}, {"road: journey", 2.43f}});
        return steps;
    }

    void DrawLoading(const DoorwaysHudRenderContext& context, HudTextRenderer& text, float progress, const std::string& step)
    {
        using namespace Palette;
        std::string missing;
        Ui::LoadArt(context.Renderer, missing);   // (the HUD's artwork, here if this is its first use; Prepare asks again, and says if it is missing)
        Ui ui(context, text);
        const float S = ui.S;
        Backdrop(context, ui);
        float x = 0, y = 0, w = 0, h = 0;
        Panel(ui, x, y, w, h);
        // where the start screen's rows will stand: LOADING, the bar, and what is being made ready
        const float middle = y + (Head + Rows * (Row + Gap) * .5f) * S, cx = x + w * .5f;
        // (the bar eased toward the start's progress, never back; by a loading frame's own real time: they come unevenly
        // while great files are read, and the interface's own time between frames stops at a tenth of a second)
        using Clock = std::chrono::steady_clock;
        static Clock::time_point drawn = Clock::now();
        const Clock::time_point drawing = Clock::now();
        const float since = (std::min)(std::chrono::duration<float>(drawing - drawn).count(), 1.f);
        drawn = drawing;
        gLoadingBar = std::clamp(gLoadingBar + (progress - gLoadingBar) * (1 - std::exp(-since * 8)), gLoadingBar, 1.f);
        ui.SpacedCentered(L"LOADING", cx, middle - 46 * S, Small * S, 6 * S, GoldLight.Fade(.8f + .2f * std::sin(ui.Time * 3)));
        const float bw = w - 4 * Pad * S, bh = 16 * S;
        ui.Bar(cx - bw * .5f, middle - bh * .5f, bw, bh, gLoadingBar, Gold);
        ui.Centered(LoadingLine(step), cx, middle + 24 * S, Tiny * S, Dim);
        MadeBy(ui);
        // a test's pictures of it (CAUCASIAN_EAGLE_LOADING_SHOTS=<folder>): its first frame, and as the start passes each quarter
        static const std::wstring shots = []
        {
            wchar_t value[512] = {};
            const DWORD length = GetEnvironmentVariableW(L"CAUCASIAN_EAGLE_LOADING_SHOTS", value, 512);
            return length > 0 && length < 512 ? std::wstring(value) : std::wstring();
        }();
        static int shot = 0;
        constexpr float Marks[] = {0.f, .25f, .5f, .75f, .97f};
        auto& session = GameSession();
        if (!shots.empty() && shot < 5 && progress >= Marks[shot] && session.LoadingCapture.empty())
        {
            std::error_code ignored;
            std::filesystem::create_directories(shots, ignored);
            session.LoadingCapture = (std::filesystem::path(shots) / (L"loading_" + std::to_wstring(shot) + L".bmp")).wstring();
            ++shot;
        }
    }
}
