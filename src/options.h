#ifndef OPTIONS_H
#define OPTIONS_H

namespace fallout {

int showOptions();
// Gamepad options menu navigation: center of option button [index]
// (0 = Save, 1 = Load, 2 = Preferences, 3 = Exit, 4 = Done) in screen
// coordinates.
bool optionsMenuGetButtonCenter(int index, int* x, int* y);
int showPause(bool a1);
int _init_options_menu();

} // namespace fallout

#endif /* OPTIONS_H */
