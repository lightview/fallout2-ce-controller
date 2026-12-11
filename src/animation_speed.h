#ifndef FALLOUT_ANIMATION_SPEED_H
#define FALLOUT_ANIMATION_SPEED_H

namespace fallout {

enum AnimationSpeedAction {
    ANIMATION_SPEED_NONE,
    ANIMATION_SPEED_OPEN,
    ANIMATION_SPEED_CLOSE,
    ANIMATION_SPEED_ONE,
    ANIMATION_SPEED_TWO,
    ANIMATION_SPEED_THREE,
    ANIMATION_SPEED_FIVE,
};
struct AnimationSpeedInput {
    bool menu = false, up = false, right = false, down = false, left = false, cancel = false;
};
struct AnimationSpeedCommand { int action; bool consume; };
AnimationSpeedCommand animationSpeedPoll(AnimationSpeedInput& previous,
    const AnimationSpeedInput& current, bool available, bool menuOpen);
void animationSpeedQueueCommand(int action);
void animationSpeedQueueSelection(int multiplier);
bool animationSpeedMenuIsOpen();
void animationSpeedApplyPending();
int animationSpeedGetMultiplier();
// Realtime animation deadlines only; never changes the shared/game clocks.
bool animationSpeedFrameDue(unsigned int now, unsigned int& timestamp, unsigned int baseDelay);
bool animationSpeedWorldAvailable();
void animationSpeedRender();
void animationSpeedCloseHud();
void animationSpeedReset();

} // namespace fallout
#endif
