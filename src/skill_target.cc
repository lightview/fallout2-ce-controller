#include "skill_target.h"
#include "controller_ui.h"

#include <algorithm>
#include <cstdio>
#include <vector>

#include "actions.h"
#include "animation.h"
#include "combat.h"
#include "combat_target.h"
#include "display_monitor.h"
#include "game.h"
#include "game_mouse.h"
#include "gamepad.h"
#include "ground_loot_navigation.h"
#include "interface.h"
#include "item.h"
#include "map.h"
#include "mouse.h"
#include "object.h"
#include "proto.h"
#include "settings.h"
#include "skill.h"
#include "svga.h"
#include "tile.h"

namespace fallout {
int skillTargetPoll(SkillTargetInput& previous, const SkillTargetInput& current, bool available, bool cycle)
{
    int event = 0;
    if (available) {
        if (current.cancel && !previous.cancel) event = SKILL_TARGET_CANCEL;
        else if (cycle && current.left && !previous.left) event = SKILL_TARGET_PREVIOUS;
        else if (cycle && current.right && !previous.right) event = SKILL_TARGET_NEXT;
    }
    previous = current;
    return event;
}

namespace {
int gActiveSkill = -1;
int gMode = -1;
int gRememberedId = -1;
int gRememberedSkill = -1;
int gRememberedItemId = -1;
int gMap = -1;
int gLevel = -1;
bool gHandActive = false;
int gHandId = -1;
int gHandSlot = -1;
int gHandMap = -1;
int gHandLevel = -1;

int toolSkill(int pid)
{
    switch (pid) {
    case 77: case 84: case 410: case 411: return SKILL_LOCKPICK;
    case 75: case 308: return SKILL_REPAIR;
    case PROTO_ID_FIRST_AID_KIT: case PROTO_ID_FIELD_MEDIC_FIRST_AID_KIT: return SKILL_FIRST_AID;
    case PROTO_ID_DOCTORS_BAG: case PROTO_ID_PARAMEDICS_BAG: return SKILL_DOCTOR;
    default: return -1;
    }
}

bool sameHand()
{
    Object* item = nullptr;
    return gHandActive && gHandMap == mapGetCurrentMap() && gHandLevel == gElevation
        && interfaceGetCurrentHand() == gHandSlot && interfaceGetActiveItem(&item) != -1
        && item != nullptr && item->id == gHandId;
}

int skillForMode(int mode)
{
    switch (mode) {
    case GAME_MOUSE_MODE_USE_FIRST_AID: return SKILL_FIRST_AID;
    case GAME_MOUSE_MODE_USE_DOCTOR: return SKILL_DOCTOR;
    case GAME_MOUSE_MODE_USE_LOCKPICK: return SKILL_LOCKPICK;
    case GAME_MOUSE_MODE_USE_STEAL: return SKILL_STEAL;
    case GAME_MOUSE_MODE_USE_TRAPS: return SKILL_TRAPS;
    case GAME_MOUSE_MODE_USE_SCIENCE: return SKILL_SCIENCE;
    case GAME_MOUSE_MODE_USE_REPAIR: return SKILL_REPAIR;
    default: return -1;
    }
}

bool sameMap() { return gMap == mapGetCurrentMap() && gLevel == gElevation; }
bool worldReady()
{
    return GameMode::getCurrentGameMode() == 0 && !isInCombat()
        && gDude != nullptr && interfaceBarEnabled() && gameMouseIsEnabled();
}

bool navigable(int skill)
{
    return skill == SKILL_FIRST_AID || skill == SKILL_DOCTOR
        || skill == SKILL_LOCKPICK || skill == SKILL_STEAL;
}

bool eligible(Object* obj, int skill)
{
    if (obj == nullptr || obj->tile < 0 || obj->elevation != gElevation
        || (obj->flags & OBJECT_HIDDEN) != 0) return false;
    int type = FID_TYPE(obj->fid);
    if (skill == SKILL_FIRST_AID || skill == SKILL_DOCTOR || skill == SKILL_STEAL) {
        return type == OBJ_TYPE_CRITTER && (obj->data.critter.combat.results & DAM_DEAD) == 0
            && (skill != SKILL_STEAL || obj != gDude);
    }
    if (skill == SKILL_LOCKPICK) {
        // Do not reveal whether a lock is locked, jammed or scripted.
        if (type == OBJ_TYPE_ITEM) return itemGetType(obj) == ITEM_TYPE_CONTAINER;
        Proto* proto;
        return type == OBJ_TYPE_SCENERY && protoGetProto(obj->pid, &proto) != -1
            && proto->scenery.type == SCENERY_TYPE_DOOR;
    }
    // Manual science/repair/traps: no enumeration of hidden usable objects.
    return type == OBJ_TYPE_ITEM || type == OBJ_TYPE_SCENERY || type == OBJ_TYPE_CRITTER;
}

bool hitPoint(Object* obj, int& x, int& y)
{
    Rect r;
    objectGetRect(obj, &r);
    r.left = std::max(2, r.left); r.top = std::max(2, r.top);
    r.right = std::min(screenGetWidth() - 3, r.right);
    r.bottom = std::min(screenGetHeight() - INTERFACE_BAR_HEIGHT - 2, r.bottom);
    if (r.left > r.right || r.top > r.bottom) return false;
    int cx = (r.left + r.right) / 2, cy = (r.top + r.bottom) / 2, checked = 0;
    auto test = [&](int px, int py) {
        if (px < r.left || px > r.right || py < r.top || py > r.bottom) return false;
        checked++;
        if (_obj_intersects_with(obj, px, py) != 0
            && gameMouseGetObjectAtPoint(px, py, -1, true, gElevation) == obj) {
            x = px; y = py; return true;
        }
        return false;
    };
    int limit = std::max(r.right - r.left, r.bottom - r.top);
    for (int radius = 0; radius <= limit && checked < 16384; radius++) {
        for (int dx = -radius; dx <= radius; dx++) {
            if (test(cx + dx, cy - radius) || (radius && test(cx + dx, cy + radius))) return true;
        }
        for (int dy = -radius + 1; dy < radius; dy++) {
            if (test(cx - radius, cy + dy) || test(cx + radius, cy + dy)) return true;
        }
    }
    return false;
}

struct Entry { Object* object; int x; int y; int distance; };
std::vector<Entry> entries(int skill)
{
    std::vector<Entry> result;
    if (!navigable(skill)) return result;
    for (int type : { OBJ_TYPE_CRITTER, OBJ_TYPE_ITEM, OBJ_TYPE_SCENERY }) {
        Object** objects = nullptr;
        int count = objectListCreate(-1, gElevation, type, &objects);
        for (int i = 0; i < count; i++) {
            int x, y;
            if (eligible(objects[i], skill) && hitPoint(objects[i], x, y)) {
                result.push_back({ objects[i], x, y, tileDistanceBetween(gDude->tile, objects[i]->tile) });
            }
        }
        if (count > 0) objectListFree(objects);
    }
    std::sort(result.begin(), result.end(), [](const Entry& a, const Entry& b) {
        return a.distance == b.distance ? a.object->id < b.object->id : a.distance < b.distance;
    });
    return result;
}

void select(const Entry& entry)
{
    skillTargetRememberUse(entry.object, gActiveSkill);
    if (gHandActive) gRememberedItemId = gHandId;
    gamepadWarpCursor(entry.x, entry.y);
    char label[240];
    snprintf(label, sizeof(label), controllerUiRussian()
        ? "A: %s | </>: \xF6\xE5\xEB\xFC | \xE2\xED\xE8\xE7: \xED\xE0\xE2\xFB\xEA\xE8 | B: \xE2\xFB\xF5\xEE\xE4"
        : "A: %s | </>: target | Down: skills | B: back", objectGetName(entry.object));
    displayMonitorAddMessage(label);
}
} // namespace

bool skillTargetControlsAvailable()
{
    if (!worldReady()) return false;
    if (gameMouseGetMode() == GAME_MOUSE_MODE_USE_CROSSHAIR) {
        Object* item = nullptr;
        return sameHand() || (interfaceGetActiveItem(&item) != -1 && skillTargetRepeatTool(item));
    }
    return gActiveSkill != -1 && gameMouseGetMode() == gMode;
}
bool skillTargetCanCycle() { return gameMouseGetMode() == gMode && navigable(gActiveSkill); }

void skillTargetRememberUse(Object* target, int skill)
{
    if (target == nullptr) return;
    gRememberedId = target->id;
    gRememberedSkill = skill;
    gRememberedItemId = -1;
    gMap = mapGetCurrentMap();
    gLevel = gElevation;
}

void skillTargetRememberItemUse(Object* target, Object* item)
{
    if (item == nullptr || target == nullptr) return;
    skillTargetRememberUse(target, toolSkill(item->pid));
    gRememberedItemId = item->id;
}

void skillTargetBegin(int mouseMode, int originalX, int originalY)
{
    int skill = skillForMode(mouseMode);
    if (skill == -1 || !worldReady()) return;
    gHandActive = false;
    gActiveSkill = skill;
    gMode = mouseMode;
    bool repeat = skill == SKILL_LOCKPICK || skill == SKILL_STEAL
        || skill == SKILL_SCIENCE || skill == SKILL_REPAIR;
    if (repeat && sameMap() && gRememberedSkill == skill && gRememberedItemId == -1) {
        Object* pointed = gameMouseGetObjectAtPoint(originalX, originalY, -1, true, gElevation);
        if (eligible(pointed, skill) && pointed->id == gRememberedId) {
            // One explicit menu selection -> one native attempt, never a loop.
            if (animationIsBusy(gDude)) return;
            if (actionUseSkill(gDude, pointed, skill) != -1) {
                gameMouseSetCursor(MOUSE_CURSOR_NONE);
                gameMouseSetMode(GAME_MOUSE_MODE_MOVE);
                gActiveSkill = -1;
            }
            return;
        }
    }
    if (!navigable(skill)) return;
    auto targets = entries(skill);
    if (targets.empty()) return;
    auto chosen = targets.begin();
    if (skill == SKILL_FIRST_AID || skill == SKILL_DOCTOR) {
        auto self = std::find_if(targets.begin(), targets.end(), [](const Entry& e) { return e.object == gDude; });
        if (self != targets.end()) chosen = self;
    }
    select(*chosen);
}

void skillTargetUseHand(int originalX, int originalY)
{
    int modalModes = GameMode::getCurrentGameMode() & ~(GameMode::kCombat | GameMode::kPlayerTurn);
    if (modalModes != 0 || gDude == nullptr || !interfaceBarEnabled() || !gameMouseIsEnabled()
        || animationIsBusy(gDude) || (isInCombat() && !combatTargetControlsAvailable())) return;
    Object* item = nullptr;
    if (interfaceGetActiveItem(&item) == -1) return;
    bool weapon = item == nullptr || itemGetType(item) == ITEM_TYPE_WEAPON;
    groundLootReset();
    if (weapon) {
        skillTargetReset();
        // Activating a weapon means aiming even if its last UI action was reload.
        int left, right;
        if (interfaceGetItemActions(&left, &right) != -1) {
            int& action = interfaceGetCurrentHand() == 0 ? left : right;
            if (action == INTERFACE_ITEM_ACTION_RELOAD) {
                action = INTERFACE_ITEM_ACTION_PRIMARY;
                interfaceUpdateItems(false, left, right);
            }
        }
        combatTargetUpdate();
        if (isInCombat() && combatTargetIsActive()) {
            combatTargetHandleEvent(COMBAT_TARGET_ATTACK);
            return;
        }
        combatTargetRequestNearest();
        _intface_use_item(); // Starts combat synchronously, or enables aiming in combat.
        if (combatTargetControlsAvailable() && !combatTargetIsActive()) combatTargetHandleEvent(COMBAT_TARGET_NEAREST);
        combatTargetClearRequest();
        return;
    }
    int id = item->id;
    int affinity = toolSkill(item->pid);
    bool repeatTool = skillTargetRepeatTool(item);
    combatTargetReset(false);
    _intface_use_item();
    if (gameMouseGetMode() != GAME_MOUSE_MODE_USE_CROSSHAIR) return;
    // Resolve the hand afresh: a native item action may consume/change it.
    item = nullptr;
    if (interfaceGetActiveItem(&item) == -1 || item == nullptr || item->id != id) return;
    gHandActive = true;
    gHandId = id;
    gHandSlot = interfaceGetCurrentHand();
    gHandMap = mapGetCurrentMap();
    gHandLevel = gElevation;
    gActiveSkill = affinity;
    gMode = GAME_MOUSE_MODE_USE_CROSSHAIR;
    if (repeatTool && sameMap() && gRememberedItemId == id) {
        Object* pointed = gameMouseGetObjectAtPoint(originalX, originalY, -1, true, gElevation);
        if (pointed != nullptr && pointed->id == gRememberedId && eligible(pointed, affinity)) {
            gameMouseUseActiveItemOn(pointed);
            return;
        }
    }
    auto targets = entries(affinity);
    if (targets.empty()) return; // Repair/science-like tools retain manual selection.
    auto chosen = targets.begin();
    if (affinity == SKILL_FIRST_AID || affinity == SKILL_DOCTOR) {
        auto self = std::find_if(targets.begin(), targets.end(), [](const Entry& e) { return e.object == gDude; });
        if (self != targets.end()) chosen = self;
    }
    select(*chosen);
}

bool skillTargetRepeatTool(Object* item)
{
    if (item == nullptr || !gamepadIsConnected() || isInCombat()) return false;
    // Stock Fallout 2 tool PIDs; preserve their native use-on scripts/bonuses.
    // Medical supplies and drugs are deliberately not included (consumption).
    switch (item->pid) {
    case 75: case 77: case 84: case 308: case 410: case 411: return true;
    default: return false;
    }
}

void skillTargetUpdate()
{
    if (gHandActive && (!sameHand() || gameMouseGetMode() != GAME_MOUSE_MODE_USE_CROSSHAIR)) {
        gHandActive = false;
        gActiveSkill = -1;
    }
    if (gRememberedId != -1 && !sameMap()) skillTargetReset();
    if (gActiveSkill != -1 && (isInCombat() || !gamepadIsConnected() || gameMouseGetMode() != gMode)) {
        gActiveSkill = -1;
    }
}

void skillTargetReset()
{
    gActiveSkill = -1;
    gRememberedId = -1;
    gRememberedSkill = -1;
    gRememberedItemId = -1;
    gHandActive = false;
    gMap = -1; gLevel = -1;
}

bool skillTargetHandleEvent(int event)
{
    if (event == SKILL_TARGET_USE_HAND) {
        int x, y;
        mouseGetPosition(&x, &y);
        skillTargetUseHand(x, y);
        return true;
    }
    if (event < SKILL_TARGET_PREVIOUS || event > SKILL_TARGET_CANCEL) return false;
    if (!skillTargetControlsAvailable()) return true;
    if (event == SKILL_TARGET_CANCEL) {
        skillTargetReset();
        gameMouseSetCursor(MOUSE_CURSOR_NONE);
        gameMouseSetMode(GAME_MOUSE_MODE_MOVE);
        return true;
    }
    auto targets = entries(gActiveSkill);
    if (targets.empty()) return true;
    int index = -1;
    for (size_t i = 0; i < targets.size(); i++) {
        if (sameMap() && targets[i].object->id == gRememberedId) index = static_cast<int>(i);
    }
    int count = static_cast<int>(targets.size());
    if (index == -1) index = 0;
    else index = (index + (event == SKILL_TARGET_NEXT ? 1 : count - 1)) % count;
    select(targets[index]);
    return true;
}
} // namespace fallout
