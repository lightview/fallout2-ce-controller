#ifndef FALLOTT_GAMEPAD_H
#define FALLOTT_GAMEPAD_H

#include "obj_types.h"
#include "ui_gamepad.h"

namespace fallout {

bool gamepadInit();
void gamepadExit();
void gamepadProcessButtons();
bool gamepadIsConnected();
bool gamepadIsUiModalActive();
void gamepadWarpCursor(int x, int y);
// Limit these bindings to one screen's input polling, never its child dialogs.
void gamepadBeginUiInput();
void gamepadEndUiInput();
int gamepadUiGetInput(UiGamepadContext context);
void gamepadBeginSkilldex();
void gamepadBeginLootNavigation();
void gamepadResetSkillAdjustmentRepeat();
int gamepadGetSkillAdjustmentRepeat();
void gamepadBlockSkillAdjustmentRepeat();

// Returns and clears a pending loot screen navigation command queued by the
// gamepad layer (0 none, 1 down, 2 up, 3 switch side, 4 transfer).
int gamepadTakeLootNavCommand();
// Returns and clears a pending barter screen navigation command queued by
// the gamepad layer (0 none, 1 down, 2 up, 3 panel left, 4 panel right,
// 5 move item, 6 offer deal).
int gamepadTakeBarterNavCommand();
// Returns and clears a pending dialog option navigation command queued by
// the gamepad layer (0 none, 1 up, 2 down, 3 activate).
int gamepadTakeDialogNavCommand();
// Returns and clears a pending inventory screen navigation command queued
// by the gamepad layer (0 none, 1 down, 2 up, 3 = A: item to hand 1 or take
// off the selected slot, 4 = X: item to hand 2 or take off, 5 right into
// the equipment slots, 6 left back to the list).
int gamepadTakeInvenNavCommand();
// Session-marks a corpse the player took loot from (loot highlight colors
// partially looted corpses differently).
void gamepadMarkCorpseLooted(Object* critter);
void gamepadGetInput(int* deltaX, int* deltaY, int* buttons);

} // namespace fallout

#endif /* FALLOTT_GAMEPAD_H */
