#ifndef FALLOUT_COMBAT_TARGET_H
#define FALLOUT_COMBAT_TARGET_H

namespace fallout {

struct Object;

enum CombatTargetEvent {
    COMBAT_TARGET_NEAREST = 18340,
    COMBAT_TARGET_PREVIOUS,
    COMBAT_TARGET_NEXT,
    COMBAT_TARGET_ATTACK,
    COMBAT_TARGET_CANCEL,
};

struct CombatTargetInput {
    bool view = false;
    bool left = false;
    bool right = false;
    bool attack = false;
    bool cancel = false;
};

// Always poll, including child dialogs, to consume held buttons on return.
int combatTargetPoll(CombatTargetInput& previous, const CombatTargetInput& current,
    bool available, bool active);
bool combatTargetControlsAvailable();
bool combatTargetIsActive();
// Native outline refreshes must retain the explicitly selected target colour.
bool combatTargetKeepOutline(Object* object, bool enabled);

// Rendering and native actions belong exclusively to the world loop.
bool combatTargetHandleEvent(int event);
void combatTargetUpdate();
void combatTargetRequestNearest();
void combatTargetClearRequest();
void combatTargetReset(bool restoreMouseMode);

} // namespace fallout
#endif
