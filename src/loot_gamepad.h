#ifndef FALLOUT_LOOT_GAMEPAD_H
#define FALLOUT_LOOT_GAMEPAD_H

#include <SDL.h>

namespace fallout {
struct LootGamepadState {
    bool previous[SDL_CONTROLLER_BUTTON_MAX] = {};
};
void lootGamepadBegin(LootGamepadState& state, SDL_GameController* controller);
// 1..7 loot commands, KEY_F8 unload, KEY_ESCAPE close, 0 no new press.
int lootGamepadPoll(LootGamepadState& state, SDL_GameController* controller);
} // namespace fallout
#endif
