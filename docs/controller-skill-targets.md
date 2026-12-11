# Controller skill targets — build 57

The existing Down Skilldex menu keeps its controls: L1 First Aid, L2 Doctor,
right Lockpick, down Steal, left Traps, R1 Science, R2 Repair. This assistance
starts only after a controller selection; mouse and keyboard menu selections
retain their normal behaviour.

## Active hand — Down -> A

Skilldex now shows an additional A: use active hand hint below its eight skills.
The command activates the current slot using the same native action as clicking
the hand on the interface. R4 still selects the other hand.

- Weapon/empty hand: enable aiming/start combat and select nearest on the first
  player turn, without automatically attacking. If a combat target is already
  selected, repeating Down -> A confirms an ordinary native attack. A slot left
  on Reload switches to its primary attack for this aiming shortcut.
- Mechanical/electronic picks: choose nearest visible door/container, left/right
  choose others, A/R2 applies the actual item. Repeat Down -> A on that selected
  target for one item-use attempt; its item script/bonus is preserved.
- Repair tools/super tool kit: choose the first object manually, then A/R2 or
  Down -> A repeat on the same object with the same actual item. There is no
  automatic discovery of repairable scenery.
- Medical bags/kits: initially target the player, left/right select patients,
  and A/R2 applies the item with its normal bonus and consumption.
- Other items use their normal native hand action and target selection.

B cancels active item/skill/corpse targeting and returns movement. During the
player's combat turn B also requests the native end-combat check. B in child
dialogs only cancels that dialog; its held state cannot end combat on return.
R1 retains end turn, R5 retains the existing combat toggle, Start the main menu.
Holding A while opening/selecting Skilldex does not repeatedly activate the
hand, apply a tool or fire. Each retry requires a fresh press and no active
player animation. Item and bare-skill memory are distinguished by item ID,
target ID, skill, map and elevation; switching tools cannot repeat a stale use.

The native use-on implementation is shared by mouse use and the menu shortcut
in `gameMouseUseActiveItemOn`, preserving the same item scripts and combat AP
checks/costs. New hand behaviour is tested in skill_target_test; the actual
shared helper remains covered by skill_tool_click_test.

- First Aid / Doctor: initially point at the player. Left/right cycle visible
  living critters (including unconscious patients); A/R2 performs the native
  skill action. Selecting the skill alone never heals or spends a use.
- Lockpick: point at the nearest visible door/container; left/right cycle them.
  Locked/jammed state is not used to discover targets. A/R2 confirms a normal
  attempt. Down -> right again, while the cursor still points at the previously
  selected door/container, performs one native attempt immediately.
- Steal: initially point at the nearest visible living NPC, excluding the
  player. Left/right cycle NPCs. A/R2 confirms; Down -> down again on that same
  selected NPC performs the native steal action, including its caught/script
  and XP logic. No inventory transfer bypass is introduced.
- Science / Repair: first choose the object manually. After a manual use,
  Down -> R1 / R2 retries once if the cursor still points at that same object
  with the same skill. They never enumerate suitable objects or reveal hidden
  science/repair interactions. Moving the cursor, changing skill, changing map
  or loading prevents a stale automatic retry.
- Traps remains manual, with no target discovery.

Down always opens Skilldex again. B cancels an active controller skill target
and restores the movement cursor. Native actions retain their scripts, party
member selection, walking, time, limited medical uses and restrictions in
combat. Repeats are explicit presses, not an automatic success loop. A retry
while the player is already animating is not queued.

Holding L1 after choosing First Aid is suppressed as a ground-loot modifier
until release; L2/R2 retain the existing Skilldex trigger-click suppression.
Navigation buttons are sampled even during modal UI polls, so returning with
a held button cannot activate it in the world.

## Tools held in a hand

Activate the held tool's normal Use action, choose the object and click A/R2.
For stock tool PIDs 75/77/84/308/410/411 (tools, electronic/mechanical lockpicks,
super tool kit and improved picks), the use-on cursor remains active outside
combat with a connected controller. Each fresh A/R2 click invokes the existing
item-on-object action again. B returns to movement. The actual item is used,
preserving its script bonus; this does not substitute a bare skill roll.

Medical bags/kits, drugs, other items and combat retain the one-shot cursor
behaviour. Empty active hands are checked before use. Custom campaigns with
different tool PIDs need an explicit profile rather than assuming this list.
Research evidence: [tool scripts](skill-tools-reference.md).

## Checks

`tests/skill_target_test.cc` links the actual module with headless world/native
action doubles. It checks self selection, nearby targets, dead/hidden/covered
and offscreen exclusions, explicit repeated attempts, manual science/repair,
cursor/map guards, modal edges, B and tool eligibility.

`tests/skill_tool_click_test.py` extracts the actual active-item click branch
from game_mouse.cc and links it with the real repeat-tool predicate. It checks
one click/one use, retained tool cursor, drug/empty-hand/PC guards and unchanged
combat AP checks/costs. The existing eight-button Skilldex test also passes.

Full build and isolated checks do not replace a live gameplay check. On Deck:
Down -> L1/L2, check the player cursor, release the selecting button and press
A; select another patient with left/right. Test Down -> right on a door, then
repeat that sequence on the same door. Test stealing with native failure/XP,
and manual Science/Repair followed by Down -> R1/R2. Finally use held picks or
the super tool kit repeatedly on an object, then B. Verify normal chance,
messages, animation/time and limited supplies rather than automatic success.

Build57 manual check: Down -> A with picks, repair tools and a medical kit;
verify the right target and real item effect. Hold A through entry and check
there is no extra use. With a weapon, check first activation starts/selects,
repeat confirms, Down still opens the menu, and B either exits combat or gives
the native rejection while retaining the current turn. B in aimed-shot/menu
dialogs must close only the dialog. Check R1 and R4 retain their actions.
