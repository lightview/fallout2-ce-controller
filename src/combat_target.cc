#include "combat_target.h"
#include "controller_ui.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <vector>

#include "color.h"
#include "combat.h"
#include "draw.h"
#include "game.h"
#include "game_mouse.h"
#include "gamepad.h"
#include "ground_loot_navigation.h"
#include "interface.h"
#include "map.h"
#include "mouse.h"
#include "object.h"
#include "settings.h"
#include "svga.h"
#include "text_font.h"
#include "tile.h"
#include "window_manager.h"

namespace fallout {

int combatTargetPoll(CombatTargetInput& previous, const CombatTargetInput& current,
    bool available, bool active)
{
    int event = 0;
    if (available) {
        if (current.cancel && !previous.cancel) event = COMBAT_TARGET_CANCEL;
        else if (current.view && !previous.view) event = COMBAT_TARGET_NEAREST;
        else if (active) {
            if (current.left && !previous.left) event = COMBAT_TARGET_PREVIOUS;
            else if (current.right && !previous.right) event = COMBAT_TARGET_NEXT;
            else if (current.attack && !previous.attack) event = COMBAT_TARGET_ATTACK;
        }
    }
    previous = current;
    return event;
}

namespace {
bool gActive = false;
bool gHudRussian = false;
bool gPendingNearest = false;
int gPendingMap = -1;
int gPendingLevel = -1;
int gSelectedId = -1;
int gMap = -1;
int gElevationAtSelection = -1;
int gPreviousMouseMode = GAME_MOUSE_MODE_MOVE;
int gPreviousOutline = 0;
int gCursorX = -1;
int gCursorY = -1;
int gHud = -1;
constexpr int kHudHeight = 38;
int gHudWidth = 0;
char gHudText[256] = "";

struct Entry { Object* object; int x; int y; int distance; };

bool sameMap()
{
    return gMap == mapGetCurrentMap() && gElevationAtSelection == gElevation;
}

// Never keep object pointers across input polls, animations or map loads.
Object* selectedObject()
{
    if (gSelectedId == -1 || !sameMap()) return nullptr;
    Object** objects = nullptr;
    int count = objectListCreate(-1, gElevation, OBJ_TYPE_CRITTER, &objects);
    Object* selected = nullptr;
    for (int i = 0; i < count; i++) {
        if (objects[i]->id == gSelectedId) selected = objects[i];
    }
    if (count > 0) objectListFree(objects);
    return selected;
}

void refreshOutline(Object* obj)
{
    Rect rect;
    objectGetRect(obj, &rect);
    tileWindowRefreshRect(&rect, obj->elevation);
}

void releaseSelection()
{
    Object* obj = selectedObject();
    if (obj != nullptr && (obj->outline & OUTLINE_TYPE_MASK) == OUTLINE_TYPE_SELECTED_TARGET) {
        obj->outline = (obj->data.critter.combat.results & DAM_DEAD) != 0 ? 0 : gPreviousOutline;
        refreshOutline(obj);
    }
    gSelectedId = -1;
}

bool eligible(Object* obj)
{
    return obj != nullptr && obj->tile >= 0 && obj->elevation == gElevation
        && (obj->flags & OBJECT_HIDDEN) == 0
        && (obj->data.critter.combat.results & (DAM_DEAD | DAM_KNOCKED_OUT)) == 0
        && combatIsPlayerTarget(obj)
        && !_combat_is_shot_blocked(gDude, gDude->tile, obj->tile, obj, nullptr);
}

// Choose an opaque on-screen sprite pixel using the same picker as a mouse
// attack. This excludes covered/hidden sprites without guessing hex centres.
bool hitPoint(Object* obj, int& x, int& y)
{
    Rect rect;
    objectGetRect(obj, &rect);
    rect.left = std::max(2, rect.left);
    rect.top = std::max(kHudHeight + 4, rect.top);
    rect.right = std::min(screenGetWidth() - 3, rect.right);
    rect.bottom = std::min(screenGetHeight() - INTERFACE_BAR_HEIGHT - 2, rect.bottom);
    if (rect.left > rect.right || rect.top > rect.bottom) return false;
    int cx = (rect.left + rect.right) / 2;
    int cy = (rect.top + rect.bottom) / 2;
    int checked = 0;
    auto test = [&](int px, int py) {
        if (px < rect.left || px > rect.right || py < rect.top || py > rect.bottom) return false;
        checked++;
        if (_obj_intersects_with(obj, px, py) != 0
            && gameMouseGetObjectAtPoint(px, py, -1, false, gElevation) == obj) {
            x = px;
            y = py;
            return true;
        }
        return false;
    };
    int limit = std::max(rect.right - rect.left, rect.bottom - rect.top);
    for (int r = 0; r <= limit && checked < 16384; r++) {
        for (int dx = -r; dx <= r; dx++) {
            if (test(cx + dx, cy - r) || (r != 0 && test(cx + dx, cy + r))) return true;
        }
        for (int dy = -r + 1; dy < r; dy++) {
            if (test(cx - r, cy + dy) || test(cx + r, cy + dy)) return true;
        }
    }
    return false;
}

std::vector<Entry> entries()
{
    std::vector<Entry> result;
    Object** objects = nullptr;
    int count = objectListCreate(-1, gElevation, OBJ_TYPE_CRITTER, &objects);
    int candidates = 0;
    for (int i = 0; i < count; i++) {
        int x, y;
        if (!eligible(objects[i])) continue;
        candidates++;
        if (hitPoint(objects[i], x, y)) {
            result.push_back({ objects[i], x, y, tileDistanceBetween(gDude->tile, objects[i]->tile) });
        }
    }
    if (count > 0) objectListFree(objects);
    fprintf(stderr, "TARGETS map=%d scanned=%d candidates=%d visible=%zu\n",
        mapGetCurrentMap(), count, candidates, result.size());
    std::sort(result.begin(), result.end(), [](const Entry& a, const Entry& b) {
        return a.distance == b.distance ? a.object->id < b.object->id : a.distance < b.distance;
    });
    return result;
}

void showHud(Object* target)
{
    char text[256];
    int accuracy;
    if (target == nullptr) {
        snprintf(text, sizeof(text), "%s", controllerUiRussian()
            ? "\xCD\xE5\xF2 \xE2\xE8\xE4\xE8\xEC\xFB\xF5 \xF6\xE5\xEB\xE5\xE9"
            : "No visible targets");
    } else if (_combat_to_hit(target, &accuracy)) {
        snprintf(text, sizeof(text), "%s  |  %d%%", objectGetName(target), accuracy);
    } else {
        snprintf(text, sizeof(text), "%s  |  --", objectGetName(target));
    }
    if (gHud != -1 && gHudRussian == controllerUiRussian() && strcmp(gHudText, text) == 0) return;
    gHudRussian = controllerUiRussian();
    if (gHud == -1) {
        gHudWidth = std::min(600, screenGetWidth() - 8);
        gHud = windowCreate((screenGetWidth() - gHudWidth) / 2, 2,
            gHudWidth, kHudHeight, 0, WINDOW_MOVE_ON_TOP);
        if (gHud == -1) return;
    }
    strcpy(gHudText, text);
    auto* buffer = windowGetBuffer(gHud);
    bufferFill(buffer, gHudWidth, kHudHeight, gHudWidth, _colorTable[1057]);
    bufferDrawRectShadowed(buffer, gHudWidth, 0, 0, gHudWidth - 1, kHudHeight - 1,
        _colorTable[15855], _colorTable[4228]);
    bufferDrawRect(buffer, gHudWidth, 3, 3, gHudWidth - 4, kHudHeight - 4, _colorTable[2114]);
    int previousFont = fontGetCurrent();
    fontSetCurrent(101);
    fontDrawText(buffer + 7 * gHudWidth + 8, text, gHudWidth - 16, gHudWidth, _colorTable[992]);
    fontDrawText(buffer + 21 * gHudWidth + 8,
        controllerUiRussian()
            ? "View: \xE1\xEB\xE8\xE6\xE0\xE9\xF8\xE0\xFF   </>: \xF6\xE5\xEB\xFC   A: \xE0\xF2\xE0\xEA\xE0   B: \xE2\xFB\xF5\xEE\xE4"
            : "View: closest   Left/Right: target   A: attack   B: back",
        gHudWidth - 16, gHudWidth, _colorTable[992]);
    fontSetCurrent(previousFont);
    windowRefresh(gHud);
}

void select(const Entry& entry)
{
    releaseSelection();
    gSelectedId = entry.object->id;
    gPreviousOutline = entry.object->outline;
    entry.object->outline = OUTLINE_TYPE_SELECTED_TARGET;
    refreshOutline(entry.object);
    gCursorX = entry.x;
    gCursorY = entry.y;
    gameMouseSetMode(GAME_MOUSE_MODE_CROSSHAIR);
    gamepadWarpCursor(gCursorX, gCursorY);
    showHud(entry.object);
}
} // namespace

bool combatTargetControlsAvailable()
{
    // Called-shot dialogs disable the world mouse but do not set a GameMode.
    int modalModes = GameMode::getCurrentGameMode() & ~(GameMode::kCombat | GameMode::kPlayerTurn);
    return modalModes == 0 && isInCombat() && gDude != nullptr
        && _combat_whose_turn() == gDude && (gCombatState & COMBAT_STATE_0x02) != 0
        && (gDude->data.critter.combat.results & (DAM_DEAD | DAM_KNOCKED_OUT | DAM_LOSE_TURN)) == 0
        && interfaceBarEnabled() && gameMouseIsEnabled();
}

bool combatTargetIsActive() { return gActive; }

bool combatTargetKeepOutline(Object* object, bool enabled)
{
    if (!gActive || !sameMap() || object == nullptr || object->id != gSelectedId
        || (object->data.critter.combat.results & DAM_DEAD) != 0) return false;
    object->outline = OUTLINE_TYPE_SELECTED_TARGET | (enabled ? 0 : OUTLINE_DISABLED);
    return true;
}

void combatTargetReset(bool restoreMouseMode)
{
    combatTargetClearRequest();
    bool wasActive = gActive;
    releaseSelection();
    if (gHud != -1) windowDestroy(gHud);
    gHud = -1;
    gHudText[0] = '\0';
    gActive = false;
    if (wasActive && restoreMouseMode && gameMouseIsEnabled()) gameMouseSetMode(gPreviousMouseMode);
}

void combatTargetUpdate()
{
    if (gPendingNearest && (gPendingMap != mapGetCurrentMap() || gPendingLevel != gElevation)) combatTargetClearRequest();
    if (gPendingNearest && combatTargetControlsAvailable()) {
        combatTargetClearRequest();
        combatTargetHandleEvent(COMBAT_TARGET_NEAREST);
    }
    if (!gActive) return;
    if (!sameMap() || !isInCombat() || !gamepadIsConnected()) {
        combatTargetReset(false);
        return;
    }
    if (!combatTargetControlsAvailable()) return;
    int x, y;
    mouseGetPosition(&x, &y);
    if (gameMouseGetMode() != GAME_MOUSE_MODE_CROSSHAIR
        || (gSelectedId != -1 && (x != gCursorX || y != gCursorY))) {
        // A mouse/trackpad/right stick immediately returns to manual aiming.
        combatTargetReset(false);
        return;
    }
    Object* target = selectedObject();
    int hitX, hitY;
    if (target != nullptr && eligible(target) && hitPoint(target, hitX, hitY)) {
        if ((target->outline & OUTLINE_TYPE_MASK) != OUTLINE_TYPE_SELECTED_TARGET) {
            gPreviousOutline = target->outline;
            target->outline = OUTLINE_TYPE_SELECTED_TARGET;
            refreshOutline(target);
        }
        if (hitX != gCursorX || hitY != gCursorY) {
            gCursorX = hitX;
            gCursorY = hitY;
            gamepadWarpCursor(hitX, hitY);
        }
    } else {
        releaseSelection();
        target = nullptr;
    }
    showHud(target);
}

void combatTargetRequestNearest()
{
    gPendingNearest = true;
    gPendingMap = mapGetCurrentMap();
    gPendingLevel = gElevation;
}

void combatTargetClearRequest() { gPendingNearest = false; }

bool combatTargetHandleEvent(int event)
{
    if (event >= GROUND_LOOT_RESET && event <= GROUND_LOOT_CANCEL) {
        combatTargetReset(true);
        return false;
    }
    if (event < COMBAT_TARGET_NEAREST || event > COMBAT_TARGET_CANCEL) return false;
    if (event == COMBAT_TARGET_CANCEL) {
        if (!combatTargetControlsAvailable()) return true;
        combatTargetReset(false);
        gameMouseSetMode(GAME_MOUSE_MODE_MOVE);
        combatRequestEnd();
        return true;
    }
    if (!combatTargetControlsAvailable()) return true;
    if (event == COMBAT_TARGET_ATTACK) {
        if (!gActive || !sameMap()) return true;
        Object* target = selectedObject();
        int x, y;
        if (eligible(target) && hitPoint(target, x, y)) {
            // Preserve all native AP/ammo/range/aimed-shot checks and scripts.
            _combat_attack_this(target);
        }
        return true;
    }
    if (!gActive) {
        if (event != COMBAT_TARGET_NEAREST) return true;
        gPreviousMouseMode = gameMouseGetMode();
        gMap = mapGetCurrentMap();
        gElevationAtSelection = gElevation;
        gActive = true;
        gameMouseSetMode(GAME_MOUSE_MODE_CROSSHAIR);
    }
    auto targets = entries();
    if (targets.empty()) {
        releaseSelection();
        showHud(nullptr);
        return true;
    }
    int index = -1;
    for (size_t i = 0; i < targets.size(); i++) {
        if (targets[i].object->id == gSelectedId) index = static_cast<int>(i);
    }
    int count = static_cast<int>(targets.size());
    if (event == COMBAT_TARGET_NEAREST || index == -1) index = 0;
    else index = (index + (event == COMBAT_TARGET_NEXT ? 1 : count - 1)) % count;
    select(targets[index]);
    return true;
}

} // namespace fallout
