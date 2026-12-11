#include "gamepad_text_input.h"
#include "color.h"
#include "fps_limiter.h"
#include "gamepad.h"
#include "kb.h"
#include "text_font.h"
#include "window_manager.h"

#include <cassert>
#include <cstring>
#include <cstdio>
#include <vector>

namespace fallout {

unsigned char _colorTable[32768];
int _game_user_wants_to_quit = 0;
FpsLimiter::FpsLimiter(unsigned int fps) : _fps(fps), _ticks(0) { }
void FpsLimiter::mark() { }
void FpsLimiter::throttle() const { }
FpsLimiter sharedFpsLimiter;
static int screenWidth = 1280;
static int screenHeight = 800;
static int currentFont = 103;
static std::vector<unsigned char> pixels;
static std::vector<int> inputs;
static size_t cursor;
int screenGetWidth() { return screenWidth; }
int screenGetHeight() { return screenHeight; }
int fontGetCurrent() { return currentFont; }
void fontSetCurrent(int font) { currentFont = font; }
void renderPresent() { }
void gamepadBeginUiInput() { }
int gamepadUiGetInput(UiGamepadContext context)
{
    assert(context == UiGamepadContext::Text && cursor < inputs.size());
    return inputs[cursor++];
}
int windowCreate(int x, int y, int width, int height, int, int)
{
    assert(x >= 0 && y >= 0 && x + width <= screenWidth && y + height <= screenHeight);
    assert(width == 536 && height == 238);
    pixels.assign(width * height, 0);
    return 1;
}
void windowDestroy(int win) { assert(win == 1); }
void windowRefresh(int win) { assert(win == 1); }
unsigned char* windowGetBuffer(int win) { assert(win == 1); return pixels.data(); }
int buttonCreate(int win, int x, int y, int width, int height, int, int, int, int,
    unsigned char*, unsigned char*, unsigned char*, int)
{
    assert(win == 1 && x >= 0 && y >= 0 && x + width <= 536 && y + height <= 238);
    return 1;
}
static void drawText(unsigned char* dest, const char*, int length, int pitch, int)
{
    auto offset = dest - pixels.data();
    assert(pitch == 536 && offset >= 0 && offset < static_cast<int>(pixels.size()));
    assert(length > 0 && offset % pitch + length <= pitch);
    assert(offset / pitch + 9 <= 238);
}
FontManagerDrawTextProc* fontDrawText = drawText;
static int run(char* name, std::vector<int> keys)
{
    inputs = keys;
    cursor = 0;
    int result = gamepadEditName(name, 11);
    assert(cursor == inputs.size() && currentFont == 103);
    return result;
}

} // namespace fallout

int main()
{
    using namespace fallout;
    char name[64] = "";
    assert(run(name, { UI_ACTIVATE, KEY_ARROW_RIGHT, UI_ACTIVATE, KEY_BACKSPACE,
        UI_TEXT_CASE, UI_ACTIVATE, UI_TEXT_LANGUAGE, UI_ACTIVATE, KEY_RETURN }) == 0);
    assert(std::strcmp(name, "Qw\xF6") == 0);
    std::strcpy(name, "Old");
    assert(run(name, { UI_ACTIVATE, KEY_ESCAPE, KEY_DELETE }) == -1);
    assert(std::strcmp(name, "Old") == 0);
    name[0] = 0;
    assert(run(name, { UI_ACTIVATE, KEY_ESCAPE, UI_ACTIVATE }) == 0);
    assert(std::strcmp(name, "Q") == 0); // B then OK preserves the draft.
    name[0] = 0;
    assert(run(name, { UI_ACTIVATE, KEY_ESCAPE, KEY_ESCAPE, KEY_ARROW_RIGHT, UI_ACTIVATE, KEY_RETURN }) == 0);
    assert(std::strcmp(name, "QW") == 0); // B in the prompt resumes editing.
    std::strcpy(name, "Same");
    assert(run(name, { KEY_ESCAPE }) == -1 && std::strcmp(name, "Same") == 0);
    name[0] = 0;
    std::vector<int> many(20, UI_ACTIVATE);
    many.push_back(KEY_RETURN);
    assert(run(name, many) == 0 && std::strlen(name) == 11);
    screenWidth = 640;
    screenHeight = 480;
    name[0] = 0;
    assert(run(name, { KEY_RETURN, UI_ACTIVATE, KEY_RETURN }) == 0);
    assert(std::strcmp(name, "Q") == 0);
    name[0] = 0;
    assert(run(name, { 18203, KEY_RETURN }) == 0 && std::strcmp(name, "3") == 0);
    name[0] = 0;
    assert(run(name, { 'Z', KEY_SPACE, 'q', KEY_RETURN }) == 0 && std::strcmp(name, "Z q") == 0);
    name[0] = 0;
    std::vector<int> qwerty;
    for (int i = 13; i < 23; i++) qwerty.push_back(18200 + i);
    qwerty.push_back(KEY_RETURN);
    assert(run(name, qwerty) == 0 && std::strcmp(name, "QWERTYUIOP") == 0);
    name[0] = 0;
    std::vector<int> russian = { UI_TEXT_LANGUAGE };
    for (int i = 13; i < 24; i++) russian.push_back(18200 + i);
    russian.push_back(KEY_RETURN);
    assert(run(name, russian) == 0);
    assert(std::strcmp(name, "\xC9\xD6\xD3\xCA\xC5\xCD\xC3\xD8\xD9\xC7\xD5") == 0);
    puts("PASS: real name dialog, letters/case/language/delete, max length, cancellation, empty confirmation, mouse/keyboard, 640x480/1280x800 geometry.");
}
