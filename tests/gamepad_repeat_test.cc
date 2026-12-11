#include "gamepad_repeat.h"

#include <cassert>
#include <cstdio>

using fallout::GamepadSkillRepeat;

int main()
{
    GamepadSkillRepeat repeat;
    assert(repeat.poll(1, 100) == 0); // Native press handles the initial step.
    assert(repeat.poll(1, 449) == 0);
    assert(repeat.poll(1, 450) == 1);
    assert(repeat.poll(1, 529) == 0);
    assert(repeat.poll(1, 530) == 1);
    assert(repeat.poll(1, 1000) == 1); // No burst after a slow frame.
    assert(repeat.poll(1, 1000) == 0);
    repeat.blocked = true;
    assert(repeat.poll(1, 2000) == 0); // No repeated error dialogs.
    assert(repeat.poll(-1, 2001) == 0);
    assert(repeat.poll(-1, 2351) == -1);
    assert(repeat.poll(0, 2352) == 0);
    assert(repeat.poll(1, 2353) == 0);
    assert(repeat.poll(1, 2702) == 0);
    assert(repeat.poll(1, 2703) == 1);
    repeat = {};
    assert(repeat.poll(-1, UINT32_MAX - 99) == 0);
    assert(repeat.poll(-1, 249) == 0);
    assert(repeat.poll(-1, 250) == -1);
    puts("Skill adjustment repeat tests passed");
}
