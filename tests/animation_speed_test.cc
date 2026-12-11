#include "animation_speed.h"
#include "game.h"
#include "object.h"
#include "settings.h"
#include "text_font.h"
#include "window_manager.h"

#include <cassert>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace fallout {
static Object dude;
Object* gDude = &dude;
int gIsoWindow = 1;
Settings settings;
unsigned char _colorTable[32768];
int GameMode::currentGameMode = 0;
void GameMode::enterGameMode(int mode) { currentGameMode |= mode; }
void GameMode::exitGameMode(int mode) { currentGameMode &= ~mode; }
static bool connected = true, isoDisabled = false, modal = false;
static int width = 640, height = 480, huds = 0, font = 0, refreshes = 0;
static std::string label;
struct TestWindow { int width; std::vector<unsigned char> buffer; };
static std::map<int, TestWindow> windows;
static int nextWindow = 100;
bool gamepadIsConnected() { return connected; }
bool gamepadIsUiModalActive() { return modal; }
bool isoIsDisabled() { return isoDisabled; }
int screenGetWidth() { return width; }
int screenGetHeight() { return height; }
int windowCreate(int x, int y, int w, int h, int, int flags) {
    assert(x >= 0 && y >= 0 && x + w <= width && y + h <= height - 100);
    assert(flags == WINDOW_DONT_MOVE_TOP || flags == (WINDOW_MOVE_ON_TOP | WINDOW_MODAL));
    huds++;
    int id = nextWindow++;
    windows[id] = { w, std::vector<unsigned char>(w * h + 16, 0xcc) };
    return id;
}
void windowDestroy(int id) { assert(windows.erase(id) == 1); huds--; }
unsigned char* windowGetBuffer(int id) { return windows.at(id).buffer.data(); }
void windowRefresh(int id) {
    refreshes++;
    auto& buffer = windows.at(id).buffer;
    for (size_t i = buffer.size() - 16; i < buffer.size(); i++) assert(buffer[i] == 0xcc);
}
int fontGetCurrent() { return font; }
void fontSetCurrent(int value) { font = value; }
static void drawText(unsigned char* dest, const char* text, int length, int pitch, int) {
    assert(font == 101);
    bool found = false;
    for (auto& pair : windows) {
        auto& buffer = pair.second.buffer;
        if (dest >= buffer.data() && dest < buffer.data() + buffer.size()) {
            assert(dest + 9 * pitch + length < buffer.data() + buffer.size() - 16);
            found = true;
        }
    }
    assert(found);
    if (pitch == 144) label = text;
}
FontManagerDrawTextProc* fontDrawText = drawText;
static int stringWidth(const char* text) { return static_cast<int>(strlen(text)) * 6; }
FontManagerGetStringWidthProc* fontGetStringWidth = stringWidth;
static void setSpeed(int speed) {
    animationSpeedQueueSelection(speed); animationSpeedApplyPending();
}
} // namespace fallout

int main()
{
    using namespace fallout;
    AnimationSpeedInput previous, input;
    input.menu = true;
    auto command = animationSpeedPoll(previous, input, true, false);
    assert(command.action == ANIMATION_SPEED_OPEN && command.consume);
    assert(animationSpeedPoll(previous, input, true, true).action == ANIMATION_SPEED_NONE);
    input.menu = false;
    animationSpeedPoll(previous, input, true, true);
    input.up = true;
    assert(animationSpeedPoll(previous, input, true, true).action == ANIMATION_SPEED_FIVE);
    assert(animationSpeedPoll(previous, input, true, false).action == ANIMATION_SPEED_NONE);
    input = {}; previous = {};
    input.menu = true;
    assert(animationSpeedPoll(previous, input, false, false).action == ANIMATION_SPEED_NONE);
    assert(animationSpeedPoll(previous, input, true, false).action == ANIMATION_SPEED_NONE); // Held R3 returning from UI.
    input = {}; animationSpeedPoll(previous, input, true, false);
    input.menu = true;
    assert(animationSpeedPoll(previous, input, true, false).action == ANIMATION_SPEED_OPEN);
    input = {}; animationSpeedPoll(previous, input, true, true);
    input.cancel = true;
    assert(animationSpeedPoll(previous, input, true, true).action == ANIMATION_SPEED_CLOSE);
    assert(animationSpeedPoll(previous, input, true, false).action == ANIMATION_SPEED_NONE);

    animationSpeedReset();
    animationSpeedRender(); assert(label == "Animation: 1x" && huds == 1 && font == 0);
    const int expected[] = { 2, 3, 5, 1 };
    for (int speed : expected) {
        int before = animationSpeedGetMultiplier();
        animationSpeedQueueSelection(speed); assert(animationSpeedGetMultiplier() == before);
        animationSpeedRender();
        assert(animationSpeedGetMultiplier() == speed && label.find(std::to_string(speed) + "x") != std::string::npos);
    }
    int drawn = refreshes;
    animationSpeedRender(); assert(refreshes == drawn); // No continuous redraw.
    animationSpeedQueueSelection(99); // Invalid selection leaves the preference alone.
    animationSpeedApplyPending(); assert(animationSpeedGetMultiplier() == 1);
    const int actions[] = { ANIMATION_SPEED_ONE, ANIMATION_SPEED_TWO, ANIMATION_SPEED_THREE, ANIMATION_SPEED_FIVE };
    const int factors[] = { 1, 2, 3, 5 };
    for (int i = 0; i < 4; i++) {
        animationSpeedQueueCommand(ANIMATION_SPEED_OPEN);
        animationSpeedRender(); assert(huds == 2 && animationSpeedMenuIsOpen());
        AnimationSpeedInput old, chosen;
        if (i == 0) chosen.down = true;
        if (i == 1) chosen.left = true;
        if (i == 2) chosen.right = true;
        if (i == 3) chosen.up = true;
        auto picked = animationSpeedPoll(old, chosen, true, true);
        assert(picked.action == actions[i] && picked.consume);
        animationSpeedQueueCommand(picked.action);
        animationSpeedRender(); assert(huds == 1 && !animationSpeedMenuIsOpen() && animationSpeedGetMultiplier() == factors[i]);
    }
    animationSpeedQueueCommand(ANIMATION_SPEED_OPEN); animationSpeedRender(); assert(huds == 2);
    animationSpeedQueueCommand(ANIMATION_SPEED_CLOSE); animationSpeedRender();
    assert(huds == 1 && animationSpeedGetMultiplier() == 5); // B/R3 cancels without changing speed.
    setSpeed(1);

    unsigned int stamp = 1000;
    assert(!animationSpeedFrameDue(1099, stamp, 100));
    assert(animationSpeedFrameDue(1100, stamp, 100) && stamp == 1100);
    assert(animationSpeedFrameDue(1300, stamp, 100) && stamp == 1300); // Original 1x drops frame debt.
    setSpeed(5); stamp = 1000;
    for (int i = 0; i < 4; i++) assert(animationSpeedFrameDue(1080, stamp, 100));
    assert(stamp == 1080 && !animationSpeedFrameDue(1080, stamp, 100));
    stamp = 1000;
    assert(animationSpeedFrameDue(2000, stamp, 100) && stamp == 2000); // No burst after a menu/stall.
    assert(!animationSpeedFrameDue(2000, stamp, 100));
    stamp = 0;
    assert(animationSpeedFrameDue(5000, stamp, 100) && stamp == 5000); // First frame starts fresh.
    stamp = 0xfffffff0U;
    assert(animationSpeedFrameDue(4, stamp, 100) && stamp == 4); // SDL tick wrap.
    stamp = 1000;
    assert(!animationSpeedFrameDue(1000, stamp, 0));
    assert(animationSpeedFrameDue(1001, stamp, 0));
    setSpeed(1); stamp = 1000;
    assert(!animationSpeedFrameDue(1050, stamp, 100));
    setSpeed(5);
    assert(animationSpeedFrameDue(1060, stamp, 100)); // Applies to an already-running animation.

    GameMode::enterGameMode(GameMode::kInventory);
    animationSpeedRender(); assert(huds == 0 && animationSpeedGetMultiplier() == 5);
    GameMode::exitGameMode(GameMode::kInventory);
    GameMode::enterGameMode(GameMode::kCombat); // Visible/usable on enemy turns too.
    assert(animationSpeedWorldAvailable());
    animationSpeedRender(); assert(huds == 1);
    GameMode::exitGameMode(GameMode::kCombat);
    modal = true; animationSpeedRender(); assert(huds == 0);
    modal = false; isoDisabled = true; animationSpeedRender(); assert(huds == 0);
    isoDisabled = false;
    width = 1280; height = 800; settings.system.language = "russian";
    animationSpeedRender(); assert(huds == 1 && label.find("5x") != std::string::npos && static_cast<unsigned char>(label[0]) == 0xc0);
    animationSpeedQueueCommand(ANIMATION_SPEED_OPEN); animationSpeedRender(); assert(huds == 2);
    modal = true; animationSpeedRender(); assert(huds == 0 && !animationSpeedMenuIsOpen());
    modal = false; animationSpeedRender();
    animationSpeedCloseHud(); assert(huds == 0 && animationSpeedGetMultiplier() == 5); // Load preserves session preference.
    animationSpeedRender(); assert(huds == 1);
    animationSpeedReset(); connected = false;
    animationSpeedRender(); assert(huds == 0 && animationSpeedGetMultiplier() == 1);
    puts("animation speed: direct menu/queue/cancel/held controls, deadlines/catch-up/wrap and HUD bounds/lifecycle OK");
}
