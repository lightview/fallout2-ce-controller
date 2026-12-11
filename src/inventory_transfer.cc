#include "inventory_transfer.h"

#include "item.h"
#include "skill.h"

namespace fallout {

InventoryMoveResult inventoryAttemptTransfer(Object* thief, Object* target,
    Object* from, Object* to, Object* item, int quantity, bool stealing, bool planting)
{
    if (quantity <= 0) return INVENTORY_MOVE_RESULT_FAILED;

    if (stealing) {
        _gStealCount++;
        _gStealSize += itemGetSize(item);
        if (skillsPerformStealing(thief, target, item, planting) == 0) {
            return INVENTORY_MOVE_RESULT_CAUGHT_STEALING;
        }
    }

    return itemMove(from, to, item, quantity) == -1
        ? INVENTORY_MOVE_RESULT_FAILED
        : INVENTORY_MOVE_RESULT_SUCCESS;
}

} // namespace fallout
