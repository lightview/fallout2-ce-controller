#include "ground_loot_navigation.h"
#include "controller_ui.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <limits>

#include "actions.h"
#include "combat.h"
#include "display_monitor.h"
#include "game.h"
#include "game_mouse.h"
#include "gamepad.h"
#include "interface.h"
#include "item.h"
#include "map.h"
#include "mouse.h"
#include "object.h"
#include "proto.h"
#include "settings.h"
#include "svga.h"
#include "tile.h"

namespace fallout {

int groundLootChoose(const std::vector<GroundLootPoint>& points, int x, int y,
    int direction, int excludeId)
{
    int best = -1;
    int64_t bestScore = std::numeric_limits<int64_t>::max();
    for (size_t i = 0; i < points.size(); i++) {
        if (points[i].id == excludeId) continue;
        int64_t dx = points[i].x - x;
        int64_t dy = points[i].y - y;
        int64_t forward = direction == GROUND_LOOT_LEFT ? -dx
            : direction == GROUND_LOOT_RIGHT ? dx : direction == GROUND_LOOT_UP ? -dy : dy;
        int64_t across = direction == GROUND_LOOT_LEFT || direction == GROUND_LOOT_RIGHT ? dy : dx;
        if (forward <= 0) continue;
        int64_t score = forward * forward + 4 * across * across;
        if (score < bestScore) {
            bestScore = score;
            best = static_cast<int>(i);
        }
    }
    return best;
}

GroundLootCommand groundLootPoll(GroundLootInput& previous, const GroundLootInput& current,
    bool viewAvailable, bool focused)
{
    GroundLootCommand result = { previous.modifier != current.modifier, 0 };
    if (current.modifier) {
        if (current.up && !previous.up) result.action = GROUND_LOOT_UP;
        else if (current.down && !previous.down) result.action = GROUND_LOOT_DOWN;
        else if (current.left && !previous.left) result.action = GROUND_LOOT_LEFT;
        else if (current.right && !previous.right) result.action = GROUND_LOOT_RIGHT;
        else if (current.activate && !previous.activate) result.action = GROUND_LOOT_ACTIVATE;
    } else if (viewAvailable) {
        if (current.view && !previous.view) result.action = GROUND_LOOT_NEAREST_CORPSE;
        else if (focused && current.cancel && !previous.cancel) result.action = GROUND_LOOT_CANCEL;
        else if (focused && current.activate && !previous.activate) result.action = GROUND_LOOT_ACTIVATE;
    }
    previous = current;
    return result;
}

struct GroundLootEntry { Object* object; Rect rect; };
static int gSelectedId = -1;
static int gSelectedMap = -1;
static int gSelectedElevation = -1;
static bool gCorpseFocus = false;
static int gFocusOutline = 0;
static int gFocusX = -1;
static int gFocusY = -1;

bool groundLootViewAvailable()
{
    return GameMode::getCurrentGameMode() == 0 && !isInCombat()
        && gDude != nullptr && interfaceBarEnabled() && gameMouseIsEnabled();
}

bool groundLootHasFocus() { return gCorpseFocus; }

void groundLootReset()
{
    if (gCorpseFocus && gSelectedMap == mapGetCurrentMap() && gSelectedElevation == gElevation) {
        Object** objects = nullptr;
        int count = objectListCreate(-1, gElevation, OBJ_TYPE_CRITTER, &objects);
        for (int i = 0; i < count; i++) {
            if (objects[i]->id == gSelectedId
                && (objects[i]->outline & OUTLINE_TYPE_MASK) == OUTLINE_TYPE_ITEM) {
                objects[i]->outline = gFocusOutline;
                Rect rect;
                objectGetRect(objects[i], &rect);
                tileWindowRefreshRect(&rect, gElevation);
            }
        }
        if (count > 0) objectListFree(objects);
    }
    gCorpseFocus = false;
    gSelectedId = -1;
}

static bool groundLootEligible(Object* obj)
{
    if (obj == gDude || obj->tile < 0 || obj->elevation != gElevation
        || (obj->flags & (OBJECT_HIDDEN | OBJECT_NO_SAVE | OBJECT_NO_HIGHLIGHT)) != 0) return false;
    int type = FID_TYPE(obj->fid);
    if (type == OBJ_TYPE_CRITTER) {
        return (obj->data.critter.combat.results & DAM_DEAD) != 0 && obj->data.inventory.length > 0;
    }
    return type == OBJ_TYPE_ITEM
        && (_proto_action_can_pickup(obj->pid) || itemGetType(obj) == ITEM_TYPE_CONTAINER);
}

static std::vector<GroundLootEntry> groundLootEntries()
{
    std::vector<GroundLootEntry> entries;
    for (int type : { OBJ_TYPE_ITEM, OBJ_TYPE_CRITTER }) {
        Object** objects = nullptr;
        int count = objectListCreate(-1, gElevation, type, &objects);
        for (int i = 0; i < count; i++) {
            if (!groundLootEligible(objects[i])) continue;
            Rect rect;
            objectGetRect(objects[i], &rect);
            rect.left = std::max(1, rect.left);
            rect.top = std::max(1, rect.top);
            rect.right = std::min(screenGetWidth() - 2, rect.right);
            rect.bottom = std::min(screenGetHeight() - INTERFACE_BAR_HEIGHT - 1, rect.bottom);
            if (rect.left <= rect.right && rect.top <= rect.bottom) entries.push_back({ objects[i], rect });
        }
        if (count > 0) objectListFree(objects);
    }
    return entries;
}

// Search from the sprite centre outwards, including single-pixel items.
// Require the native picker to see this object, so walls/roofs/other sprites
// cannot be bypassed by the direct controller action.
static bool groundLootHitPoint(const GroundLootEntry& entry, int& x, int& y)
{
    const Rect& r = entry.rect;
    int cx = (r.left + r.right) / 2;
    int cy = (r.top + r.bottom) / 2;
    int checked = 0;
    auto test = [&](int px, int py) {
        if (px < r.left || px > r.right || py < r.top || py > r.bottom) return false;
        checked++;
        if (_obj_intersects_with(entry.object, px, py) != 0
            && gameMouseGetObjectAtPoint(px, py, -1, true, gElevation) == entry.object) {
            x = px;
            y = py;
            return true;
        }
        return false;
    };
    int radiusLimit = std::max(r.right - r.left, r.bottom - r.top);
    for (int radius = 0; radius <= radiusLimit && checked < 16384; radius++) {
        for (int dx = -radius; dx <= radius; dx++) {
            if (test(cx + dx, cy - radius) || (radius != 0 && test(cx + dx, cy + radius))) return true;
        }
        for (int dy = -radius + 1; dy < radius; dy++) {
            if (test(cx - radius, cy + dy) || test(cx + radius, cy + dy)) return true;
        }
    }
    return false;
}

void groundLootUpdate()
{
    if (!gCorpseFocus) return;
    if (isInCombat() || !gamepadIsConnected() || gSelectedMap != mapGetCurrentMap()
        || gSelectedElevation != gElevation) {
        groundLootReset();
        return;
    }
    if (!groundLootViewAvailable()) return;
    int x, y;
    mouseGetPosition(&x, &y);
    if (x != gFocusX || y != gFocusY || gameMouseGetMode() != GAME_MOUSE_MODE_ARROW) {
        groundLootReset();
        return;
    }
    bool valid = false;
    for (const auto& entry : groundLootEntries()) {
        if (entry.object->id == gSelectedId && groundLootHitPoint(entry, x, y)) valid = true;
    }
    if (!valid) groundLootReset();
}

bool groundLootHandleEvent(int event)
{
    if (event < GROUND_LOOT_RESET || event > GROUND_LOOT_CANCEL) return false;
    if (event == GROUND_LOOT_RESET || event == GROUND_LOOT_CANCEL
        || gDude == nullptr || !interfaceBarEnabled()) {
        groundLootReset();
        if (event == GROUND_LOOT_CANCEL) gameMouseSetMode(GAME_MOUSE_MODE_MOVE);
        return true;
    }
    if (event == GROUND_LOOT_NEAREST_CORPSE) {
        if (!groundLootViewAvailable()) return true;
        groundLootReset();
        auto corpses = groundLootEntries();
        corpses.erase(std::remove_if(corpses.begin(), corpses.end(), [](const GroundLootEntry& entry) {
            return FID_TYPE(entry.object->fid) != OBJ_TYPE_CRITTER;
        }), corpses.end());
        std::sort(corpses.begin(), corpses.end(), [](const GroundLootEntry& a, const GroundLootEntry& b) {
            int da = tileDistanceBetween(gDude->tile, a.object->tile);
            int db = tileDistanceBetween(gDude->tile, b.object->tile);
            return da == db ? a.object->id < b.object->id : da < db;
        });
        for (const auto& entry : corpses) {
            int x, y;
            if (!groundLootHitPoint(entry, x, y)) continue;
            gSelectedId = entry.object->id;
            gSelectedMap = mapGetCurrentMap();
            gSelectedElevation = gElevation;
            gCorpseFocus = true;
            gFocusOutline = entry.object->outline;
            gFocusX = x;
            gFocusY = y;
            entry.object->outline = OUTLINE_TYPE_ITEM;
            Rect rect;
            objectGetRect(entry.object, &rect);
            tileWindowRefreshRect(&rect, gElevation);
            gameMouseSetMode(GAME_MOUSE_MODE_ARROW);
            gamepadWarpCursor(x, y);
            char label[200];
            snprintf(label, sizeof(label), controllerUiRussian()
                ? "A: \xEE\xE1\xFB\xF1\xEA\xE0\xF2\xFC %s | B: \xE2\xFB\xF5\xEE\xE4"
                : "A: search %s | B: back", objectGetName(entry.object));
            displayMonitorAddMessage(label);
            return true;
        }
        char label[100];
        snprintf(label, sizeof(label), "%s", controllerUiRussian()
            ? "\xCD\xE5\xF2 \xE2\xE8\xE4\xE8\xEC\xFB\xF5 \xF2\xF0\xF3\xEF\xEE\xE2 \xF1 \xE2\xE5\xF9\xE0\xEC\xE8."
            : "No visible corpses with items.");
        displayMonitorAddMessage(label);
        return true;
    }
    auto entries = groundLootEntries();
    int current = -1;
    if (gSelectedMap == mapGetCurrentMap() && gSelectedElevation == gElevation) {
        for (size_t i = 0; i < entries.size(); i++) {
            if (entries[i].object->id == gSelectedId) current = static_cast<int>(i);
        }
    }
    if (event == GROUND_LOOT_ACTIVATE) {
        Object* target = nullptr;
        if (current != -1) {
            int x, y;
            if (groundLootHitPoint(entries[current], x, y)) {
                target = entries[current].object;
            }
        }
        // Consume focus before the native action opens a nested loot dialog.
        groundLootReset();
        if (target != nullptr) {
            if (FID_TYPE(target->fid) == OBJ_TYPE_ITEM) actionPickUp(gDude, target);
            else _action_loot_container(gDude, target);
        }
        return true;
    }
    int x, y;
    if (current != -1) {
        x = (entries[current].rect.left + entries[current].rect.right) / 2;
        y = (entries[current].rect.top + entries[current].rect.bottom) / 2;
    } else {
        if (tileToScreenXY(gDude->tile, &x, &y, gElevation) != 0) return true;
        x += 16;
        y += 8;
    }
    std::vector<GroundLootPoint> points;
    for (const auto& entry : entries) {
        points.push_back({ entry.object->id, (entry.rect.left + entry.rect.right) / 2,
            (entry.rect.top + entry.rect.bottom) / 2 });
    }
    while (!points.empty()) {
        int chosen = groundLootChoose(points, x, y, event, current == -1 ? -1 : gSelectedId);
        if (chosen == -1) break;
        int hitX, hitY;
        if (groundLootHitPoint(entries[chosen], hitX, hitY)) {
            gSelectedId = entries[chosen].object->id;
            gSelectedMap = mapGetCurrentMap();
            gSelectedElevation = gElevation;
            gameMouseSetMode(GAME_MOUSE_MODE_ARROW);
            gamepadWarpCursor(hitX, hitY);
            char label[200];
            snprintf(label, sizeof(label), "A: %s", objectGetName(entries[chosen].object));
            displayMonitorAddMessage(label);
            break;
        }
        points.erase(points.begin() + chosen);
        entries.erase(entries.begin() + chosen);
    }
    return true;
}

} // namespace fallout
