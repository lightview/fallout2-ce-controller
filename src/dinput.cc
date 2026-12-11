#include <cstdio>

#include "SDL.h"

#include "dinput.h"

namespace fallout {

static int gMouseWheelDeltaX = 0;
static int gMouseWheelDeltaY = 0;

// Manual mouse delta accumulation from raw SDL_MOUSEMOTION absolute
// positions. Under gamescope SDL's relative machinery (xrel/yrel and
// SDL_GetRelativeMouseState) dies after heavy compositor transitions while
// absolute positions in the events keep updating (verified via event log:
// x=419 -> x=138 with xrel=0). Deriving deltas from the real positions
// bypasses the broken machinery entirely.
static int gManualMouseDeltaX = 0;
static int gManualMouseDeltaY = 0;
static bool sHasLastMotionAbs = false;
static int sLastMotionAbsX = 0;
static int sLastMotionAbsY = 0;
static bool sSkipNextMotionAbs = false;

// 0x4E0400
bool directInputInit()
{
    if (!mouseDeviceInit()) {
        goto err;
    }

    if (!keyboardDeviceInit()) {
        goto err;
    }

    return true;

err:

    directInputFree();

    return false;
}

// 0x4E0478
void directInputFree()
{
}

// 0x4E04E8
bool mouseDeviceAcquire()
{
    return true;
}

// 0x4E0514
bool mouseDeviceUnacquire()
{
    return true;
}

// 0x4E053C
bool mouseDeviceGetData(MouseData* mouseState)
{
    // CE: This function is sometimes called outside loops calling `get_input`
    // and subsequently `GNW95_process_message`, so mouse events might not be
    // handled by SDL yet.
    SDL_PumpEvents();

    Uint32 buttons = SDL_GetRelativeMouseState(&(mouseState->x), &(mouseState->y));
    mouseState->buttons[0] = (buttons & SDL_BUTTON(SDL_BUTTON_LEFT)) != 0;
    mouseState->buttons[1] = (buttons & SDL_BUTTON(SDL_BUTTON_RIGHT)) != 0;
    mouseState->wheelX = gMouseWheelDeltaX;
    mouseState->wheelY = gMouseWheelDeltaY;

    gMouseWheelDeltaX = 0;
    gMouseWheelDeltaY = 0;

    // Prefer manually accumulated deltas (see handleMouseEvent): they survive
    // the gamescope relative-mode breakage. SDL's relative state is used only
    // as a fallback for paths that never produced an absolute event.
    if (gManualMouseDeltaX != 0 || gManualMouseDeltaY != 0) {
        static unsigned int sLastFallbackLog = 0;
        unsigned int now = SDL_GetTicks();
        if (mouseState->x == 0 && mouseState->y == 0 && now - sLastFallbackLog > 2000) {
            fprintf(stderr, "MSMANUAL dx=%d dy=%d (SDL rel dead)\n",
                gManualMouseDeltaX, gManualMouseDeltaY);
            sLastFallbackLog = now;
        }
        mouseState->x = gManualMouseDeltaX;
        mouseState->y = gManualMouseDeltaY;
    }

    gManualMouseDeltaX = 0;
    gManualMouseDeltaY = 0;

    return true;
}

// 0x4E05A8
bool keyboardDeviceAcquire()
{
    return true;
}

// 0x4E05D4
bool keyboardDeviceUnacquire()
{
    return true;
}

// 0x4E05FC
bool keyboardDeviceReset()
{
    SDL_FlushEvents(SDL_KEYDOWN, SDL_TEXTINPUT);
    return true;
}

// 0x4E0650
bool keyboardDeviceGetData(KeyboardData* keyboardData)
{
    return true;
}

// 0x4E070C
bool mouseDeviceInit()
{
    return SDL_SetRelativeMouseMode(SDL_TRUE) == 0;
}

// 0x4E078C
void mouseDeviceFree()
{
}

// 0x4E07B8
bool keyboardDeviceInit()
{
    return true;
}

// 0x4E0874
void keyboardDeviceFree()
{
}

void handleMouseEvent(SDL_Event* event)
{
    // Mouse movement and buttons are accumulated in SDL itself and will be
    // processed later in `mouseDeviceGetData` via `SDL_GetRelativeMouseState`.

    if (event->type == SDL_MOUSEWHEEL) {
        gMouseWheelDeltaX += event->wheel.x;
        gMouseWheelDeltaY += event->wheel.y;
    }

    if (event->type == SDL_MOUSEMOTION) {
        int x = event->motion.x;
        int y = event->motion.y;

        if (sSkipNextMotionAbs) {
            // This motion is the echo of our own re-centering warp - rebase
            // without accumulating.
            sSkipNextMotionAbs = false;
        } else if (!sHasLastMotionAbs) {
            // First event after startup - nothing to derive a delta from.
        } else {
            int dx = x - sLastMotionAbsX;
            int dy = y - sLastMotionAbsY;

            // Huge single-event jumps are foreign warps (compositor,
            // overlays), not user motion - rebase instead of accumulating.
            if (dx > 500 || dx < -500 || dy > 500 || dy < -500) {
                fprintf(stderr, "MSREBASE dx=%d dy=%d\n", dx, dy);
            } else {
                gManualMouseDeltaX += dx;
                gManualMouseDeltaY += dy;
            }
        }

        sLastMotionAbsX = x;
        sLastMotionAbsY = y;
        sHasLastMotionAbs = true;

        // Keep the real cursor away from the screen borders: once it is
        // pinned at an edge, absolute positions stop changing and manual
        // deltas die. Re-center it the same way SDL's relative mode does.
        int screenW;
        int screenH;
        SDL_GetWindowSize(SDL_GetMouseFocus(), &screenW, &screenH);
        if (screenW > 0 && screenH > 0) {
            int marginX = screenW / 8;
            int marginY = screenH / 8;
            if (x < marginX || x > screenW - marginX || y < marginY || y > screenH - marginY) {
                SDL_Window* window = SDL_GetMouseFocus();
                if (window != nullptr) {
                    SDL_WarpMouseInWindow(window, screenW / 2, screenH / 2);
                    sSkipNextMotionAbs = true;
                }
            }
        }
    }
}

} // namespace fallout
