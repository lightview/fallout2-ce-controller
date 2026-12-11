// Link combat_target.cc and draw.cc. combat-opponent.inc is extracted from
// combat.cc by combat_target_test.py, so hostility uses the real engine code.
#include "combat_target.h"
#include "combat.h"
#include "critter.h"
#include "game.h"
#include "game_mouse.h"
#include "ground_loot_navigation.h"
#include "object.h"
#include "settings.h"
#include "stat.h"
#include "text_font.h"

#include <cassert>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>
#include <vector>

namespace fallout {
static Object dude;
Object* gDude = &dude;
unsigned int gCombatState = COMBAT_STATE_0x01 | COMBAT_STATE_0x02;
int gElevation = 0;
int GameMode::currentGameMode = GameMode::kCombat | GameMode::kPlayerTurn;
void GameMode::enterGameMode(int value) { currentGameMode |= value; }
void GameMode::exitGameMode(int value) { currentGameMode &= ~value; }
static Object* whoseTurn = gDude;
static std::vector<Object> world;
static std::map<int, Rect> rects;
static std::set<int> blocked, covered, party;
static int currentMap = 1, mode = GAME_MOUSE_MODE_MOVE;
static int cursorX = 30, cursorY = 50, width = 640, height = 480;
static bool mouseEnabled = true, barEnabled = true, connected = true, canShoot = true;
static int attackedId = -1, attacks = 0, huds = 0, textCalls = 0, currentFont = 0;
static int endRequests = 0;
static std::vector<unsigned char> hud;
unsigned char _colorTable[32768];
Settings settings;

Object* _combat_whose_turn() { return whoseTurn; }
bool objectIsPartyMember(Object* obj) { return party.count(obj->id) != 0; }
#include "combat-opponent.inc"
bool critterIsDead(Object* obj) { return (obj->data.critter.combat.results & DAM_DEAD) != 0; }
int objectGetDistanceBetween(Object* a, Object* b) { return a->tile > b->tile ? a->tile - b->tile : b->tile - a->tile; }
int critterGetStat(Object*, int) { return 10; }
int objectDisableOutline(Object* obj, Rect*) { obj->outline |= OUTLINE_DISABLED; return 0; }
int objectEnableOutline(Object* obj, Rect*) { obj->outline &= ~OUTLINE_DISABLED; return 0; }
int objectClearOutline(Object* obj, Rect*) { obj->outline = 0; return 0; }
int objectSetOutline(Object* obj, int type, Rect*) { obj->outline = type; return 0; }
#include "combat-outline.inc"
bool _combat_is_shot_blocked(Object*, int, int, Object* target, int*) { return blocked.count(target->id) != 0; }
bool _combat_to_hit(Object*, int* accuracy) { *accuracy = 73; return canShoot; }
void _combat_attack_this(Object* target) { attackedId = target->id; attacks++; }
void combatRequestEnd() { endRequests++; }
bool gameMouseIsEnabled() { return mouseEnabled; }
bool interfaceBarEnabled() { return barEnabled; }
bool gamepadIsConnected() { return connected; }
int mapGetCurrentMap() { return currentMap; }
int screenGetWidth() { return width; }
int screenGetHeight() { return height; }
int gameMouseGetMode() { return mode; }
void gameMouseSetMode(int value) {
    mode = value;
    // The native crosshair refresh formerly overwrote cyan with red.
    for (auto& obj : world) {
        _combat_update_critter_outline_for_los(&obj, true);
    }
}
void mouseGetPosition(int* x, int* y) { *x = cursorX; *y = cursorY; }
void gamepadWarpCursor(int x, int y) { cursorX = x; cursorY = y; }
int tileDistanceBetween(int a, int b) { return a > b ? a - b : b - a; }
int objectListCreate(int, int, int, Object*** out) {
    static std::vector<Object*> objects;
    objects.clear();
    for (auto& obj : world) objects.push_back(&obj);
    *out = objects.data();
    return static_cast<int>(objects.size());
}
void objectListFree(Object**) { }
void objectGetRect(Object* obj, Rect* out) { *out = rects.at(obj->id); }
void tileWindowRefreshRect(Rect*, int) { }
int _obj_intersects_with(Object* obj, int x, int y) {
    const Rect& r = rects.at(obj->id);
    return x == r.left && y == r.bottom; // Single visible pixel.
}
Object* gameMouseGetObjectAtPoint(int x, int y, int type, bool, int) {
    assert(type == -1); // Roof/scenery occlusion is required.
    for (auto& obj : world) if (!covered.count(obj.id) && _obj_intersects_with(&obj, x, y)) return &obj;
    return nullptr;
}
char* objectGetName(Object*) { static char name[] = "A deliberately long enemy name for HUD clipping checks"; return name; }
int windowCreate(int x, int y, int w, int h, int, int) {
    assert(huds == 0 && x >= 0 && y >= 0 && x + w <= width && y + h <= height);
    huds++;
    hud.assign(w * h + 16, 0xcc);
    return 100;
}
void windowDestroy(int window) { assert(window == 100 && huds == 1); huds--; }
unsigned char* windowGetBuffer(int) { return hud.data(); }
void windowRefresh(int) {
    for (size_t i = hud.size() - 16; i < hud.size(); i++) assert(hud[i] == 0xcc);
}
int fontGetCurrent() { return currentFont; }
void fontSetCurrent(int font) { currentFont = font; }
static void drawText(unsigned char* buffer, const char* text, int length, int pitch, int) {
    assert(currentFont == 101 && length > 0 && length < pitch);
    assert(buffer >= hud.data() && buffer + 10 * pitch + length < hud.data() + hud.size() - 16);
    textCalls++;
    if (settings.system.language == "russian") assert(strstr(text, "nearest") == nullptr);
}
FontManagerDrawTextProc* fontDrawText = drawText;

static Object& add(int id, int tile) {
    Object obj = {};
    obj.id = id;
    obj.pid = (OBJ_TYPE_CRITTER << 24) | id;
    obj.fid = OBJ_TYPE_CRITTER << 24;
    obj.tile = tile;
    obj.data.critter.combat.team = 1;
    obj.outline = OUTLINE_TYPE_HOSTILE;
    world.push_back(obj);
    rects[id] = { 80 + id * 10, 80, 84 + id * 10, 84 };
    return world.back();
}

static int selected() {
    int result = -1;
    for (auto& obj : world) if (obj.outline == OUTLINE_TYPE_SELECTED_TARGET) {
        assert(result == -1);
        result = obj.id;
    }
    return result;
}
} // namespace fallout

int main()
{
    using namespace fallout;
    CombatTargetInput previous, input;
    input.view = true;
    assert(combatTargetPoll(previous, input, true, false) == COMBAT_TARGET_NEAREST);
    assert(combatTargetPoll(previous, input, true, true) == 0); // Held View.
    input.view = false;
    input.right = true;
    assert(combatTargetPoll(previous, input, true, true) == COMBAT_TARGET_NEXT);
    assert(combatTargetPoll(previous, input, true, true) == 0);
    input.right = false;
    input.attack = true;
    assert(combatTargetPoll(previous, input, false, true) == 0); // Native called-shot child.
    assert(combatTargetPoll(previous, input, true, true) == 0); // Held A on return.
    input.attack = false;
    input.cancel = true;
    assert(combatTargetPoll(previous, input, false, true) == 0);
    assert(combatTargetPoll(previous, input, true, true) == 0); // Held B on return.
    input = {};
    combatTargetPoll(previous, input, true, true);
    input.attack = true;
    assert(combatTargetPoll(previous, input, true, true) == COMBAT_TARGET_ATTACK);
    assert(combatTargetPoll(previous, input, true, true) == 0);

    dude.tile = 100;
    world.reserve(24);
    add(1, 110);
    add(2, 120);
    add(3, 130);
    add(4, 300); // Visible distant target that has not yet joined the turn queue.
    add(5, 102).data.critter.combat.team = 0; // Ally.
    add(6, 103); party.insert(6); // Companion, even if its team is wrong.
    add(7, 104).data.critter.combat.results = DAM_DEAD;
    add(8, 105).flags = OBJECT_HIDDEN;
    add(9, 106); blocked.insert(9); // Behind a wall.
    add(10, 107); covered.insert(10); // Sprite behind scenery/roof.
    add(11, 108).elevation = 1;
    add(12, 109).data.critter.combat.results = DAM_KNOCKED_OUT;
    add(13, 101); rects[13].left = 900; rects[13].right = 910;
    assert(combatIsPlayerTarget(&world[3]));
    assert(!combatIsPlayerTarget(&world[4]));
    assert(!combatIsPlayerTarget(&world[5]));
    assert(combatTargetControlsAvailable());
    assert(!combatTargetHandleEvent(42));
    combatTargetHandleEvent(COMBAT_TARGET_NEAREST);
    assert(selected() == 1 && mode == GAME_MOUSE_MODE_CROSSHAIR && huds == 1 && attacks == 0);
    combatTargetUpdate();
    combatTargetHandleEvent(COMBAT_TARGET_NEXT); assert(selected() == 2);
    combatTargetHandleEvent(COMBAT_TARGET_NEXT); assert(selected() == 3);
    combatTargetHandleEvent(COMBAT_TARGET_NEXT); assert(selected() == 4); // No range/turn-roster limit.
    combatTargetHandleEvent(COMBAT_TARGET_NEXT); assert(selected() == 1);
    combatTargetHandleEvent(COMBAT_TARGET_PREVIOUS); assert(selected() == 4);
    combatTargetHandleEvent(COMBAT_TARGET_PREVIOUS); assert(selected() == 3);
    assert(combatTargetKeepOutline(&world[2], true) && selected() == 3);
    assert(!combatTargetKeepOutline(&world[1], true));
    world[2].outline = OUTLINE_TYPE_HOSTILE;
    _combat_update_critter_outline_for_los(&world[2], true);
    assert(selected() == 3); // Actual engine refresh preserves selected cyan.
    assert(attacks == 0); // Selection spends nothing and cannot fire.
    combatTargetHandleEvent(COMBAT_TARGET_ATTACK); assert(attacks == 1 && attackedId == 3);
    canShoot = false;
    combatTargetUpdate();
    combatTargetHandleEvent(COMBAT_TARGET_ATTACK);
    assert(attacks == 2); // Native attack handles no ammo/AP/range; selection never bypasses it.
    canShoot = true;
    mouseEnabled = false;
    assert(!combatTargetControlsAvailable());
    combatTargetHandleEvent(COMBAT_TARGET_ATTACK); assert(attacks == 2);
    mouseEnabled = true;
    GameMode::enterGameMode(GameMode::kInventory);
    combatTargetHandleEvent(COMBAT_TARGET_ATTACK); assert(attacks == 2);
    GameMode::exitGameMode(GameMode::kInventory);
    whoseTurn = &world[0];
    combatTargetHandleEvent(COMBAT_TARGET_ATTACK); assert(attacks == 2);
    whoseTurn = gDude;
    world[2].data.critter.combat.results = DAM_DEAD;
    combatTargetHandleEvent(COMBAT_TARGET_ATTACK); assert(attacks == 2);
    combatTargetUpdate(); assert(selected() == -1 && world[2].outline == 0);
    combatTargetHandleEvent(COMBAT_TARGET_ATTACK); assert(attacks == 2); // No automatic replacement attack.
    combatTargetHandleEvent(COMBAT_TARGET_NEXT); assert(selected() == 1);
    cursorX++;
    combatTargetUpdate(); assert(!combatTargetIsActive() && huds == 0 && selected() == -1);
    assert(mode == GAME_MOUSE_MODE_CROSSHAIR); // Manual aiming stays available.
    mode = GAME_MOUSE_MODE_ARROW;
    combatTargetHandleEvent(COMBAT_TARGET_NEAREST);
    combatTargetHandleEvent(COMBAT_TARGET_CANCEL);
    assert(!combatTargetIsActive() && mode == GAME_MOUSE_MODE_MOVE && huds == 0 && endRequests == 1);
    combatTargetHandleEvent(COMBAT_TARGET_NEAREST);
    combatTargetHandleEvent(GROUND_LOOT_RESET);
    assert(!combatTargetIsActive() && huds == 0);
    combatTargetHandleEvent(COMBAT_TARGET_NEAREST);
    currentMap++;
    combatTargetUpdate(); assert(!combatTargetIsActive() && huds == 0);
    currentMap--;
    world[0].outline = OUTLINE_TYPE_HOSTILE;
    combatTargetHandleEvent(COMBAT_TARGET_NEAREST);
    connected = false;
    combatTargetUpdate(); assert(!combatTargetIsActive() && huds == 0);
    connected = true;
    width = 1280; height = 800;
    settings.system.language = "russian";
    combatTargetHandleEvent(COMBAT_TARGET_NEAREST);
    combatTargetReset(false); assert(huds == 0 && currentFont == 0 && textCalls > 0);
    combatTargetRequestNearest();
    combatTargetUpdate(); assert(combatTargetIsActive() && selected() == 13); // Newly visible at 1280px.
    combatTargetReset(false);
    combatTargetRequestNearest(); currentMap++;
    combatTargetUpdate(); assert(!combatTargetIsActive()); // Pending aim cannot leak to another map.
    currentMap--;
    gCombatState = 0;
    combatTargetHandleEvent(COMBAT_TARGET_NEAREST);
    assert(!combatTargetIsActive());
    puts("combat target: controls, native attacks, eligibility, lifecycle and HUD bounds OK");
}
