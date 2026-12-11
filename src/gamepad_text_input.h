#ifndef FALLOUT_GAMEPAD_TEXT_INPUT_H
#define FALLOUT_GAMEPAD_TEXT_INPUT_H
namespace fallout {
// 0 accepted, -1 cancelled. Buffer is changed only on acceptance.
int gamepadEditName(char* name, int maxLength);
}
#endif
