# Combat targets — build 57 prototype

During the player's combat turn, View selects the nearest visible opponent.
Left/right cycle the current list, A attacks. B cancels targeting, switches to
movement and requests the native combat exit. Enemies can prevent that exit;
rejection does not end the player's turn or spend AP. View selects nearest
again. R3 opens the speed selector (down 1x, left 2x, right 3x, up 5x). Up is consumed while targeting;
Down opens Skilldex, including its A command for the active hand.
X reload, Y attack mode, R1 end turn and R4 swap hands retain their bindings.

The selected opponent has a solid cyan outline, a crosshair over an opaque
sprite pixel, and a two-line CRT panel with name, native hit chance and controls.
`--` means the native attack is currently unavailable; A produces the usual
engine response for range, ammunition or AP. Choosing a target never fires.
The native aimed-shot dialog remains available for aimed attack modes.
Down -> A with a weapon activates normal aiming/combat and schedules nearest
target selection for the first player turn. Choosing the command again with
an active target confirms the native attack. Held A from Skilldex is suppressed
until release so opening the menu cannot produce an extra shot.

Candidates are living, conscious critters on the current elevation and on a
different team. The player, party members, hidden/offscreen/covered sprites and
targets behind walls are excluded. Sorting uses hex distance with object ID as
a stable tie breaker; there is no additional distance limit. Joining the combat
turn queue is not required: after manually starting combat only the player may
be in that queue. As with manual targeting, other-team NPCs can be selected;
selection never changes their hostility or fires without confirmation.

Native combat outline refreshes preserve the selected cyan colour. Native
red/yellow combat outlines retain their existing meanings. Only the explicitly
selected combat target uses cyan; ground loot stays yellow. The HUD follows the
game language (Russian CP1251 or English fallback). Outside combat, View focuses the
nearest visible nonempty corpse; A searches, B clears that focus. See ground-loot
documentation for its guards and lifecycle.

A calls `_combat_attack_this`, preserving native AP/ammunition/range checks,
animations, scripts and called shots. Target IDs are resolved again before each
attack. A dead or vanished target is cleared; an attack never silently switches
to a different enemy. Press View or left/right to select another opponent.

Moving the mouse, trackpad or cursor stick releases target mode and keeps
ordinary manual aiming. L1 releases it in favour of ground-loot navigation.
Turn end, load/reset, map change and controller disconnection clean up the HUD
and outline. Modal screens suspend the bindings. Input polls only queue commands;
the world loop owns drawing and native actions. Held A cannot also click, and
held buttons are sampled during child dialogs so they cannot fire on return.
The old disabled paddle-cycling experiment/configuration is removed.

`tests/combat_end_test.py` extracts the actual native combat-end checks and the
controller wrapper. It checks rejection by active opponents and nearby joining
NPCs, modal guarding, accepted exit and unchanged AP on rejection.

## Automated check

On Deck, from the source root (toolchain paths are local to this machine):

```sh
python3 tests/combat_target_test.py src/combat.cc /tmp/combat-opponent.inc
g++ -std=c++17 -Wall -Wextra -Werror -Wno-unused-function -Wno-unused-parameter \
  -ffunction-sections -fdata-sections -Wl,--gc-sections \
  -idirafter /home/deck/toolchain/usr/include \
  -I/home/deck/toolchain/usr/include/SDL2 -Isrc -I/tmp \
  src/combat_target.cc src/draw.cc tests/combat_target_test.cc \
  -o /tmp/combat-target-test
/tmp/combat-target-test
```

The harness links the real target module, real drawing functions and the actual
target predicate and native outline refresh extracted from combat.cc. World objects, native attacks and
windows use headless doubles. It checks input edges/modal return, eligibility,
cycling, native-attack dispatch, no automatic replacement attack, lifecycle and
HUD bounds at 640×480 and 1280×800. It also checks a distant target before it has
joined the turn queue, selected colour through a native refresh and Russian HUD
rendering. It does not exercise a full live battle.

## Manual Deck check

In the bandit cave save, manually enter combat before the enemies approach and
press View immediately. Verify the highlighted
enemy/name/chance match, then cycle several times and attack with A. Check AP,
ammunition, reload, no-ammo/out-of-range messages and end turn. Repeat with an
aimed weapon and B cancellation. Kill the selected enemy, then press A: there
must be no shot at a replacement. Use View to choose again. Open inventory and
return, move the trackpad, hold L1 to loot a corpse, and reload a save; no target
bindings or HUD should remain unexpectedly active.
