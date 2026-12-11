#include "controller_ui.h"

#include <cstdio>

#include "color.h"
#include "cycle.h"
#include "draw.h"
#include "game.h"
#include "game_mouse.h"
#include "gamepad.h"
#include "input.h"
#include "kb.h"
#include "map.h"
#include "mouse.h"
#include "svga.h"
#include "text_font.h"
#include "window_manager.h"

namespace fallout {
namespace {
#include "controller_help_data.h"
constexpr int kWidth = 616;
constexpr int kHeight = 424;
constexpr int kPages = sizeof(kHelpPages) / sizeof(kHelpPages[0]);
const char* label(const HelpText& text) { return controllerUiText(text.en, text.ru); }
} // namespace

void controllerHelpShow()
{
    ScopedGameMode mode(GameMode::kHelp);
    bool isoWasEnabled = isoDisable();
    bool cycling = colorCycleEnabled();
    colorCycleDisable();
    bool hidden = cursorIsHidden();
    bool worldCursorVisible = isoWasEnabled && gameMouseObjectsIsVisible();
    if (isoWasEnabled) gameMouseObjectsHide();
    mouseShowCursor();
    int window = windowCreate((screenGetWidth() - kWidth) / 2,
        (screenGetHeight() - kHeight) / 2, kWidth, kHeight, 0,
        WINDOW_MODAL | WINDOW_MOVE_ON_TOP);
    if (window != -1) {
        int previousFont = fontGetCurrent();
        fontSetCurrent(101);
        // Full-width, labelled mouse targets share keyboard/pad events.
        const int events[] = { KEY_ARROW_LEFT, KEY_ARROW_RIGHT, KEY_LOWERCASE_L, KEY_ESCAPE };
        for (int i = 0; i < 4; i++) {
            buttonCreate(window, 12 + i * 148, 389, 146, 24,
                -1, -1, -1, events[i], nullptr, nullptr, nullptr, 0);
        }
        int page = 0;
        bool saved = true;
        gamepadBeginUiInput();
        while (_game_user_wants_to_quit == 0) {
            sharedFpsLimiter.mark();
            auto* buffer = windowGetBuffer(window);
            bufferFill(buffer, kWidth, kHeight, kWidth, _colorTable[1057]);
            bufferDrawRectShadowed(buffer, kWidth, 0, 0, kWidth - 1, kHeight - 1,
                _colorTable[15855], _colorTable[4228]);
            bufferDrawRect(buffer, kWidth, 4, 4, kWidth - 5, kHeight - 5, _colorTable[2114]);
            auto text = [&](int x, int y, const char* value) {
                fontDrawText(buffer + y * kWidth + x, value, kWidth - x - 16, kWidth, _colorTable[992]);
            };
            char title[140];
            snprintf(title, sizeof(title), "%d/%d  %s", page + 1, kPages, label(kHelpPages[page].title));
            text(18, 18, title);
            text(18, 42, "FALLOUT 2 CE / CONTROLLER PREVIEW / BUILD 60");
            for (int i = 0; i < kHelpPages[page].count; i++) {
                text(18, 68 + i * 18, label(kHelpPages[page].lines[i]));
            }
            const auto& language = settings.system.controller_ui_language;
            const char* name = language == "english" ? "ENGLISH" : language == "russian" ? "RUSSIAN"
                : controllerUiRussian() ? "AUTO (RUSSIAN)" : "AUTO (ENGLISH)";
            snprintf(title, sizeof(title), "UI: %s  |  fallout2.cfg [controller] ui_language", name);
            text(18, 352, title);
            if (!saved) text(18, 373, controllerUiText("Session only: cannot save fallout2.cfg", "\xD2\xEE\xEB\xFC\xEA\xEE\x20\xFD\xF2\xEE\xF2\x20\xE7\xE0\xEF\xF3\xF1\xEA\x3A\x20\xED\xE5\x20\xF3\xE4\xE0\xEB\xEE\xF1\xFC\x20\xF1\xEE\xF5\xF0\xE0\xED\xE8\xF2\xFC\x20\x66\x61\x6C\x6C\x6F\x75\x74\x32\x2E\x63\x66\x67"));
            text(18, 398, "< / L1");
            text(166, 398, "> / R1");
            text(314, 398, "Y / L: EN / RU");
            text(462, 398, "B / Esc: OK");
            windowRefresh(window);
            int key = gamepadUiGetInput(UiGamepadContext::Help);
            if (key == KEY_ESCAPE || key == KEY_RETURN || key == KEY_F1) break;
            if (key == KEY_ARROW_LEFT) page = (page + kPages - 1) % kPages;
            if (key == KEY_ARROW_RIGHT) page = (page + 1) % kPages;
            if (key == KEY_LOWERCASE_L || key == KEY_UPPERCASE_L) {
                auto& setting = settings.system.controller_ui_language;
                setting = setting == "english" ? "russian" : setting == "russian" ? "auto" : "english";
                saved = settingsSave();
            }
            renderPresent();
            sharedFpsLimiter.throttle();
        }
        windowDestroy(window);
        fontSetCurrent(previousFont);
    }
    if (hidden) mouseHideCursor();
    if (worldCursorVisible) gameMouseObjectsShow();
    if (cycling) colorCycleEnable();
    if (isoWasEnabled) isoEnable();
    gamepadEndUiInput();
}
} // namespace fallout
