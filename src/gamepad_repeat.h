#ifndef FALLOUT_GAMEPAD_REPEAT_H
#define FALLOUT_GAMEPAD_REPEAT_H

#include <cstdint>

namespace fallout {

// The normal button edge supplies the first step. Repeat only inside the
// skill editor; failed adjustments stay blocked until release or reversal.
struct GamepadSkillRepeat {
    int direction = 0;
    uint32_t nextAt = 0;
    bool blocked = false;

    int poll(int held, uint32_t now)
    {
        if (held != direction) {
            direction = held;
            nextAt = now + 350;
            blocked = false;
            return 0;
        }
        if (held == 0 || blocked || static_cast<int32_t>(now - nextAt) < 0) {
            return 0;
        }
        nextAt = now + 80;
        return held;
    }
};

} // namespace fallout

#endif
