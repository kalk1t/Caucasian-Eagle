#pragma once

// The game's own start screen (StartScreen.cpp): the rendered picture, a menu in Nyxara's panel style,
// the guide and the credits, and the line that says who made the game and the engine.

#include "DoorwaysLoading.h"

#include <string>
#include <vector>

struct DoorwaysHudRenderContext;
class HudTextRenderer;

namespace CaucasianEagle::StartScreen
{
    void Draw(const DoorwaysHudRenderContext& context, HudTextRenderer& text, bool focused);
    // Another way into the game than the road (the Eagle's Ascent): the words under the title and on the first row.
    // Not called: the road's own words.
    void SetPlay(const wchar_t* subtitle, const wchar_t* label, const wchar_t* note);

    // The loading screen while the program starts (0.5.6, the owner: "i want the loading screen and loading bar when .exe
    // file is starting"; the engine's DoorwaysGameSession::LoadingScreen): the start screen's own picture and panel, and
    // where its rows will stand LOADING, a bar, and a line of what is being made ready. 'progress' is 0 to 1, 'step' the
    // step of the start going on (the engine's, or the game's own: DoorwaysLoading.h).
    void DrawLoading(const DoorwaysHudRenderContext& context, HudTextRenderer& text, float progress, const std::string& step);
    // How long each step of the start took where the game was measured: the bar's measure at a computer's first start
    // (after it, that computer's own times). 'ascent': the Eagle's Ascent's steps, else the road's.
    std::vector<Doorways::DoorwaysLoadingStep> LoadingSteps(bool ascent);
}
