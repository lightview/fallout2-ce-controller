"""Extract the actual active-item mouse branch to test tool cursor/AP behaviour.

Usage: python tests/skill_tool_click_test.py src/game_mouse.cc /tmp/skill-tool-click.cc
Link the generated source with skill_target.cc and section GC.
"""
from pathlib import Path
import sys

source = Path(sys.argv[1]).read_text()
start = source.index('void gameMouseUseActiveItemOn(Object* object)\n{')
end = source.index('{', start) + 1
depth = 1
while depth:
    if source[end] == '{': depth += 1
    elif source[end] == '}': depth -= 1
    end += 1
branch = source[start:end]
prelude = r'''
#include "skill_target.h"
#include "animation.h"
#include "combat.h"
#include "game_mouse.h"
#include "interface.h"
#include "item.h"
#include <cassert>
#include <cstdio>
namespace fallout {
static Object dude, target, tool;
Object* gDude = &dude;
unsigned int gCombatState = 0;
int _combat_free_move = 0;
static int gGameMouseMode = GAME_MOUSE_MODE_USE_CROSSHAIR;
static int attempts = 0;
static bool connected = true;
static bool busy = false;
static Object* active = &tool;
int gElevation = 0;
int mapGetCurrentMap() { return 1; }
bool gamepadIsConnected() { return connected; }
int animationIsBusy(Object*) { return busy; }
Object* gameMouseGetObjectUnderCursor(int, bool, int) { return &target; }
int interfaceGetActiveItem(Object** out) { *out = active; return 0; }
int interfaceGetCurrentHand() { return 0; }
int itemGetActionPointCost(Object*, int, bool) { return 3; }
int _action_use_an_item_on_object(Object*, Object*, Object*) { attempts++; return 0; }
void interfaceRenderActionPoints(int, int) { }
int gameMouseSetCursor(int) { return 0; }
void gameMouseSetMode(int mode) { gGameMouseMode = mode; }
'''
ending = r'''
static void click() { gameMouseUseActiveItemOn(&target); }
}
int main() {
    using namespace fallout;
    tool.pid = 308;
    click(); assert(attempts == 1 && gGameMouseMode == GAME_MOUSE_MODE_USE_CROSSHAIR);
    click(); assert(attempts == 2); // One explicit click, one native use-on.
    busy = true; click(); assert(attempts == 2 && gGameMouseMode == GAME_MOUSE_MODE_USE_CROSSHAIR);
    busy = false;
    tool.pid = 84;
    click(); assert(attempts == 3 && gGameMouseMode == GAME_MOUSE_MODE_USE_CROSSHAIR);
    tool.pid = PROTO_ID_STIMPACK;
    click(); assert(attempts == 4 && gGameMouseMode == GAME_MOUSE_MODE_MOVE);
    tool.pid = 308; connected = false; gGameMouseMode = GAME_MOUSE_MODE_USE_CROSSHAIR;
    click(); assert(attempts == 5 && gGameMouseMode == GAME_MOUSE_MODE_MOVE);
    connected = true; active = nullptr; gGameMouseMode = GAME_MOUSE_MODE_USE_CROSSHAIR;
    click(); assert(attempts == 5 && gGameMouseMode == GAME_MOUSE_MODE_MOVE);
    active = &tool; gCombatState = COMBAT_STATE_0x01; dude.data.critter.combat.ap = 10;
    gGameMouseMode = GAME_MOUSE_MODE_USE_CROSSHAIR;
    click(); assert(attempts == 6 && dude.data.critter.combat.ap == 7 && gGameMouseMode == GAME_MOUSE_MODE_MOVE);
    dude.data.critter.combat.ap = 2; gGameMouseMode = GAME_MOUSE_MODE_USE_CROSSHAIR;
    click(); assert(attempts == 6 && dude.data.critter.combat.ap == 2 && gGameMouseMode == GAME_MOUSE_MODE_MOVE);
    puts("native tool click: explicit retries, drug/null/PC guards and combat AP preserved");
}
'''
Path(sys.argv[2]).write_text(prelude + branch + ending)
