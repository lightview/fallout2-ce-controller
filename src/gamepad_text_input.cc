#include "gamepad_text_input.h"
#include "controller_ui.h"

#include <cstring>
#include <algorithm>
#include <string>

#include "color.h"
#include "draw.h"
#include "game.h"
#include "gamepad.h"
#include "input.h"
#include "kb.h"
#include "svga.h"
#include "text_font.h"
#include "window_manager.h"

namespace fallout {

int gamepadEditName(char* name, int maxLength)
{
    constexpr int width = 536;
    constexpr int height = 238;
    constexpr int columns = 13;
    constexpr int cells = 52;
    static const char latin[] =
        "`1234567890-="
        "QWERTYUIOP[]\\"
        "ASDFGHJKL;'  "
        "ZXCVBNM,./   ";
    static const char cyrillic[] =
        "\xA8" "1234567890-="
        "\xC9\xD6\xD3\xCA\xC5\xCD\xC3\xD8\xD9\xC7\xD5\xDA\\"
        "\xD4\xDB\xC2\xC0\xCF\xD0\xCE\xCB\xC4\xC6\xDD  "
        "\xDF\xD7\xD1\xCC\xC8\xD2\xDC\xC1\xDE.   ";
    static_assert(sizeof(latin) >= cells + 1 && sizeof(cyrillic) >= cells + 1);
    int win = windowCreate((screenGetWidth() - width) / 2, (screenGetHeight() - height) / 2,
        width, height, 0, WINDOW_MODAL | WINDOW_DONT_MOVE_TOP);
    if (win == -1) return -1;
    int oldFont = fontGetCurrent();
    fontSetCurrent(101);
    std::string value(name);
    value.resize(std::min(value.size(), static_cast<size_t>(maxLength)));
    const std::string original = value;
    bool confirmExit = false;
    bool russian = false;
    bool lowercase = false;
    int selected = columns; // Q / Й, first letter row.
    for (int i = 0; i < cells; i++) {
        buttonCreate(win, 21 + (i % columns) * 38, 74 + (i / columns) * 26,
            35, 24, -1, -1, -1, 18200 + i, nullptr, nullptr, nullptr, 0);
    }
    // Mouse users can use the same controls, or type on their keyboard.
    const int controls[] = { UI_TEXT_LANGUAGE, UI_TEXT_CASE, KEY_BACKSPACE, KEY_SPACE, KEY_RETURN, KEY_ESCAPE };
    for (int i = 0; i < 6; i++) {
        buttonCreate(win, 12 + i * 86, 216, 82, 18, -1, -1, -1,
            controls[i], nullptr, nullptr, nullptr, 0);
    }
    auto letterAt = [&](int index) {
        unsigned char ch = static_cast<unsigned char>((russian ? cyrillic : latin)[index]);
        if (lowercase) {
            if ((ch >= 'A' && ch <= 'Z') || (ch >= 0xC0 && ch <= 0xDF)) ch += 32;
            else if (ch == 0xA8) ch = 0xB8;
        }
        return ch;
    };
    auto text = [&](int x, int y, const char* label) {
        fontDrawText(windowGetBuffer(win) + width * y + x, const_cast<char*>(label), width - x - 8, width, _colorTable[992]);
    };
    gamepadBeginUiInput();
    int result = -1;
    for (;;) {
        sharedFpsLimiter.mark();
        unsigned char* buffer = windowGetBuffer(win);
        bufferFill(buffer, width, height, width, _colorTable[0]);
        bufferDrawRect(buffer, width, 0, 0, width - 1, height - 1, _colorTable[18979]);
        bufferDrawRect(buffer, width, 4, 4, width - 5, height - 5, _colorTable[992]);
        text(18, 16, confirmExit
            ? controllerUiText("NAME / Save changes before leaving?", "\xC8\xCC\xDF / \xD1\xEE\xF5\xF0\xE0\xED\xE8\xF2\xFC \xE8\xE7\xEC\xE5\xED\xE5\xED\xE8\xFF \xEF\xE5\xF0\xE5\xE4 \xE2\xFB\xF5\xEE\xE4\xEE\xEC?")
            : controllerUiText("NAME / A: letter   X: erase   Y: space   Start: done   B: back", "\xC8\xCC\xDF / A: \xE1\xF3\xEA\xE2\xE0  X: \xF1\xF2\xE5\xF0\xE5\xF2\xFC  Y: \xEF\xF0\xEE\xE1\xE5\xEB  Start: OK  B: \xED\xE0\xE7\xE0\xE4"));
        bufferDrawRect(buffer, width, 18, 34, width - 19, 59, _colorTable[992]);
        text(30, 42, (value + "_").c_str());
        for (int i = 0; i < cells; i++) {
            int x = 21 + (i % columns) * 38;
            int y = 74 + (i / columns) * 26;
            bufferDrawRect(buffer, width, x, y, x + 34, y + 23,
                _colorTable[i == selected ? 18979 : 992]);
            char letter[] = { static_cast<char>(letterAt(i)), '\0' };
            text(x + 13, y + 7, letter);
        }
        text(18, 195, russian ? controllerUiText("L1: RUS / ENG   R1: case   Arrows: select", "L1: \xD0\xD3\xD1 / \xC0\xCD\xC3   R1: \xF0\xE5\xE3\xE8\xF1\xF2\xF0   \xD1\xF2\xF0\xE5\xEB\xEA\xE8: \xE2\xFB\xE1\xEE\xF0") : controllerUiText("L1: ENG / RUS   R1: case   Arrows: select", "L1: \xC0\xCD\xC3 / \xD0\xD3\xD1   R1: \xF0\xE5\xE3\xE8\xF1\xF2\xF0   \xD1\xF2\xF0\xE5\xEB\xEA\xE8: \xE2\xFB\xE1\xEE\xF0"));
        const char* labels[] = { "L1: ENG/RUS", "R1: a/A", controllerUiText("X: erase", "X: \xF1\xF2\xE5\xF0\xE5\xF2\xFC"), controllerUiText("Y: space", "Y: \xEF\xF0\xEE\xE1\xE5\xEB"), "Start: OK", controllerUiText("B: back", "B: \xED\xE0\xE7\xE0\xE4") };
        const char* confirmLabels[] = { "", "", controllerUiText("X: discard", "X: \xF1\xE1\xF0\xEE\xF1"), "", "Start: OK", controllerUiText("B: edit", "B: \xE2\xE2\xEE\xE4") };
        for (int i = 0; i < 6; i++) text(14 + i * 86, 220, (confirmExit ? confirmLabels : labels)[i]);
        if (confirmExit) {
            bufferFill(buffer + width * 68 + 18, width - 36, 119, width, _colorTable[0]);
            bufferDrawRect(buffer, width, 18, 68, width - 19, 186, _colorTable[32747]);
            text(38, 88, controllerUiText("Save this name?", "\xD1\xEE\xF5\xF0\xE0\xED\xE8\xF2\xFC \xFD\xF2\xEE \xE8\xEC\xFF?"));
            text(38, 113, controllerUiText("A / Start / Enter: SAVE", "A / Start / Enter: \xD1\xCE\xD5\xD0\xC0\xCD\xC8\xD2\xDC"));
            text(38, 137, controllerUiText("X / Delete: DISCARD CHANGES", "X / Delete: \xCE\xD2\xCC\xC5\xCD\xC8\xD2\xDC \xC8\xC7\xCC\xC5\xCD\xC5\xCD\xC8\xDF"));
            text(38, 161, controllerUiText("B / Esc: KEEP EDITING", "B / Esc: \xCF\xD0\xCE\xC4\xCE\xCB\xC6\xC8\xD2\xDC \xC2\xC2\xCE\xC4"));
        }
        windowRefresh(win);
        int key = gamepadUiGetInput(UiGamepadContext::Text);
        if (_game_user_wants_to_quit != 0) break;
        if (confirmExit) {
            if (key == KEY_ESCAPE) {
                confirmExit = false;
                gamepadBeginUiInput();
            } else if (key == KEY_BACKSPACE || key == KEY_DELETE) {
                break;
            } else if (key == KEY_RETURN || key == UI_ACTIVATE) {
                std::strcpy(name, value.c_str());
                result = 0;
                break;
            }
            renderPresent();
            sharedFpsLimiter.throttle();
            continue;
        }
        if (key == KEY_ESCAPE) {
            if (!value.empty() && value != original) {
                confirmExit = true;
                gamepadBeginUiInput();
                renderPresent();
                sharedFpsLimiter.throttle();
                continue;
            }
            break;
        }
        if (key == KEY_RETURN && !value.empty()) {
            std::strcpy(name, value.c_str());
            result = 0;
            break;
        }
        if (key == KEY_ARROW_LEFT || key == KEY_ARROW_RIGHT) {
            int row = selected / columns;
            selected = row * columns + (selected % columns + (key == KEY_ARROW_LEFT ? -1 : 1) + columns) % columns;
        } else if (key == KEY_ARROW_UP || key == KEY_ARROW_DOWN) {
            selected = (selected + (key == KEY_ARROW_UP ? -columns : columns) + cells) % cells;
        } else if (key == UI_TEXT_LANGUAGE) russian = !russian;
        else if (key == UI_TEXT_CASE) lowercase = !lowercase;
        else if (key == KEY_BACKSPACE || key == KEY_DELETE) {
            if (!value.empty()) value.pop_back();
        } else {
            int letter = 0;
            if (key == UI_ACTIVATE) letter = letterAt(selected);
            else if (key >= 18200 && key < 18200 + cells) {
                selected = key - 18200;
                letter = letterAt(selected);
            } else if (key >= 32 && key <= 255) letter = key;
            if (letter != 0 && value.size() < static_cast<size_t>(maxLength)) value += static_cast<char>(letter);
        }
        renderPresent();
        sharedFpsLimiter.throttle();
    }
    windowDestroy(win);
    fontSetCurrent(oldFont);
    gamepadBeginUiInput();
    return result;
}

} // namespace fallout
