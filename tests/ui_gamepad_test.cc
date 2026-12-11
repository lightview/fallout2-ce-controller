#include "ui_gamepad.h"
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
    UiGamepadState state;
    buttons[SDL_CONTROLLER_BUTTON_A] = 1;
    uiGamepadBegin(state, controller);
    assert(uiGamepadPoll(state, controller, UiGamepadContext::Hero) == 0);
    buttons[SDL_CONTROLLER_BUTTON_A] = 0;
    assert(uiGamepadPoll(state, controller, UiGamepadContext::Hero) == 0);
    auto press = [&](UiGamepadContext context, int button, int expected) {
        std::memset(buttons, 0, sizeof(buttons));
        uiGamepadBegin(state, controller);
        buttons[button] = 1;
        assert(uiGamepadPoll(state, controller, context) == expected);
        assert(uiGamepadPoll(state, controller, context) == 0);
    };
    press(UiGamepadContext::MainMenu, SDL_CONTROLLER_BUTTON_DPAD_DOWN, KEY_ARROW_DOWN);
    press(UiGamepadContext::MainMenu, SDL_CONTROLLER_BUTTON_A, KEY_RETURN);
    press(UiGamepadContext::MainMenu, SDL_CONTROLLER_BUTTON_X, KEY_LOWERCASE_L);
    press(UiGamepadContext::MainMenu, SDL_CONTROLLER_BUTTON_Y, KEY_LOWERCASE_N);
    press(UiGamepadContext::MainMenu, SDL_CONTROLLER_BUTTON_START, KEY_LOWERCASE_O);
    press(UiGamepadContext::Hero, SDL_CONTROLLER_BUTTON_DPAD_LEFT, KEY_ARROW_LEFT);
    press(UiGamepadContext::Hero, SDL_CONTROLLER_BUTTON_A, KEY_RETURN);
    press(UiGamepadContext::Hero, SDL_CONTROLLER_BUTTON_X, KEY_LOWERCASE_M);
    press(UiGamepadContext::Hero, SDL_CONTROLLER_BUTTON_Y, KEY_LOWERCASE_C);
    press(UiGamepadContext::MainMenu, SDL_CONTROLLER_BUTTON_BACK, KEY_F1);
    press(UiGamepadContext::Help, SDL_CONTROLLER_BUTTON_Y, KEY_LOWERCASE_L);
    press(UiGamepadContext::Help, SDL_CONTROLLER_BUTTON_LEFTSHOULDER, KEY_ARROW_LEFT);
    press(UiGamepadContext::Help, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, KEY_ARROW_RIGHT);
    press(UiGamepadContext::Help, SDL_CONTROLLER_BUTTON_B, KEY_ESCAPE);
    press(UiGamepadContext::Creation, SDL_CONTROLLER_BUTTON_LEFTSHOULDER, UI_PREVIOUS_SECTION);
    press(UiGamepadContext::Creation, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, UI_NEXT_SECTION);
    press(UiGamepadContext::Creation, SDL_CONTROLLER_BUTTON_A, UI_ACTIVATE);
    press(UiGamepadContext::Creation, SDL_CONTROLLER_BUTTON_START, KEY_RETURN);
    press(UiGamepadContext::Text, SDL_CONTROLLER_BUTTON_A, UI_ACTIVATE);
    press(UiGamepadContext::Text, SDL_CONTROLLER_BUTTON_X, KEY_BACKSPACE);
    press(UiGamepadContext::Text, SDL_CONTROLLER_BUTTON_Y, KEY_SPACE);
    press(UiGamepadContext::Text, SDL_CONTROLLER_BUTTON_LEFTSHOULDER, UI_TEXT_LANGUAGE);
    press(UiGamepadContext::Text, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, UI_TEXT_CASE);
    press(UiGamepadContext::Dialog, SDL_CONTROLLER_BUTTON_A, KEY_RETURN);
    press(UiGamepadContext::Dialog, SDL_CONTROLLER_BUTTON_DPAD_RIGHT, KEY_ARROW_RIGHT);
    press(UiGamepadContext::None, SDL_CONTROLLER_BUTTON_A, 0);
    buttons[SDL_CONTROLLER_BUTTON_B] = 1;
    buttons[SDL_CONTROLLER_BUTTON_A] = 1;
    assert(uiGamepadPoll(state, controller, UiGamepadContext::Creation) == KEY_ESCAPE);
    uiGamepadBegin(state, nullptr);
    assert(uiGamepadPoll(state, nullptr, UiGamepadContext::MainMenu) == 0);

    assert(creationNextSection(0, 1) == 61);
    assert(creationNextSection(78, 1) == 82);
    assert(creationNextSection(97, 1) == 100);
    assert(creationNextSection(102, 1) == 0);
    assert(creationNextSection(0, -1) == 100);
    assert(creationMoveSelection(0, -1) == 6);
    assert(creationMoveSelection(6, 1) == 0);
    assert(creationMoveSelection(61, -1) == 78);
    assert(creationMoveSelection(78, 1) == 61);
    assert(creationMoveSelection(82, -1) == 89);
    assert(creationMoveSelection(89, 1) == 82);
    assert(creationMoveSelection(90, -1) == 97);
    assert(creationMoveSelection(97, 1) == 90);
    assert(creationMoveHorizontal(89, 1) == 97); // Fast Shot -> Gifted, same row.
    assert(creationMoveHorizontal(97, -1) == 89);
    assert(creationMoveHorizontal(97, 1) == 97); // Right edge stays in that column.
    assert(creationMoveHorizontal(82, -1) == 82);
    assert(creationMoveHorizontal(100, -1) == 102);
    assert(creationMoveHorizontal(0, 1) == 0);
    assert(creationMoveSelection(100, -1) == 102);
    assert(creationMoveSelection(102, 1) == 100);
    assert(creationSelectionDirection(100, KEY_ARROW_LEFT) == -1);
    assert(creationSelectionDirection(102, KEY_ARROW_RIGHT) == 1);
    assert(creationSelectionDirection(101, KEY_ARROW_UP) == 0);
    assert(creationSelectionDirection(101, KEY_ARROW_DOWN) == 0);
    assert(creationSelectionDirection(0, KEY_ARROW_DOWN) == 1);
    assert(creationSelectionDirection(61, KEY_ARROW_UP) == -1);
    assert(creationSelectionDirection(0, KEY_ARROW_RIGHT) == 0); // Still adjusts SPECIAL.
    assert(creationSelectionDirection(82, KEY_ARROW_LEFT) == 0); // Separate column navigation.
    assert(creationActivate(0) == -1); // A must not finish creation.
    assert(creationActivate(61) == 536 && creationActivate(78) == 553);
    assert(creationActivate(82) == 555 && creationActivate(97) == 570);
    assert(creationActivate(100) == 517);
    assert(creationActivate(101) == 519);
    assert(creationActivate(102) == 520);
    std::memset(buttons, 0, sizeof(buttons));
    uiGamepadBegin(state, controller);
    buttons[SDL_CONTROLLER_BUTTON_DPAD_DOWN] = 1;
    assert(uiGamepadPoll(state, controller, UiGamepadContext::Creation, 100) == KEY_ARROW_DOWN);
    assert(uiGamepadPoll(state, controller, UiGamepadContext::Creation, 449) == 0);
    assert(uiGamepadPoll(state, controller, UiGamepadContext::Creation, 450) == KEY_ARROW_DOWN);
    assert(uiGamepadPoll(state, controller, UiGamepadContext::Creation, 569) == 0);
    assert(uiGamepadPoll(state, controller, UiGamepadContext::Creation, 570) == KEY_ARROW_DOWN);
    assert(uiGamepadPoll(state, controller, UiGamepadContext::Creation, 1100) == KEY_ARROW_DOWN);
    assert(uiGamepadPoll(state, controller, UiGamepadContext::Creation, 1159) == 0);
    assert(uiGamepadPoll(state, controller, UiGamepadContext::Creation, 1160) == KEY_ARROW_DOWN);
    assert(uiGamepadPoll(state, controller, UiGamepadContext::Creation, 1160) == 0);
    buttons[SDL_CONTROLLER_BUTTON_DPAD_DOWN] = 0;
    assert(uiGamepadPoll(state, controller, UiGamepadContext::Creation, 1200) == 0);
    buttons[SDL_CONTROLLER_BUTTON_A] = 1;
    assert(uiGamepadPoll(state, controller, UiGamepadContext::Creation, 1300) == UI_ACTIVATE);
    assert(uiGamepadPoll(state, controller, UiGamepadContext::Creation, 3000) == 0); // Never repeat toggles.
    // Entry with a direction held must not start a repeat later either.
    buttons[SDL_CONTROLLER_BUTTON_DPAD_DOWN] = 1;
    uiGamepadBegin(state, controller);
    assert(uiGamepadPoll(state, controller, UiGamepadContext::Creation, 5000) == 0);
    assert(uiGamepadPoll(state, controller, UiGamepadContext::Creation, 10000) == 0);
    // A native popup consumed B. Resume snapshots it instead of cancelling parent.
    std::memset(buttons, 0, sizeof(buttons));
    uiGamepadSuspend(state);
    uiGamepadUseContext(state, controller, UiGamepadContext::Creation);
    buttons[SDL_CONTROLLER_BUTTON_START] = 1;
    assert(uiGamepadPoll(state, controller, UiGamepadContext::Creation) == KEY_RETURN);
    uiGamepadSuspend(state);
    buttons[SDL_CONTROLLER_BUTTON_START] = 0;
    buttons[SDL_CONTROLLER_BUTTON_B] = 1;
    uiGamepadUseContext(state, controller, UiGamepadContext::Creation);
    assert(uiGamepadPoll(state, controller, UiGamepadContext::Creation, 20000) == 0);
    buttons[SDL_CONTROLLER_BUTTON_B] = 0;
    assert(uiGamepadPoll(state, controller, UiGamepadContext::Creation, 20001) == 0);
    buttons[SDL_CONTROLLER_BUTTON_B] = 1;
    assert(uiGamepadPoll(state, controller, UiGamepadContext::Creation, 20002) == KEY_ESCAPE);
    std::memset(buttons, 0, sizeof(buttons));
    uiGamepadBegin(state, controller);
    buttons[SDL_CONTROLLER_BUTTON_DPAD_DOWN] = 1;
    assert(uiGamepadPoll(state, controller, UiGamepadContext::Creation, UINT32_MAX - 99) == KEY_ARROW_DOWN);
    assert(uiGamepadPoll(state, controller, UiGamepadContext::Creation, 249) == 0);
    assert(uiGamepadPoll(state, controller, UiGamepadContext::Creation, 250) == KEY_ARROW_DOWN);
    puts("PASS: UI bindings, trait grid, repeat/acceleration/release, no toggle repeat, modal B suppression, native actions.");
}
