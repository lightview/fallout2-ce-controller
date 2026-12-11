#ifndef FALLOUT_SKILLDEX_GAMEPAD_H
#define FALLOUT_SKILLDEX_GAMEPAD_H

#include <SDL.h>

namespace fallout {

constexpr int SKILLDEX_GAMEPAD_EVENT_BASE = 18400;
constexpr int SKILLDEX_GAMEPAD_USE_HAND = SKILLDEX_GAMEPAD_EVENT_BASE + 8;

struct SkilldexGamepadState {
    bool previous[11] = {};
};

void skilldexGamepadBegin(SkilldexGamepadState& state, SDL_GameController* controller);
// 501..508 skills, 509 active hand, 500 cancel, 0 no new press.
int skilldexGamepadPoll(SkilldexGamepadState& state, SDL_GameController* controller);

} // namespace fallout

#endif
