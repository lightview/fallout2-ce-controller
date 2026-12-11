"""Extract native combat-end checks and the controller entry point.

Usage: python tests/combat_end_test.py src/combat.cc /tmp/combat-end.cc
"""
from pathlib import Path
import sys

source = Path(sys.argv[1]).read_text()

def function(signature):
    start = source.index(signature + '\n{')
    end = source.index('\n}\n', start) + 3
    return source[start:end]

prelude = r'''
#include "combat.h"
#include "message.h"
#include <cassert>
#include <cstdio>
namespace fallout {
static Object dude, enemy, observer;
Object* gDude = &dude;
unsigned int gCombatState = COMBAT_STATE_0x01 | COMBAT_STATE_0x02;
static int _combat_elev = 0, _list_com = 2, _list_noncom = 0;
static Object* _combat_list[] = { &dude, &enemy, &observer };
MessageList gCombatMessageList;
static bool controls = true, wantsStop = false, wantsJoin = false;
static int exits = 0, messages = 0;
bool combatTargetControlsAvailable() { return controls; }
bool _combatai_want_to_stop(Object*) { return wantsStop; }
bool _combatai_want_to_join(Object*) { return wantsJoin; }
void _caiTeamCombatExit() { exits++; }
bool messageListGetItem(MessageList*, MessageListItem* out) { static char text[] = "Cannot end combat"; out->text = text; return true; }
void displayMonitorAddMessage(char*) { messages++; }
'''
ending = r'''
}
int main() {
    using namespace fallout;
    dude.data.critter.combat.ap = 7;
    enemy.data.critter.combat.team = 1;
    observer.data.critter.combat.team = 2;
    combatRequestEnd();
    assert((gCombatState & COMBAT_STATE_0x08) == 0 && exits == 0 && messages == 1);
    assert(dude.data.critter.combat.ap == 7); // Rejection does not end/pass the turn.
    wantsStop = true; wantsJoin = true; _list_noncom = 1;
    combatRequestEnd();
    assert((gCombatState & COMBAT_STATE_0x08) == 0 && exits == 0 && messages == 2);
    controls = false; wantsJoin = false;
    combatRequestEnd(); assert(exits == 0); // Modal/enemy-turn input is ignored.
    controls = true;
    combatRequestEnd();
    assert((gCombatState & COMBAT_STATE_0x08) != 0 && exits == 1 && dude.data.critter.combat.ap == 7);
    puts("combat end: native active/noncombatant checks, modal guard and AP preserved");
}
'''
Path(sys.argv[2]).write_text(prelude + function('static void combatAttemptEnd()')
                           + '\n' + function('void combatRequestEnd()') + ending)
