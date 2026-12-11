#ifndef FALLOUT_SKILL_TARGET_H
#define FALLOUT_SKILL_TARGET_H

namespace fallout {
struct Object;
enum SkillTargetEvent { SKILL_TARGET_PREVIOUS = 18420, SKILL_TARGET_NEXT, SKILL_TARGET_CANCEL, SKILL_TARGET_USE_HAND };
struct SkillTargetInput { bool left = false; bool right = false; bool cancel = false; };
int skillTargetPoll(SkillTargetInput& previous, const SkillTargetInput& current, bool available, bool cycle);
bool skillTargetControlsAvailable();
bool skillTargetCanCycle();
void skillTargetBegin(int mouseMode, int originalX, int originalY);
void skillTargetRememberUse(Object* target, int skill);
void skillTargetRememberItemUse(Object* target, Object* item);
void skillTargetUseHand(int originalX, int originalY);
bool skillTargetRepeatTool(Object* item);
void skillTargetUpdate();
bool skillTargetHandleEvent(int event);
void skillTargetReset();
} // namespace fallout
#endif
