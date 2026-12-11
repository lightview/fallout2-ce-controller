#include "inventory_transfer.h"

#include <cassert>
#include <cstdio>

namespace fallout {

int _gStealCount = 0;
int _gStealSize = 0;
static Object thief;
static Object npc;
static Object item;
static Object nestedBag;
static Object* expectedFrom;
static Object* expectedTo;
static bool expectedPlanting;
static int stealResult;
static int moveResult;
static int rolls;
static int moves;

int itemGetSize(Object* obj)
{
    assert(obj == &item);
    return 3;
}

int skillsPerformStealing(Object* who, Object* target, Object* what, bool planting)
{
    assert(who == &thief && target == &npc && what == &item);
    assert(planting == expectedPlanting);
    assert(_gStealCount > 0); // Penalty applies to this attempt too.
    rolls++;
    return stealResult;
}

int itemMove(Object* from, Object* to, Object* what, int quantity)
{
    assert(from == expectedFrom && to == expectedTo && what == &item);
    assert(quantity == 1 || quantity == 7);
    moves++;
    return moveResult;
}

static InventoryMoveResult transfer(bool planting, bool stealing = true, int quantity = 1)
{
    expectedPlanting = planting;
    expectedFrom = planting ? &thief : &npc;
    expectedTo = planting ? &npc : &thief;
    return inventoryAttemptTransfer(&thief, &npc, expectedFrom, expectedTo,
        &item, quantity, stealing, planting);
}

} // namespace fallout

int main()
{
    using namespace fallout;
    InventoryStealSession session;
    stealResult = 1;
    session.record(transfer(false));
    assert(!session.caught && session.xp == 10 && moves == 1 && rolls == 1);
    session.record(transfer(true, true, 7)); // Plant checks NPC, never the thief.
    assert(!session.caught && session.xp == 30 && moves == 2 && rolls == 2);
    assert(_gStealCount == 2 && _gStealSize == 6);

    moveResult = -1; // Weight/capacity failure earns no XP.
    session.record(transfer(false));
    assert(!session.caught && session.xp == 30 && _gStealCount == 3);
    moveResult = 0;
    stealResult = 0; // Caught: no move, session must close with no XP award.
    session.record(transfer(false));
    assert(session.caught && session.xp == 30 && moves == 3 && rolls == 4);
    session.record(INVENTORY_MOVE_RESULT_SUCCESS);
    assert(session.caught && session.xp == 30); // Cannot overwrite a caught result.
    assert(_gStealCount == 4);

    InventoryStealSession plantingSession;
    plantingSession.record(transfer(true));
    assert(plantingSession.caught && plantingSession.xp == 0 && moves == 3);

    int beforeRolls = rolls;
    int beforeCount = _gStealCount;
    assert(transfer(false, true, -1) == INVENTORY_MOVE_RESULT_FAILED);
    assert(transfer(false, true, 0) == INVENTORY_MOVE_RESULT_FAILED);
    assert(rolls == beforeRolls && _gStealCount == beforeCount && moves == 3);
    // Regular corpse/container looting is not stealing and has no RNG penalty.
    assert(transfer(false, false) == INVENTORY_MOVE_RESULT_SUCCESS);
    assert(rolls == beforeRolls && _gStealCount == beforeCount && moves == 4);

    // The actual owner may be a nested inventory; the victim remains the NPC.
    stealResult = 1;
    expectedFrom = &nestedBag;
    expectedTo = &thief;
    expectedPlanting = false;
    assert(inventoryAttemptTransfer(&thief, &npc, &nestedBag, &thief,
        &item, 1, true, false) == INVENTORY_MOVE_RESULT_SUCCESS);
    puts("PASS: theft/plant victim, caught stops movement, attempt penalties, XP session, cancellation, capacity, normal loot, nested owner.");
}
