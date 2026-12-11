#include "skill_target.h"
#include "combat.h"
#include "combat_target.h"
#include "game.h"
#include "game_mouse.h"
#include "interface.h"
#include "object.h"
#include "proto.h"
#include "settings.h"
#include "skill.h"

#include <cassert>
#include <cstdio>
#include <map>
#include <set>
#include <vector>

namespace fallout {
static std::vector<Object> objects;
Object* gDude;
unsigned int gCombatState = 0;
int gElevation = 0;
Settings settings;
int GameMode::currentGameMode = 0;
void GameMode::enterGameMode(int value) { currentGameMode |= value; }
void GameMode::exitGameMode(int value) { currentGameMode &= ~value; }
static std::map<int, Rect> rects;
static std::map<int, Proto> protos;
static std::set<int> covered;
static int currentMap = 1, mode = GAME_MOUSE_MODE_MOVE;
static int cursorX = 0, cursorY = 0, lastId = -1, lastSkill = -1, uses = 0;
static bool enabled = true, connected = true, busy = false;
static Object* heldItem = nullptr;
static bool aiming = false, pendingAim = false;
static int nearest = 0, shots = 0, itemUses = 0;
static int leftAction = INTERFACE_ITEM_ACTION_PRIMARY, rightAction = INTERFACE_ITEM_ACTION_PRIMARY;
int screenGetWidth() { return 640; }
int screenGetHeight() { return 480; }
bool interfaceBarEnabled() { return enabled; }
bool gameMouseIsEnabled() { return enabled; }
bool gamepadIsConnected() { return connected; }
int gameMouseGetMode() { return mode; }
void gameMouseSetMode(int value) { mode = value; }
int gameMouseSetCursor(int) { return 0; }
int mapGetCurrentMap() { return currentMap; }
int animationIsBusy(Object*) { return busy; }
int tileDistanceBetween(int a, int b) { return a > b ? a - b : b - a; }
void gamepadWarpCursor(int x, int y) { cursorX = x; cursorY = y; }
void displayMonitorAddMessage(char*) { }
int interfaceGetActiveItem(Object** out) { *out = heldItem; return 0; }
int interfaceGetCurrentHand() { return 0; }
int interfaceGetItemActions(int* left, int* right) { *left = leftAction; *right = rightAction; return 0; }
int interfaceUpdateItems(bool, int left, int right) { leftAction = left; rightAction = right; return 0; }
void groundLootReset() { }
void mouseGetPosition(int* x, int* y) { *x = cursorX; *y = cursorY; }
bool combatTargetControlsAvailable() { return isInCombat(); }
bool combatTargetIsActive() { return aiming; }
void combatTargetReset(bool) { aiming = false; }
void combatTargetRequestNearest() { pendingAim = true; }
void combatTargetClearRequest() { pendingAim = false; }
void combatTargetUpdate() { if (pendingAim && isInCombat()) { pendingAim = false; aiming = true; nearest++; } }
bool combatTargetHandleEvent(int event) {
    if (event == COMBAT_TARGET_ATTACK) shots++;
    if (event == COMBAT_TARGET_NEAREST) { nearest++; aiming = true; }
    return true;
}
void _intface_use_item() {
    if (heldItem == nullptr || protos.at(heldItem->pid).item.type == ITEM_TYPE_WEAPON) {
        mode = GAME_MOUSE_MODE_CROSSHAIR;
        gCombatState = COMBAT_STATE_0x01 | COMBAT_STATE_0x02;
        combatTargetUpdate();
    } else mode = GAME_MOUSE_MODE_USE_CROSSHAIR;
}
void gameMouseUseActiveItemOn(Object* target) {
    itemUses++; lastId = target->id; skillTargetRememberItemUse(target, heldItem);
}
int protoGetProto(int pid, Proto** out) { *out = &protos.at(pid); return 0; }
int itemGetType(Object* obj) { return protos.at(obj->pid).item.type; }
int objectListCreate(int, int, int type, Object*** out) {
    static std::vector<Object*> found;
    found.clear();
    for (auto& obj : objects) if (FID_TYPE(obj.fid) == type) found.push_back(&obj);
    *out = found.data(); return static_cast<int>(found.size());
}
void objectListFree(Object**) { }
void objectGetRect(Object* obj, Rect* out) { *out = rects.at(obj->id); }
int _obj_intersects_with(Object* obj, int x, int y) {
    const Rect& r = rects.at(obj->id); return x == r.left && y == r.bottom;
}
Object* gameMouseGetObjectAtPoint(int x, int y, int type, bool self, int) {
    assert(type == -1 && self);
    for (auto& obj : objects) if (!covered.count(obj.id) && _obj_intersects_with(&obj, x, y)) return &obj;
    return nullptr;
}
char* objectGetName(Object*) { static char name[] = "target"; return name; }
int actionUseSkill(Object* user, Object* target, int skill) {
    assert(user == gDude);
    lastId = target->id; lastSkill = skill; uses++; return 0;
}
static Object& add(int id, int type, int tile, int x) {
    Object obj = {}; obj.id = id; obj.pid = (type << 24) | id;
    obj.fid = type << 24; obj.tile = tile;
    objects.push_back(obj); rects[id] = { x, 98, x + 2, 100 };
    protos[obj.pid] = {};
    return objects.back();
}
static int pointedId() {
    auto* obj = gameMouseGetObjectAtPoint(cursorX, cursorY, -1, true, gElevation);
    return obj == nullptr ? -1 : obj->id;
}
static void begin(int selectedMode) {
    int oldX = cursorX, oldY = cursorY;
    mode = selectedMode; skillTargetBegin(mode, oldX, oldY);
}
} // namespace fallout

int main()
{
    using namespace fallout;
    objects.reserve(20);
    gDude = &add(1, OBJ_TYPE_CRITTER, 100, 100);
    add(2, OBJ_TYPE_CRITTER, 103, 130);
    add(3, OBJ_TYPE_CRITTER, 101, 150).data.critter.combat.results = DAM_DEAD;
    add(4, OBJ_TYPE_CRITTER, 102, 170).flags = OBJECT_HIDDEN;
    add(5, OBJ_TYPE_CRITTER, 101, 190); covered.insert(5);
    auto& door = add(6, OBJ_TYPE_SCENERY, 104, 220);
    protos[door.pid].scenery.type = SCENERY_TYPE_DOOR;
    auto& chest = add(7, OBJ_TYPE_ITEM, 105, 250);
    protos[chest.pid].item.type = ITEM_TYPE_CONTAINER;
    auto& terminal = add(8, OBJ_TYPE_SCENERY, 101, 280);
    protos[terminal.pid].scenery.type = SCENERY_TYPE_GENERIC;
    add(9, OBJ_TYPE_SCENERY, 101, 900); // Offscreen door.
    protos[objects.back().pid].scenery.type = SCENERY_TYPE_DOOR;
    settings.system.language = "russian";

    begin(GAME_MOUSE_MODE_USE_FIRST_AID);
    assert(pointedId() == 1 && uses == 0 && skillTargetCanCycle());
    skillTargetHandleEvent(SKILL_TARGET_NEXT); assert(pointedId() == 2 && uses == 0);
    skillTargetHandleEvent(SKILL_TARGET_NEXT); assert(pointedId() == 1);
    skillTargetHandleEvent(SKILL_TARGET_CANCEL); assert(mode == GAME_MOUSE_MODE_MOVE);
    begin(GAME_MOUSE_MODE_USE_DOCTOR); assert(pointedId() == 1 && uses == 0);
    skillTargetReset();

    begin(GAME_MOUSE_MODE_USE_LOCKPICK); assert(pointedId() == 6 && uses == 0);
    skillTargetHandleEvent(SKILL_TARGET_NEXT); assert(pointedId() == 7);
    begin(GAME_MOUSE_MODE_USE_LOCKPICK);
    assert(uses == 1 && lastId == 7 && lastSkill == SKILL_LOCKPICK && mode == GAME_MOUSE_MODE_MOVE);
    begin(GAME_MOUSE_MODE_USE_LOCKPICK); assert(uses == 2 && lastId == 7);
    busy = true;
    begin(GAME_MOUSE_MODE_USE_LOCKPICK); assert(uses == 2); // No queued attempts while walking/using.
    busy = false;
    skillTargetHandleEvent(SKILL_TARGET_CANCEL);
    begin(GAME_MOUSE_MODE_USE_STEAL); assert(pointedId() == 2 && uses == 2);
    begin(GAME_MOUSE_MODE_USE_STEAL); assert(uses == 3 && lastId == 2 && lastSkill == SKILL_STEAL);

    skillTargetReset(); cursorX = 10; cursorY = 10;
    begin(GAME_MOUSE_MODE_USE_SCIENCE); assert(cursorX == 10 && cursorY == 10 && uses == 3);
    assert(!skillTargetCanCycle()); // No discovery of usable science objects.
    gamepadWarpCursor(rects[8].left, rects[8].bottom);
    skillTargetRememberUse(&terminal, SKILL_SCIENCE); // Native manual-click hook.
    mode = GAME_MOUSE_MODE_MOVE;
    skillTargetUpdate();
    begin(GAME_MOUSE_MODE_USE_SCIENCE); assert(uses == 4 && lastId == 8 && lastSkill == SKILL_SCIENCE);
    skillTargetRememberUse(&terminal, SKILL_REPAIR);
    begin(GAME_MOUSE_MODE_USE_REPAIR); assert(uses == 5 && lastSkill == SKILL_REPAIR);
    cursorX = 10; cursorY = 10;
    begin(GAME_MOUSE_MODE_USE_REPAIR); assert(uses == 5); // Cursor moved -> no stale repeat.
    gamepadWarpCursor(rects[8].left, rects[8].bottom);
    currentMap++;
    begin(GAME_MOUSE_MODE_USE_REPAIR); assert(uses == 5); // Same ID on another map cannot repeat.
    skillTargetReset();
    begin(GAME_MOUSE_MODE_USE_TRAPS); assert(uses == 5 && pointedId() == 8 && !skillTargetCanCycle());
    gCombatState = COMBAT_STATE_0x01;
    assert(!skillTargetControlsAvailable());
    begin(GAME_MOUSE_MODE_USE_DOCTOR); assert(uses == 5);
    gCombatState = 0;
    skillTargetReset(); mode = GAME_MOUSE_MODE_MOVE;
    Object tool = {}; tool.pid = 84; tool.id = 100; heldItem = &tool;
    protos[84] = {}; protos[84].item.type = ITEM_TYPE_MISC;
    skillTargetUseHand(cursorX, cursorY);
    assert(pointedId() == 6 && mode == GAME_MOUSE_MODE_USE_CROSSHAIR && itemUses == 0);
    skillTargetUseHand(cursorX, cursorY);
    assert(itemUses == 1 && lastId == 6 && uses == 5); // Item-on-object, never bare Lockpick.
    skillTargetHandleEvent(SKILL_TARGET_NEXT); assert(pointedId() == 7);
    skillTargetUseHand(cursorX, cursorY); assert(itemUses == 2 && lastId == 7);
    skillTargetHandleEvent(SKILL_TARGET_CANCEL); assert(mode == GAME_MOUSE_MODE_MOVE);
    tool.pid = 308; protos[308] = {}; protos[308].item.type = ITEM_TYPE_MISC;
    cursorX = 10; cursorY = 10;
    skillTargetUseHand(cursorX, cursorY); assert(cursorX == 10 && itemUses == 2);
    gamepadWarpCursor(rects[8].left, rects[8].bottom);
    skillTargetRememberItemUse(&terminal, &tool);
    skillTargetUseHand(cursorX, cursorY); assert(itemUses == 3 && lastId == 8);
    tool.pid = PROTO_ID_DOCTORS_BAG;
    protos[tool.pid] = {}; protos[tool.pid].item.type = ITEM_TYPE_MISC;
    skillTargetUseHand(cursorX, cursorY); assert(pointedId() == 1 && itemUses == 3);
    skillTargetReset();
    tool.pid = 999; protos[999] = {}; protos[999].item.type = ITEM_TYPE_WEAPON;
    leftAction = INTERFACE_ITEM_ACTION_RELOAD;
    skillTargetUseHand(cursorX, cursorY);
    assert(nearest == 1 && shots == 0 && leftAction == INTERFACE_ITEM_ACTION_PRIMARY);
    skillTargetUseHand(cursorX, cursorY); assert(shots == 1 && nearest == 1);
    leftAction = INTERFACE_ITEM_ACTION_RELOAD;
    skillTargetUseHand(cursorX, cursorY);
    assert(shots == 2 && leftAction == INTERFACE_ITEM_ACTION_PRIMARY);
    gCombatState = 0; aiming = false;
    skillTargetReset();

    SkillTargetInput previous, input;
    input.left = true;
    assert(skillTargetPoll(previous, input, true, true) == SKILL_TARGET_PREVIOUS);
    assert(skillTargetPoll(previous, input, true, true) == 0);
    input.cancel = true;
    assert(skillTargetPoll(previous, input, false, true) == 0);
    assert(skillTargetPoll(previous, input, true, true) == 0); // Held B returning from a modal.

    tool.pid = 308; heldItem = &tool;
    assert(skillTargetRepeatTool(&tool));
    mode = GAME_MOUSE_MODE_USE_CROSSHAIR;
    assert(skillTargetControlsAvailable() && !skillTargetCanCycle());
    skillTargetHandleEvent(SKILL_TARGET_CANCEL); assert(mode == GAME_MOUSE_MODE_MOVE);
    tool.pid = PROTO_ID_DOCTORS_BAG; assert(!skillTargetRepeatTool(&tool));
    tool.pid = PROTO_ID_STIMPACK; assert(!skillTargetRepeatTool(&tool));
    tool.pid = 84; connected = false; assert(!skillTargetRepeatTool(&tool));
    connected = true; gCombatState = COMBAT_STATE_0x01; assert(!skillTargetRepeatTool(&tool));
    gCombatState = 0;
    puts("skill targets: self/nearby selection, explicit retries, manual science/repair, modal edges and tool guards OK");
}
