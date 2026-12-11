#include "loot_gamepad.h"

#include "kb.h"

namespace fallout {
void lootGamepadBegin(LootGamepadState& state, SDL_GameController* controller)
{
    for (int i = 0; i < SDL_CONTROLLER_BUTTON_MAX; i++) {
        state.previous[i] = controller != nullptr
            && SDL_GameControllerGetButton(controller, static_cast<SDL_GameControllerButton>(i)) != 0;
    }
}

int lootGamepadPoll(LootGamepadState& state, SDL_GameController* controller)
{
    bool edge[SDL_CONTROLLER_BUTTON_MAX] = {};
    for (int i = 0; i < SDL_CONTROLLER_BUTTON_MAX; i++) {
        bool down = controller != nullptr
            && SDL_GameControllerGetButton(controller, static_cast<SDL_GameControllerButton>(i)) != 0;
        edge[i] = down && !state.previous[i];
        state.previous[i] = down;
    }
    if (edge[SDL_CONTROLLER_BUTTON_B] || edge[SDL_CONTROLLER_BUTTON_START]) return KEY_ESCAPE;
    if (edge[SDL_CONTROLLER_BUTTON_DPAD_DOWN]) return 1;
    if (edge[SDL_CONTROLLER_BUTTON_DPAD_UP]) return 2;
    if (edge[SDL_CONTROLLER_BUTTON_DPAD_LEFT] || edge[SDL_CONTROLLER_BUTTON_DPAD_RIGHT]) return 3;
    if (edge[SDL_CONTROLLER_BUTTON_A]) return 4;
    if (edge[SDL_CONTROLLER_BUTTON_X]) return 5;
    if (edge[SDL_CONTROLLER_BUTTON_RIGHTSHOULDER]) return 6;
    if (edge[SDL_CONTROLLER_BUTTON_LEFTSHOULDER]) return 7;
    if (edge[SDL_CONTROLLER_BUTTON_Y]) return KEY_F8;
    return 0;
}
} // namespace fallout
