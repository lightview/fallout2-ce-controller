#include "loot_gamepad.h"
#include "kb.h"

#include <cassert>
#include <cstdio>
#include <cstring>

static Uint8 buttons[SDL_CONTROLLER_BUTTON_MAX];
extern "C" Uint8 SDL_GameControllerGetButton(SDL_GameController*, SDL_GameControllerButton button)
{
    return buttons[button];
}
int main()
{
    using namespace fallout;
    auto* controller = reinterpret_cast<SDL_GameController*>(1);
    LootGamepadState state;
    buttons[SDL_CONTROLLER_BUTTON_LEFTSHOULDER] = 1;
    buttons[SDL_CONTROLLER_BUTTON_A] = 1;
    lootGamepadBegin(state, controller);
    assert(lootGamepadPoll(state, controller) == 0); // Arrived from L1+A pickup.
    assert(lootGamepadPoll(state, controller) == 0);
    buttons[SDL_CONTROLLER_BUTTON_LEFTSHOULDER] = 0;
    buttons[SDL_CONTROLLER_BUTTON_A] = 0;
    assert(lootGamepadPoll(state, controller) == 0);
    buttons[SDL_CONTROLLER_BUTTON_LEFTSHOULDER] = 1;
    assert(lootGamepadPoll(state, controller) == 7); // Deliberate filter press.
    assert(lootGamepadPoll(state, controller) == 0);
    // Resume after using L1/Y/A/B inside a quantity dialog.
    buttons[SDL_CONTROLLER_BUTTON_Y] = buttons[SDL_CONTROLLER_BUTTON_A] = buttons[SDL_CONTROLLER_BUTTON_B] = 1;
    lootGamepadBegin(state, controller);
    assert(lootGamepadPoll(state, controller) == 0);
    auto press = [&](int button, int expected) {
        std::memset(buttons, 0, sizeof(buttons));
        lootGamepadBegin(state, controller);
        buttons[button] = 1;
        assert(lootGamepadPoll(state, controller) == expected);
        assert(lootGamepadPoll(state, controller) == 0);
    };
    press(SDL_CONTROLLER_BUTTON_DPAD_DOWN, 1);
    press(SDL_CONTROLLER_BUTTON_DPAD_UP, 2);
    press(SDL_CONTROLLER_BUTTON_DPAD_LEFT, 3);
    press(SDL_CONTROLLER_BUTTON_DPAD_RIGHT, 3);
    press(SDL_CONTROLLER_BUTTON_A, 4);
    press(SDL_CONTROLLER_BUTTON_X, 5);
    press(SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, 6);
    press(SDL_CONTROLLER_BUTTON_LEFTSHOULDER, 7);
    press(SDL_CONTROLLER_BUTTON_Y, KEY_F8);
    press(SDL_CONTROLLER_BUTTON_B, KEY_ESCAPE);
    press(SDL_CONTROLLER_BUTTON_START, KEY_ESCAPE);
    lootGamepadBegin(state, nullptr);
    assert(lootGamepadPoll(state, nullptr) == 0);
    puts("PASS: held L1/A entry, quantity return, fresh filter press, all loot shortcuts, no repeats, no controller.");
}
