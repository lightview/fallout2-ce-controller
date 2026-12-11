#include "skilldex_gamepad.h"

#include <cassert>
#include <cstdio>
#include <cstring>

static Uint8 buttons[SDL_CONTROLLER_BUTTON_MAX];
static Sint16 axes[SDL_CONTROLLER_AXIS_MAX];
extern "C" Uint8 SDL_GameControllerGetButton(SDL_GameController*, SDL_GameControllerButton button)
{
    return buttons[button];
}
extern "C" Sint16 SDL_GameControllerGetAxis(SDL_GameController*, SDL_GameControllerAxis axis)
{
    return axes[axis];
}

int main()
{
    using namespace fallout;
    SDL_GameController* controller = reinterpret_cast<SDL_GameController*>(1);
    SkilldexGamepadState state;
    buttons[SDL_CONTROLLER_BUTTON_DPAD_DOWN] = 1;
    skilldexGamepadBegin(state, controller);
    assert(skilldexGamepadPoll(state, controller) == 0); // opening DOWN is not STEAL
    buttons[SDL_CONTROLLER_BUTTON_DPAD_DOWN] = 0;
    assert(skilldexGamepadPoll(state, controller) == 0);
    const int mappedButtons[] = {
        SDL_CONTROLLER_BUTTON_DPAD_UP, SDL_CONTROLLER_BUTTON_DPAD_RIGHT,
        SDL_CONTROLLER_BUTTON_DPAD_DOWN, SDL_CONTROLLER_BUTTON_DPAD_LEFT,
        SDL_CONTROLLER_BUTTON_LEFTSHOULDER, -1, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, -2,
    };
    for (int skill = 0; skill < 8; skill++) {
        std::memset(buttons, 0, sizeof(buttons));
        std::memset(axes, 0, sizeof(axes));
        skilldexGamepadBegin(state, controller);
        int control = mappedButtons[skill];
        if (control >= 0) buttons[control] = 1;
        else axes[control == -1 ? SDL_CONTROLLER_AXIS_TRIGGERLEFT : SDL_CONTROLLER_AXIS_TRIGGERRIGHT] = 20000;
        assert(skilldexGamepadPoll(state, controller) == 501 + skill);
        assert(skilldexGamepadPoll(state, controller) == 0); // held buttons never repeat
    }
    std::memset(buttons, 0, sizeof(buttons));
    std::memset(axes, 0, sizeof(axes));
    buttons[SDL_CONTROLLER_BUTTON_A] = 1;
    skilldexGamepadBegin(state, controller);
    assert(skilldexGamepadPoll(state, controller) == 0); // Held A on entry cannot activate hand.
    buttons[SDL_CONTROLLER_BUTTON_A] = 0;
    assert(skilldexGamepadPoll(state, controller) == 0);
    buttons[SDL_CONTROLLER_BUTTON_A] = 1;
    assert(skilldexGamepadPoll(state, controller) == 509);
    assert(skilldexGamepadPoll(state, controller) == 0);
    buttons[SDL_CONTROLLER_BUTTON_B] = 1;
    assert(skilldexGamepadPoll(state, controller) == 500);
    std::memset(buttons, 0, sizeof(buttons));
    std::memset(axes, 0, sizeof(axes));
    skilldexGamepadBegin(state, controller);
    axes[SDL_CONTROLLER_AXIS_TRIGGERLEFT] = 16384;
    assert(skilldexGamepadPoll(state, controller) == 0);
    axes[SDL_CONTROLLER_AXIS_TRIGGERLEFT] = 16385;
    assert(skilldexGamepadPoll(state, controller) == 506);
    buttons[SDL_CONTROLLER_BUTTON_DPAD_UP] = 1;
    buttons[SDL_CONTROLLER_BUTTON_B] = 1;
    assert(skilldexGamepadPoll(state, controller) == 500);
    assert(skilldexGamepadPoll(state, controller) == 0);
    buttons[SDL_CONTROLLER_BUTTON_START] = 1;
    assert(skilldexGamepadPoll(state, controller) == 500);
    skilldexGamepadBegin(state, nullptr);
    assert(skilldexGamepadPoll(state, nullptr) == 0);
    std::puts("PASS: all 8 Skilldex bindings; opening-button suppression; no hold-repeat; trigger threshold; cancel priority; no controller.");
}
