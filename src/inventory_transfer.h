#ifndef FALLOUT_INVENTORY_TRANSFER_H
#define FALLOUT_INVENTORY_TRANSFER_H

#include "obj_types.h"

namespace fallout {

enum InventoryMoveResult {
    INVENTORY_MOVE_RESULT_FAILED,
    INVENTORY_MOVE_RESULT_CAUGHT_STEALING,
    INVENTORY_MOVE_RESULT_SUCCESS,
};

// Shared by mouse dragging and direct gamepad transfers. The loot loop owns
// the session and performs native cleanup/XP/pickup scripts after closing.
struct InventoryStealSession {
    bool caught = false;
    int xp = 0;
    int nextXp = 10;

    void record(InventoryMoveResult result)
    {
        if (caught) return;
        if (result == INVENTORY_MOVE_RESULT_CAUGHT_STEALING) {
            caught = true;
        } else if (result == INVENTORY_MOVE_RESULT_SUCCESS) {
            xp += nextXp;
            nextXp += 10;
        }
    }
};

InventoryMoveResult inventoryAttemptTransfer(Object* thief, Object* target,
    Object* from, Object* to, Object* item, int quantity, bool stealing, bool planting);

} // namespace fallout

#endif
