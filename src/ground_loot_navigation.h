#ifndef FALLOUT_GROUND_LOOT_NAVIGATION_H
#define FALLOUT_GROUND_LOOT_NAVIGATION_H

#include <vector>

namespace fallout {

enum GroundLootEvent {
    GROUND_LOOT_RESET = 18320,
    GROUND_LOOT_UP,
    GROUND_LOOT_DOWN,
    GROUND_LOOT_LEFT,
    GROUND_LOOT_RIGHT,
    GROUND_LOOT_ACTIVATE,
    GROUND_LOOT_NEAREST_CORPSE,
    GROUND_LOOT_CANCEL,
};

struct GroundLootPoint { int id; int x; int y; };
int groundLootChoose(const std::vector<GroundLootPoint>& points, int x, int y,
    int direction, int excludeId);

struct GroundLootInput {
    bool modifier = false;
    bool up = false;
    bool down = false;
    bool left = false;
    bool right = false;
    bool activate = false;
    bool view = false;
    bool cancel = false;
};
struct GroundLootCommand { bool reset; int action; };
GroundLootCommand groundLootPoll(GroundLootInput& previous, const GroundLootInput& current,
    bool viewAvailable = false, bool focused = false);
bool groundLootViewAvailable();
bool groundLootHasFocus();
void groundLootUpdate();
void groundLootReset();

// Called only from the world event loop, never from the input pump.
bool groundLootHandleEvent(int event);

} // namespace fallout
#endif
