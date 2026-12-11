#include "animation_speed.h"
#include "controller_ui.h"

#include <algorithm>
#include <cstdio>

#include "color.h"
#include "draw.h"
#include "game.h"
#include "gamepad.h"
#include "map.h"
#include "object.h"
#include "settings.h"
#include "svga.h"
#include "text_font.h"
#include "window_manager.h"

namespace fallout {
namespace {
constexpr int kSpeeds[] = { 1, 2, 3, 5 };
constexpr int kHudWidth = 144;
constexpr int kHudHeight = 24;
constexpr int kMenuWidth = 224;
constexpr int kMenuHeight = 106;
int gSpeedIndex = 0;
int gPendingIndex = -1;
int gHud = -1;
int gMenuHud = -1;
bool gMenuOpen = false;
int gDrawnSpeed = -1;
int gMenuDrawnSpeed = -1;
int gScreenWidth = 0;
int gScreenHeight = 0;

void closeHud()
{
    if (gHud != -1) windowDestroy(gHud);
    gHud = -1;
    gDrawnSpeed = -1;
}

void closeMenu()
{
    if (gMenuHud != -1) windowDestroy(gMenuHud);
    gMenuHud = -1;
    gMenuDrawnSpeed = -1;
}

void frame(unsigned char* buffer, int width, int height)
{
    bufferFill(buffer, width, height, width, _colorTable[1057]);
    bufferDrawRectShadowed(buffer, width, 0, 0, width - 1, height - 1,
        _colorTable[15855], _colorTable[4228]);
    bufferDrawRect(buffer, width, 3, 3, width - 4, height - 4, _colorTable[2114]);
}

void renderMenu(int screenWidth, int screenHeight)
{
    if (!gMenuOpen) { closeMenu(); return; }
    if (gMenuHud == -1) {
        gMenuHud = windowCreate((screenWidth - kMenuWidth) / 2,
            std::max(4, (screenHeight - 100 - kMenuHeight) / 2),
            kMenuWidth, kMenuHeight, 0, WINDOW_MOVE_ON_TOP | WINDOW_MODAL);
        if (gMenuHud == -1) { gMenuOpen = false; return; }
    }
    int speed = animationSpeedGetMultiplier();
    if (gMenuDrawnSpeed == speed) return;
    gMenuDrawnSpeed = speed;
    auto* buffer = windowGetBuffer(gMenuHud);
    frame(buffer, kMenuWidth, kMenuHeight);
    int font = fontGetCurrent();
    fontSetCurrent(101);
    auto text = [&](const char* label, int y) {
        int x = std::max(8, (kMenuWidth - fontGetStringWidth(label)) / 2);
        fontDrawText(buffer + y * kMenuWidth + x, label, kMenuWidth - x - 8, kMenuWidth, _colorTable[992]);
    };
    char label[100];
    snprintf(label, sizeof(label), controllerUiRussian()
        ? "\xD1\xEA\xEE\xF0\xEE\xF1\xF2\xFC: %dx" : "Speed: %dx", speed);
    text(label, 10);
    text("[^] 5x", 30);
    text("[<] 2x          3x [>]", 47);
    text("[v] 1x", 64);
    text(controllerUiRussian()
        ? "B / R3: \xEE\xF2\xEC\xE5\xED\xE0" : "B / R3: cancel", 86);
    fontSetCurrent(font);
    windowRefresh(gMenuHud);
}
} // namespace

AnimationSpeedCommand animationSpeedPoll(AnimationSpeedInput& previous,
    const AnimationSpeedInput& current, bool available, bool menuOpen)
{
    AnimationSpeedCommand command = { ANIMATION_SPEED_NONE, available && menuOpen };
    if (!available) {
        if (menuOpen) command.action = ANIMATION_SPEED_CLOSE;
    } else if (current.menu && !previous.menu) {
        command = { menuOpen ? ANIMATION_SPEED_CLOSE : ANIMATION_SPEED_OPEN, true };
    } else if (menuOpen) {
        if (current.cancel && !previous.cancel) command.action = ANIMATION_SPEED_CLOSE;
        else if (current.down && !previous.down) command.action = ANIMATION_SPEED_ONE;
        else if (current.right && !previous.right) command.action = ANIMATION_SPEED_THREE;
        else if (current.up && !previous.up) command.action = ANIMATION_SPEED_FIVE;
        else if (current.left && !previous.left) command.action = ANIMATION_SPEED_TWO;
    }
    previous = current;
    return command;
}

void animationSpeedQueueSelection(int multiplier)
{
    for (int index = 0; index < 4; index++) {
        if (kSpeeds[index] == multiplier) {
            gPendingIndex = index;
            gMenuOpen = false;
            return;
        }
    }
}
void animationSpeedQueueCommand(int action)
{
    switch (action) {
    case ANIMATION_SPEED_OPEN: gMenuOpen = true; break;
    case ANIMATION_SPEED_CLOSE: gMenuOpen = false; break;
    case ANIMATION_SPEED_ONE: animationSpeedQueueSelection(1); break;
    case ANIMATION_SPEED_TWO: animationSpeedQueueSelection(2); break;
    case ANIMATION_SPEED_THREE: animationSpeedQueueSelection(3); break;
    case ANIMATION_SPEED_FIVE: animationSpeedQueueSelection(5); break;
    }
}
bool animationSpeedMenuIsOpen() { return gMenuOpen; }
void animationSpeedApplyPending()
{
    if (gPendingIndex != -1) {
        if (gSpeedIndex != gPendingIndex) fprintf(stderr, "ANIMATION_SPEED %dx\n", kSpeeds[gPendingIndex]);
        gSpeedIndex = gPendingIndex;
        gPendingIndex = -1;
    }
}
int animationSpeedGetMultiplier() { return kSpeeds[gSpeedIndex]; }

bool animationSpeedFrameDue(unsigned int now, unsigned int& timestamp, unsigned int baseDelay)
{
    int speed = animationSpeedGetMultiplier();
    unsigned int delay = std::max(1U, baseDelay / speed);
    unsigned int elapsed = now - timestamp;
    if (elapsed < delay) return false;
    // Keep original 1x cadence. At higher rates retain fractional frame debt
    // so 60Hz presentation does not round every 20ms interval up to 33ms.
    // New animations, long stalls and returning from a paused UI start fresh.
    if (speed == 1 || timestamp == 0 || elapsed > 250) timestamp = now;
    else timestamp += delay;
    return true;
}

bool animationSpeedWorldAvailable()
{
    int modalModes = GameMode::getCurrentGameMode() & ~(GameMode::kCombat | GameMode::kPlayerTurn);
    return modalModes == 0 && gDude != nullptr && gIsoWindow != -1 && !isoIsDisabled()
        && !gamepadIsUiModalActive();
}

void animationSpeedRender()
{
    animationSpeedApplyPending();
    if (!animationSpeedWorldAvailable() || (!gamepadIsConnected() && gSpeedIndex == 0)) {
        closeHud();
        closeMenu();
        gMenuOpen = false;
        return;
    }
    if (!gamepadIsConnected()) gMenuOpen = false;
    int width = screenGetWidth(), height = screenGetHeight();
    if (width < kHudWidth + 16 || height < 156) {
        closeHud();
        closeMenu();
        gMenuOpen = false;
        return;
    }
    if (gHud != -1 && (width != gScreenWidth || height != gScreenHeight)) { closeHud(); closeMenu(); }
    if (gHud == -1) {
        // Lower right of the world viewport, above the interface bar and away
        // from the combat target panel at the top of the screen.
        gHud = windowCreate(width - kHudWidth - 8, height - 100 - kHudHeight - 8,
            kHudWidth, kHudHeight, 0, WINDOW_DONT_MOVE_TOP);
        gScreenWidth = width; gScreenHeight = height;
        if (gHud == -1) { gMenuOpen = false; closeMenu(); return; }
    }
    int speed = animationSpeedGetMultiplier();
    if (gDrawnSpeed != speed) {
        gDrawnSpeed = speed;
        auto* buffer = windowGetBuffer(gHud);
        frame(buffer, kHudWidth, kHudHeight);
        int font = fontGetCurrent();
        fontSetCurrent(101);
        char label[80];
        snprintf(label, sizeof(label), controllerUiRussian()
            ? "\xC0\xED\xE8\xEC\xE0\xF6\xE8\xFF: %dx" : "Animation: %dx", speed);
        fontDrawText(buffer + 8 * kHudWidth + 8, label, kHudWidth - 16, kHudWidth, _colorTable[992]);
        fontSetCurrent(font);
        windowRefresh(gHud);
    }
    renderMenu(width, height);
}

void animationSpeedCloseHud() { closeHud(); closeMenu(); gMenuOpen = false; gPendingIndex = -1; }
void animationSpeedReset() { animationSpeedCloseHud(); gSpeedIndex = 0; }
} // namespace fallout
