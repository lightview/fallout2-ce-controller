#include "controller_ui.h"
#include "color.h"
#include "fps_limiter.h"
#include "game.h"
#include "gamepad.h"
#include "kb.h"
#include "text_font.h"
#include "window_manager.h"

#include <cassert>
#include <cstring>
#include <cstdio>
#include <string>
#include <vector>

namespace fallout {
Settings settings;
unsigned char _colorTable[32768];
int _game_user_wants_to_quit = 0;
int GameMode::currentGameMode = 0;
void GameMode::enterGameMode(int value) { currentGameMode |= value; }
void GameMode::exitGameMode(int value) { currentGameMode &= ~value; }
ScopedGameMode::ScopedGameMode(int value) : gameMode(value) { GameMode::enterGameMode(value); }
ScopedGameMode::~ScopedGameMode() { GameMode::exitGameMode(gameMode); }
FpsLimiter::FpsLimiter(unsigned int fps) : _fps(fps), _ticks(0) { }
void FpsLimiter::mark() { }
void FpsLimiter::throttle() const { }
FpsLimiter sharedFpsLimiter;
static int width = 640, height = 480, font = 103, ends = 0, writes = 0;
static bool iso = true, cycling = true, hidden = true, failSave = false, failWindow = false;
static std::vector<unsigned char> pixels;
static std::vector<int> keys;
static size_t index;
static std::string storedLanguage;
static bool sawEnglish, sawRussian, sawError;
bool settingsSave() { writes++; storedLanguage = settings.system.controller_ui_language; return !failSave; }
bool isoDisable() { bool old = iso; iso = false; return old; }
void isoEnable() { iso = true; }
bool colorCycleEnabled() { return cycling; }
void colorCycleDisable() { cycling = false; }
void colorCycleEnable() { cycling = true; }
bool cursorIsHidden() { return hidden; }
void mouseShowCursor() { hidden = false; }
void mouseHideCursor() { hidden = true; }
void gameMouseObjectsHide() { }
void gameMouseObjectsShow() { }
bool gameMouseObjectsIsVisible() { return true; }
void gamepadBeginUiInput() { }
void gamepadEndUiInput() { ends++; }
void renderPresent() { }
int screenGetWidth() { return width; }
int screenGetHeight() { return height; }
int fontGetCurrent() { return font; }
void fontSetCurrent(int value) { font = value; }
int windowCreate(int x, int y, int w, int h, int, int flags)
{
    assert(x >= 0 && y >= 0 && x + w <= width && y + h <= height);
    assert(w == 616 && h == 424 && flags == (WINDOW_MODAL | WINDOW_MOVE_ON_TOP));
    pixels.assign(w * h + 16, 0xcc);
    return failWindow ? -1 : 1;
}
void windowDestroy(int win) { assert(win == 1); }
unsigned char* windowGetBuffer(int win) { assert(win == 1); return pixels.data(); }
void windowRefresh(int win)
{
    assert(win == 1);
    for (size_t i = pixels.size() - 16; i < pixels.size(); i++) assert(pixels[i] == 0xcc);
}
int buttonCreate(int win, int x, int y, int w, int h, int, int, int, int event,
    unsigned char*, unsigned char*, unsigned char*, int)
{
    assert(win == 1 && x >= 0 && x + w <= 616 && y >= 0 && y + h <= 424);
    assert(event == KEY_ARROW_LEFT || event == KEY_ARROW_RIGHT || event == KEY_LOWERCASE_L || event == KEY_ESCAPE);
    return 1;
}
int gamepadUiGetInput(UiGamepadContext context)
{
    assert(context == UiGamepadContext::Help && index < keys.size());
    assert(!iso && !cycling && !hidden && (GameMode::getCurrentGameMode() & GameMode::kHelp));
    return keys[index++];
}
static void drawText(unsigned char* dest, const char* text, int length, int pitch, int)
{
    auto offset = dest - pixels.data();
    assert(font == 101 && pitch == 616 && offset >= 0 && offset < 616 * 424);
    assert(length > 0 && offset % pitch + length <= pitch && offset / pitch + 9 <= 424);
    assert(std::strlen(text) * 6 <= static_cast<size_t>(length));
    sawEnglish |= std::strstr(text, "START HERE") != nullptr;
    sawRussian |= std::strstr(text, "\xD1\x20\xD7\xC5\xC3\xCE") != nullptr;
    sawError |= std::strstr(text, "Session only") != nullptr
        || std::strstr(text, "\xD2\xEE\xEB\xFC\xEA\xEE") != nullptr;
}
FontManagerDrawTextProc* fontDrawText = drawText;
static void run(std::vector<int> events)
{
    keys = events; index = 0;
    int before = ends;
    controllerHelpShow();
    assert(index == keys.size() && ends == before + 1 && font == 103);
    assert(GameMode::getCurrentGameMode() == 0);
}
} // namespace fallout

int main()
{
    using namespace fallout;
    settings.system.language = "english";
    assert(!controllerUiRussian());
    settings.system.language = "russian";
    assert(controllerUiRussian());
    settings.system.controller_ui_language = "english";
    assert(!controllerUiRussian() && std::strcmp(controllerUiText("en", "ru"), "en") == 0);
    settings.system.language = "german";
    settings.system.controller_ui_language = "invalid";
    assert(!controllerUiRussian());
    settings.system.controller_ui_language = "russian";
    assert(controllerUiRussian());
    for (const char* language : { "english", "russian" }) {
        settings.system.controller_ui_language = language;
        std::vector<int> events(9, KEY_ARROW_RIGHT);
        events.push_back(KEY_ARROW_LEFT); events.push_back(KEY_RETURN);
        run(events);
        assert(iso && cycling && hidden);
    }
    assert(sawEnglish && sawRussian);
    width = 1280; height = 800;
    settings.system.controller_ui_language = "auto";
    run({ KEY_LOWERCASE_L, KEY_ESCAPE });
    assert(writes == 1 && storedLanguage == "english");
    failSave = true;
    run({ KEY_LOWERCASE_L, KEY_ESCAPE });
    assert(writes == 2 && sawError && settings.system.controller_ui_language == "russian");
    failSave = false;
    run({ KEY_LOWERCASE_L, KEY_ESCAPE });
    assert(storedLanguage == "auto");
    iso = false; cycling = false; hidden = false;
    run({ KEY_ESCAPE });
    assert(!iso && !cycling && !hidden);
    failWindow = true;
    run({});
    assert(!iso && !cycling && !hidden);
    puts("controller UI: languages, all pages, bounds, save failure, modal restoration passed");
}
