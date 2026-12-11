#include "ui_gamepad.h"

#include "kb.h"

namespace fallout {

void uiGamepadBegin(UiGamepadState& state, SDL_GameController* controller)
{
    for (int i = 0; i < SDL_CONTROLLER_BUTTON_MAX; i++) {
        state.previous[i] = controller != nullptr
            && SDL_GameControllerGetButton(controller, static_cast<SDL_GameControllerButton>(i)) != 0;
        state.repeatArmed[i] = false;
    }
}

void uiGamepadUseContext(UiGamepadState& state, SDL_GameController* controller, UiGamepadContext context)
{
    if (state.context != context) {
        uiGamepadBegin(state, controller);
        state.context = context;
    }
}

void uiGamepadSuspend(UiGamepadState& state)
{
    state.context = UiGamepadContext::None;
}

int uiGamepadPoll(UiGamepadState& state, SDL_GameController* controller, UiGamepadContext context, uint32_t now)
{
    bool edge[SDL_CONTROLLER_BUTTON_MAX] = {};
    bool navigation[SDL_CONTROLLER_BUTTON_MAX] = {};
    for (int i = 0; i < SDL_CONTROLLER_BUTTON_MAX; i++) {
        bool down = controller != nullptr
            && SDL_GameControllerGetButton(controller, static_cast<SDL_GameControllerButton>(i)) != 0;
        edge[i] = down && !state.previous[i];
        bool mayRepeat = i == SDL_CONTROLLER_BUTTON_DPAD_UP || i == SDL_CONTROLLER_BUTTON_DPAD_DOWN
            || (context == UiGamepadContext::Text
                && (i == SDL_CONTROLLER_BUTTON_DPAD_LEFT || i == SDL_CONTROLLER_BUTTON_DPAD_RIGHT));
        if (edge[i]) {
            state.repeatArmed[i] = true;
            state.heldSince[i] = now;
            state.nextRepeat[i] = now + 350;
        } else if (!down) {
            state.repeatArmed[i] = false;
        } else if (mayRepeat && state.repeatArmed[i]
            && static_cast<int32_t>(now - state.nextRepeat[i]) >= 0) {
            navigation[i] = true;
            state.nextRepeat[i] = now + (now - state.heldSince[i] >= 1000 ? 60 : 120);
        }
        navigation[i] = navigation[i] || edge[i];
        state.previous[i] = down;
    }
    if (context == UiGamepadContext::None) return 0;
    if (context == UiGamepadContext::Help) {
        if (edge[SDL_CONTROLLER_BUTTON_Y]) return KEY_LOWERCASE_L;
        if (edge[SDL_CONTROLLER_BUTTON_LEFTSHOULDER]) return KEY_ARROW_LEFT;
        if (edge[SDL_CONTROLLER_BUTTON_RIGHTSHOULDER]) return KEY_ARROW_RIGHT;
    }
    if (context == UiGamepadContext::MainMenu && edge[SDL_CONTROLLER_BUTTON_BACK]) return KEY_F1;
    if (edge[SDL_CONTROLLER_BUTTON_B]) return KEY_ESCAPE;
    if (edge[SDL_CONTROLLER_BUTTON_START]) {
        return context == UiGamepadContext::MainMenu ? KEY_LOWERCASE_O : KEY_RETURN;
    }
    if (edge[SDL_CONTROLLER_BUTTON_A]) {
        if (context == UiGamepadContext::Creation || context == UiGamepadContext::Text) return UI_ACTIVATE;
        return KEY_RETURN;
    }
    if (navigation[SDL_CONTROLLER_BUTTON_DPAD_UP]) return KEY_ARROW_UP;
    if (navigation[SDL_CONTROLLER_BUTTON_DPAD_DOWN]) return KEY_ARROW_DOWN;
    if (navigation[SDL_CONTROLLER_BUTTON_DPAD_LEFT]) return KEY_ARROW_LEFT;
    if (navigation[SDL_CONTROLLER_BUTTON_DPAD_RIGHT]) return KEY_ARROW_RIGHT;
    if (context == UiGamepadContext::Creation) {
        if (edge[SDL_CONTROLLER_BUTTON_LEFTSHOULDER]) return UI_PREVIOUS_SECTION;
        if (edge[SDL_CONTROLLER_BUTTON_RIGHTSHOULDER]) return UI_NEXT_SECTION;
    } else if (context == UiGamepadContext::Text) {
        if (edge[SDL_CONTROLLER_BUTTON_X]) return KEY_BACKSPACE;
        if (edge[SDL_CONTROLLER_BUTTON_Y]) return KEY_SPACE;
        if (edge[SDL_CONTROLLER_BUTTON_LEFTSHOULDER]) return UI_TEXT_LANGUAGE;
        if (edge[SDL_CONTROLLER_BUTTON_RIGHTSHOULDER]) return UI_TEXT_CASE;
    } else if (context == UiGamepadContext::Hero) {
        if (edge[SDL_CONTROLLER_BUTTON_X]) return KEY_LOWERCASE_M;
        if (edge[SDL_CONTROLLER_BUTTON_Y]) return KEY_LOWERCASE_C;
    } else if (context == UiGamepadContext::MainMenu) {
        if (edge[SDL_CONTROLLER_BUTTON_X]) return KEY_LOWERCASE_L;
        if (edge[SDL_CONTROLLER_BUTTON_Y]) return KEY_LOWERCASE_N;
    }
    return 0;
}

static int creationSection(int selected)
{
    if (selected >= 61 && selected <= 78) return 1;
    if (selected >= 82 && selected <= 97) return 2;
    if (selected >= 100 && selected <= 102) return 3;
    return 0;
}

int creationNextSection(int selected, int direction)
{
    static const int first[] = { 0, 61, 82, 100 };
    return first[(creationSection(selected) + direction + 4) % 4];
}

int creationMoveSelection(int selected, int direction)
{
    if (selected >= 82 && selected <= 97) {
        int column = (selected - 82) / 8;
        int row = (selected - 82) % 8;
        return 82 + column * 8 + (row + direction + 8) % 8;
    }
    static const int first[] = { 0, 61, 82, 100 };
    static const int count[] = { 7, 18, 16, 3 };
    int section = creationSection(selected);
    int offset = selected - first[section];
    if (offset < 0 || offset >= count[section]) offset = 0;
    return first[section] + (offset + direction + count[section]) % count[section];
}

int creationMoveHorizontal(int selected, int direction)
{
    if (selected >= 82 && selected <= 97) {
        return 82 + (direction > 0 ? 8 : 0) + (selected - 82) % 8;
    }
    if (selected >= 100 && selected <= 102) return creationMoveSelection(selected, direction);
    return selected;
}

int creationSelectionDirection(int selected, int key)
{
    if (selected >= 100 && selected <= 102) {
        if (key == KEY_ARROW_LEFT) return -1;
        if (key == KEY_ARROW_RIGHT) return 1;
    } else {
        if (key == KEY_ARROW_UP) return -1;
        if (key == KEY_ARROW_DOWN) return 1;
    }
    return 0;
}

int creationActivate(int selected)
{
    if (selected >= 61 && selected <= 78) return 536 + selected - 61;
    if (selected >= 82 && selected <= 97) return 555 + selected - 82;
    if (selected == 100) return 517;
    if (selected == 101) return 519;
    if (selected == 102) return 520;
    return -1;
}

} // namespace fallout
