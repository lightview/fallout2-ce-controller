#ifndef FALLOUT_UI_GAMEPAD_H
#define FALLOUT_UI_GAMEPAD_H

#include <SDL.h>
#include <cstdint>

namespace fallout {

enum class UiGamepadContext { None, MainMenu, Hero, Creation, Text, Dialog, Help };
enum UiGamepadEvent {
    UI_PREVIOUS_SECTION = 18100,
    UI_NEXT_SECTION,
    UI_ACTIVATE,
    UI_TEXT_LANGUAGE,
    UI_TEXT_CASE,
};

struct UiGamepadState {
    bool previous[SDL_CONTROLLER_BUTTON_MAX] = {};
    bool repeatArmed[SDL_CONTROLLER_BUTTON_MAX] = {};
    uint32_t heldSince[SDL_CONTROLLER_BUTTON_MAX] = {};
    uint32_t nextRepeat[SDL_CONTROLLER_BUTTON_MAX] = {};
    UiGamepadContext context = UiGamepadContext::None;
};

void uiGamepadBegin(UiGamepadState& state, SDL_GameController* controller);
void uiGamepadUseContext(UiGamepadState& state, SDL_GameController* controller, UiGamepadContext context);
void uiGamepadSuspend(UiGamepadState& state);
int uiGamepadPoll(UiGamepadState& state, SDL_GameController* controller, UiGamepadContext context, uint32_t now = 0);
// Editable sections only: SPECIAL, tag skills, traits, identity fields.
int creationNextSection(int selected, int direction);
int creationMoveSelection(int selected, int direction);
int creationSelectionDirection(int selected, int key);
int creationMoveHorizontal(int selected, int direction);
int creationActivate(int selected);

} // namespace fallout
#endif
