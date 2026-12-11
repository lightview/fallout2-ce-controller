#include "ground_loot_navigation.h"
#include "combat.h"
#include "game.h"
#include "game_mouse.h"
#include "interface.h"
#include "item.h"
#include "object.h"
#include "proto_types.h"
#include "settings.h"

#include <cassert>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>
#include <vector>

namespace fallout {
static Object dude;
Object* gDude = &dude;
int gElevation = 0;
unsigned int gCombatState = 0;
Settings settings;
int GameMode::currentGameMode = 0;
void GameMode::enterGameMode(int value) { currentGameMode |= value; }
void GameMode::exitGameMode(int value) { currentGameMode &= ~value; }
static int currentMap = 1;
static bool enabled = true;
static bool mouseEnabled = true, connected = true;
static int cursorX = 0, cursorY = 0, mouseMode = GAME_MOUSE_MODE_ARROW;
static std::vector<Object> world;
static std::map<int, Rect> rects;
static std::set<int> occluded;
static int warpedId = -1;
static int pickedId = -1;
static int lootedId = -1;
static int labels = 0;
static int actions = 0;
int screenGetWidth() { return 640; }
int screenGetHeight() { return 480; }
int mapGetCurrentMap() { return currentMap; }
bool interfaceBarEnabled() { return enabled; }
bool gameMouseIsEnabled() { return mouseEnabled; }
bool gamepadIsConnected() { return connected; }
void mouseGetPosition(int* x, int* y) { *x = cursorX; *y = cursorY; }
int gameMouseGetMode() { return mouseMode; }
int tileDistanceBetween(int a, int b) { return a > b ? a - b : b - a; }
void tileWindowRefreshRect(Rect*, int) { }
void gamepadWarpCursor(int x, int y) {
    cursorX = x;
    cursorY = y;
    for (auto& obj : world) {
        Rect r = rects[obj.id];
        if (x == r.left && y == r.bottom) warpedId = obj.id;
    }
}
void gameMouseSetMode(int mode) { assert(mode == GAME_MOUSE_MODE_ARROW || mode == GAME_MOUSE_MODE_MOVE); mouseMode = mode; }
int tileToScreenXY(int, int* x, int* y, int) { *x = 84; *y = 92; return 0; }
int objectListCreate(int, int, int type, Object*** out) {
    static std::vector<Object*> objects;
    objects.clear();
    for (auto& obj : world) if (FID_TYPE(obj.fid) == type) objects.push_back(&obj);
    *out = objects.data();
    return static_cast<int>(objects.size());
}
void objectListFree(Object**) { }
void objectGetRect(Object* obj, Rect* out) { *out = rects[obj->id]; }
int _proto_action_can_pickup(int pid) { return pid != 900; }
int itemGetType(Object*) { return ITEM_TYPE_WEAPON; }
int _obj_intersects_with(Object* obj, int x, int y) {
    Rect r = rects[obj->id];
    return x == r.left && y == r.bottom ? 1 : 0; // Deliberately a single opaque pixel.
}
Object* gameMouseGetObjectAtPoint(int x, int y, int, bool, int) {
    for (auto& obj : world) {
        if (!occluded.count(obj.id) && _obj_intersects_with(&obj, x, y)) return &obj;
    }
    return nullptr;
}
char* objectGetName(Object*) { static char label[] = "item"; return label; }
void displayMonitorAddMessage(char*) { labels++; }
int actionPickUp(Object* owner, Object* item) {
    assert(owner == gDude);
    pickedId = item->id;
    actions++;
    return 0;
}
int _action_loot_container(Object* owner, Object* corpse) {
    assert(owner == gDude);
    assert(!groundLootHasFocus()); // No parent focus survives entry to the loot window.
    lootedId = corpse->id;
    actions++;
    return 0;
}
static void add(int id, int type, int x, int y, bool dead = false, int contents = 0) {
    Object obj = {};
    obj.id = id;
    obj.pid = id;
    obj.fid = type << 24;
    obj.tile = id + 100;
    obj.data.inventory.length = contents;
    if (dead) obj.data.critter.combat.results = DAM_DEAD;
    world.push_back(obj);
    rects[id] = { x - 2, y - 2, x + 2, y + 2 };
}
} // namespace fallout

int main()
{
    using namespace fallout;
    std::vector<GroundLootPoint> points = { { 1, 70, 100 }, { 2, 130, 100 }, { 3, 100, 150 } };
    assert(groundLootChoose(points, 100, 100, GROUND_LOOT_LEFT, -1) == 0);
    assert(groundLootChoose(points, 100, 100, GROUND_LOOT_RIGHT, -1) == 1);
    assert(groundLootChoose(points, 100, 100, GROUND_LOOT_DOWN, -1) == 2);
    assert(groundLootChoose(points, 100, 100, GROUND_LOOT_UP, -1) == -1);
    assert(groundLootChoose(points, 100, 100, GROUND_LOOT_LEFT, 1) == -1);
    GroundLootInput previous;
    GroundLootInput pressed;
    pressed.modifier = pressed.left = true;
    auto command = groundLootPoll(previous, pressed);
    assert(command.reset && command.action == GROUND_LOOT_LEFT);
    command = groundLootPoll(previous, pressed);
    assert(!command.reset && command.action == 0);
    pressed.left = false;
    pressed.activate = true;
    assert(groundLootPoll(previous, pressed).action == GROUND_LOOT_ACTIVATE);
    pressed.modifier = false;
    command = groundLootPoll(previous, pressed);
    assert(command.reset && command.action == 0);

    dude.tile = 100;
    add(1, OBJ_TYPE_ITEM, 70, 100);
    add(2, OBJ_TYPE_ITEM, 130, 100);
    add(3, OBJ_TYPE_CRITTER, 100, 150, true, 1);
    add(4, OBJ_TYPE_CRITTER, 90, 100, true, 0); // Empty corpse.
    add(5, OBJ_TYPE_CRITTER, 100, 70, false, 1); // Living NPC.
    add(6, OBJ_TYPE_ITEM, 110, 100);
    world.back().flags = OBJECT_NO_HIGHLIGHT;
    add(7, OBJ_TYPE_ITEM, 115, 100);
    world.back().flags = OBJECT_HIDDEN;
    add(8, OBJ_TYPE_ITEM, 900, 100); // Outside viewport.
    add(9, OBJ_TYPE_ITEM, 120, 100);
    world.back().elevation = 1;
    add(10, OBJ_TYPE_ITEM, 125, 100);
    world.back().pid = 900; // Cannot be picked up.
    add(11, OBJ_TYPE_ITEM, 80, 100);
    occluded.insert(11);
    add(12, OBJ_TYPE_ITEM, 40, 100);
    assert(!groundLootHandleEvent(42));
    groundLootHandleEvent(GROUND_LOOT_RESET);
    groundLootHandleEvent(GROUND_LOOT_LEFT);
    assert(warpedId == 1 && labels == 1);
    groundLootHandleEvent(GROUND_LOOT_ACTIVATE);
    assert(pickedId == 1 && actions == 1);
    groundLootHandleEvent(GROUND_LOOT_ACTIVATE);
    assert(actions == 1); // Selection consumed; no repeated pickup.
    groundLootHandleEvent(GROUND_LOOT_RESET);
    groundLootHandleEvent(GROUND_LOOT_DOWN);
    groundLootHandleEvent(GROUND_LOOT_ACTIVATE);
    assert(lootedId == 3 && actions == 2);
    groundLootHandleEvent(GROUND_LOOT_RESET);
    groundLootHandleEvent(GROUND_LOOT_UP);
    groundLootHandleEvent(GROUND_LOOT_ACTIVATE);
    assert(actions == 2); // Never talks to or attacks a living NPC.
    groundLootHandleEvent(GROUND_LOOT_RIGHT);
    assert(warpedId == 2);
    currentMap++;
    groundLootHandleEvent(GROUND_LOOT_ACTIVATE);
    assert(actions == 2);
    groundLootHandleEvent(GROUND_LOOT_RESET);
    groundLootHandleEvent(GROUND_LOOT_RIGHT);
    occluded.insert(2);
    groundLootHandleEvent(GROUND_LOOT_ACTIVATE);
    assert(actions == 2); // Native visibility is rechecked at activation.
    occluded.erase(2);
    groundLootHandleEvent(GROUND_LOOT_RIGHT);
    enabled = false;
    groundLootHandleEvent(GROUND_LOOT_ACTIVATE);
    assert(actions == 2);
    enabled = true;
    groundLootHandleEvent(GROUND_LOOT_RESET);
    groundLootHandleEvent(GROUND_LOOT_LEFT);
    assert(warpedId == 1);
    groundLootHandleEvent(GROUND_LOOT_LEFT);
    assert(warpedId == 12);
    groundLootReset();

    GroundLootInput oldInput, newInput;
    newInput.view = true;
    command = groundLootPoll(oldInput, newInput, true, false);
    assert(command.action == GROUND_LOOT_NEAREST_CORPSE);
    assert(groundLootPoll(oldInput, newInput, true, true).action == 0);
    newInput.activate = true;
    assert(groundLootPoll(oldInput, newInput, false, true).action == 0); // Child dialog.
    assert(groundLootPoll(oldInput, newInput, true, true).action == 0); // Held A on return.
    newInput.activate = false;
    groundLootPoll(oldInput, newInput, true, true);
    newInput.activate = true;
    assert(groundLootPoll(oldInput, newInput, true, true).action == GROUND_LOOT_ACTIVATE);
    newInput.cancel = true;
    assert(groundLootPoll(oldInput, newInput, true, true).action == GROUND_LOOT_CANCEL);

    add(13, OBJ_TYPE_CRITTER, 110, 130, true, 1); world.back().tile = 102;
    world.back().outline = OUTLINE_TYPE_4; // Restore the partial-loot colour on exit.
    add(14, OBJ_TYPE_CRITTER, 120, 130, true, 0); world.back().tile = 101; // Empty.
    add(15, OBJ_TYPE_CRITTER, 130, 130, false, 1); world.back().tile = 101; // Alive.
    add(16, OBJ_TYPE_CRITTER, 140, 130, true, 1); world.back().elevation = 1;
    add(17, OBJ_TYPE_CRITTER, 150, 130, true, 1); world.back().flags = OBJECT_HIDDEN;
    add(18, OBJ_TYPE_CRITTER, 160, 130, true, 1); world.back().tile = 101; occluded.insert(18);
    add(19, OBJ_TYPE_CRITTER, 170, 130, true, 1); world.back().tile = 102; // Distance tie -> ID13.
    settings.system.language = "russian";
    int beforeActions = actions;
    assert(groundLootViewAvailable());
    groundLootHandleEvent(GROUND_LOOT_NEAREST_CORPSE);
    assert(warpedId == 13 && groundLootHasFocus() && actions == beforeActions);
    assert(world[12].outline == OUTLINE_TYPE_ITEM);
    groundLootUpdate(); assert(groundLootHasFocus());
    groundLootHandleEvent(GROUND_LOOT_CANCEL);
    assert(!groundLootHasFocus() && world[12].outline == OUTLINE_TYPE_4 && mouseMode == GAME_MOUSE_MODE_MOVE);
    groundLootHandleEvent(GROUND_LOOT_NEAREST_CORPSE);
    groundLootHandleEvent(GROUND_LOOT_ACTIVATE);
    assert(lootedId == 13 && actions == beforeActions + 1 && !groundLootHasFocus());
    groundLootHandleEvent(GROUND_LOOT_ACTIVATE); assert(actions == beforeActions + 1);
    groundLootHandleEvent(GROUND_LOOT_NEAREST_CORPSE);
    cursorX++;
    groundLootUpdate(); assert(!groundLootHasFocus());
    groundLootHandleEvent(GROUND_LOOT_NEAREST_CORPSE);
    world[12].data.inventory.length = 0;
    groundLootUpdate(); assert(!groundLootHasFocus());
    groundLootHandleEvent(GROUND_LOOT_NEAREST_CORPSE);
    assert(warpedId == 19); // Emptied nearest corpse is skipped.
    currentMap++;
    groundLootUpdate(); assert(!groundLootHasFocus());
    currentMap--;
    groundLootHandleEvent(GROUND_LOOT_NEAREST_CORPSE);
    gCombatState = COMBAT_STATE_0x01;
    groundLootUpdate(); assert(!groundLootHasFocus() && !groundLootViewAvailable());
    groundLootHandleEvent(GROUND_LOOT_NEAREST_CORPSE); assert(!groundLootHasFocus());
    gCombatState = 0;
    mouseEnabled = false;
    groundLootHandleEvent(GROUND_LOOT_NEAREST_CORPSE); assert(!groundLootHasFocus());
    mouseEnabled = true;
    GameMode::enterGameMode(GameMode::kInventory);
    groundLootHandleEvent(GROUND_LOOT_NEAREST_CORPSE); assert(!groundLootHasFocus());
    GameMode::exitGameMode(GameMode::kInventory);
    groundLootHandleEvent(GROUND_LOOT_NEAREST_CORPSE);
    connected = false;
    groundLootUpdate(); assert(!groundLootHasFocus());
    connected = true;
    groundLootHandleEvent(GROUND_LOOT_NEAREST_CORPSE);
    groundLootHandleEvent(GROUND_LOOT_RESET); assert(!groundLootHasFocus()); // L1 takes over.
    puts("PASS: actual ground-loot module; direction/edges, filters, occlusion, one-pixel hit, native pickup/loot, map/UI guards, no duplicate activation.");
}
