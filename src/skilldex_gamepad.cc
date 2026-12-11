#include "skilldex_gamepad.h"

namespace fallout {
namespace {

void readControls(bool* controls, SDL_GameController* controller)
{
    if (controller == nullptr) {
        for (int i = 0; i < 11; i++) controls[i] = false;
        return;
    }
    controls[0] = SDL_GameControllerGetButton(controller, SDL_CONTROLLER_BUTTON_DPAD_UP) != 0;
    controls[1] = SDL_GameControllerGetButton(controller, SDL_CONTROLLER_BUTTON_DPAD_RIGHT) != 0;
    controls[2] = SDL_GameControllerGetButton(controller, SDL_CONTROLLER_BUTTON_DPAD_DOWN) != 0;
    controls[3] = SDL_GameControllerGetButton(controller, SDL_CONTROLLER_BUTTON_DPAD_LEFT) != 0;
    controls[4] = SDL_GameControllerGetButton(controller, SDL_CONTROLLER_BUTTON_LEFTSHOULDER) != 0;
    controls[5] = SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_TRIGGERLEFT) > 16384;
    controls[6] = SDL_GameControllerGetButton(controller, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER) != 0;
    controls[7] = SDL_GameControllerGetAxis(controller, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > 16384;
    controls[8] = SDL_GameControllerGetButton(controller, SDL_CONTROLLER_BUTTON_A) != 0;
    controls[9] = SDL_GameControllerGetButton(controller, SDL_CONTROLLER_BUTTON_B) != 0;
    controls[10] = SDL_GameControllerGetButton(controller, SDL_CONTROLLER_BUTTON_START) != 0;
}

} // namespace

void skilldexGamepadBegin(SkilldexGamepadState& state, SDL_GameController* controller)
{
    // In particular, the DOWN press used to open this screen is not STEAL.
    readControls(state.previous, controller);
}

int skilldexGamepadPoll(SkilldexGamepadState& state, SDL_GameController* controller)
{
    bool controls[11];
    readControls(controls, controller);
    int action = 0;
    for (int i = 0; i < 11; i++) {
        if (controls[i] && !state.previous[i]) {
            if (i >= 9) action = 500; // cancel wins over a simultaneous skill
            else if (action == 0) action = 501 + i;
        }
        state.previous[i] = controls[i];
    }
    return action;
}

} // namespace fallout
