"""Build an isolated harness from the actual two reload function bodies.

The UI implementation has no test link target. Extracting the current bodies
avoids a second implementation of reload logic; dependencies use fake game
state so this check never starts a game or touches a save.
Usage: python interface_reload_test.py src/interface.cc /tmp/reload-test.cc
"""
from pathlib import Path
import re
import sys


def function(source, name):
    match = re.search(r"^(?:static )?(?:int|void) " + name + r"\([^)]*\)\n\{", source, re.M)
    assert match, name
    end = match.end()
    depth = 1
    while depth:
        if source[end] == "{":
            depth += 1
        elif source[end] == "}":
            depth -= 1
        end += 1
    return source[match.start():end]


source = Path(sys.argv[1]).read_text()
prelude = r'''
#include <algorithm>
#include <cassert>
#include <cstdio>
#include "interface.h"
#include "inventory.h"
#include "combat_defs.h"
#include "game_sound.h"
namespace fallout {
struct InterfaceItemState { Object* item; int isWeapon; int action; };
static Object dude;
static Object weapon;
Object* gDude = &dude;
int gInterfaceBarWindow = 1;
int gInterfaceCurrentHand = HAND_LEFT;
static InterfaceItemState gInterfaceItemStates[2];
int _combat_free_move = 0;
static bool combat;
static int fill, attempts, cycles, updates, sounds, paints;
static int lastReloadHitMode;
bool isInCombat() { return combat; }
int weaponAttemptReload(Object* owner, Object* item) {
    assert(owner == gDude && item == &weapon);
    attempts++;
    if (fill == 0) return -1;
    fill--;
    return 0;
}
int interfaceCycleItemAction() {
    cycles++;
    gInterfaceItemStates[gInterfaceCurrentHand].action = INTERFACE_ITEM_ACTION_PRIMARY;
    return 0;
}
int interfaceUpdateItems(bool animated, int left, int right) {
    assert(!animated && left == INTERFACE_ITEM_ACTION_DEFAULT && right == INTERFACE_ITEM_ACTION_DEFAULT);
    updates++;
    return 0;
}
char* sfxBuildWeaponName(int, Object*, int, Object*) { static char s[] = "reload"; return s; }
int soundPlayFile(const char*) { sounds++; return 0; }
int itemGetActionPointCost(Object* owner, int hitMode, bool aiming) {
    assert(owner == gDude && !aiming);
    lastReloadHitMode = hitMode;
    return 2;
}
void interfaceRenderActionPoints(int ap, int) {
    assert(ap == dude.data.critter.combat.ap);
    paints++;
}
'''
checks = r'''
static void setup(int action, int loaded = 0, bool inCombat = true) {
    combat = inCombat;
    fill = loaded;
    attempts = cycles = updates = sounds = paints = 0;
    gInterfaceBarWindow = 1;
    gInterfaceCurrentHand = HAND_LEFT;
    gInterfaceItemStates[HAND_LEFT] = { &weapon, 1, action };
    gInterfaceItemStates[HAND_RIGHT] = { &weapon, 1, action };
    dude.data.critter.combat.ap = 10;
}
} // namespace fallout
int main() {
    using namespace fallout;
    for (int mode = INTERFACE_ITEM_ACTION_PRIMARY; mode <= INTERFACE_ITEM_ACTION_RELOAD; mode++) {
        setup(mode);
        interfaceReloadWeapon();
        interfaceReloadWeapon();
        assert(gInterfaceItemStates[HAND_LEFT].action == mode);
        assert(dude.data.critter.combat.ap == 10 && attempts == 2);
        assert(cycles == 0 && updates == 0 && sounds == 0 && paints == 0);
    }
    for (int mode = INTERFACE_ITEM_ACTION_PRIMARY; mode < INTERFACE_ITEM_ACTION_RELOAD; mode++) {
        setup(mode, 2);
        interfaceReloadWeapon();
        assert(gInterfaceItemStates[HAND_LEFT].action == mode);
        assert(dude.data.critter.combat.ap == 8 && cycles == 0 && attempts == 3);
        assert(updates == 1 && sounds == 1 && paints == 1);
        interfaceReloadWeapon(); // The next tap must do nothing.
        assert(gInterfaceItemStates[HAND_LEFT].action == mode && dude.data.critter.combat.ap == 8);
        assert(updates == 1 && sounds == 1 && paints == 1);
    }
    setup(INTERFACE_ITEM_ACTION_RELOAD, 1);
    interfaceReloadWeapon();
    assert(cycles == 1 && gInterfaceItemStates[HAND_LEFT].action == INTERFACE_ITEM_ACTION_PRIMARY);
    setup(INTERFACE_ITEM_ACTION_SECONDARY, 1, false);
    interfaceReloadWeapon();
    assert(dude.data.critter.combat.ap == 10 && paints == 0 && sounds == 1);
    setup(INTERFACE_ITEM_ACTION_PRIMARY, 1);
    dude.data.critter.combat.ap = 1;
    interfaceReloadWeapon();
    assert(attempts == 0 && dude.data.critter.combat.ap == 1 && cycles == 0);
    setup(INTERFACE_ITEM_ACTION_PRIMARY, 1);
    gInterfaceCurrentHand = HAND_RIGHT;
    interfaceReloadWeapon();
    assert(lastReloadHitMode == HIT_MODE_RIGHT_WEAPON_RELOAD && dude.data.critter.combat.ap == 8);
    setup(INTERFACE_ITEM_ACTION_PRIMARY, 1);
    gInterfaceItemStates[HAND_LEFT].isWeapon = 0;
    interfaceReloadWeapon();
    assert(attempts == 0 && dude.data.critter.combat.ap == 10);
    setup(INTERFACE_ITEM_ACTION_PRIMARY, 1);
    gInterfaceItemStates[HAND_LEFT].item = nullptr;
    interfaceReloadWeapon();
    assert(attempts == 0);
    setup(INTERFACE_ITEM_ACTION_PRIMARY, 1);
    gInterfaceBarWindow = -1;
    interfaceReloadWeapon();
    assert(attempts == 0);
    puts("PASS: actual reload bodies; repeated no-op, all shot/aim/burst modes, success/failure AP, explicit reload, either hand, no weapon/UI.");
}
'''
Path(sys.argv[2]).write_text(prelude + function(source, "_intface_item_reload")
                            + "\n" + function(source, "interfaceReloadWeapon") + checks)
