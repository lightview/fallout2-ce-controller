# Tool bonuses — static inspection, 2026-11-17

Inspected the CE source and the local Fallout 2 Expansion Version master.dat
read-only. Compiled scripts were copied into a temporary extraction and decoded
using the engine's own procedure/opcode format. No game actions or rolls were
executed for this audit. Original binary game data is not included in this repo.

## Seen in code / bytecode

- `src/proto_instance.cc`, `_protinst_use_item_on`: First Aid Kit / Doctor's Bag
  select First Aid / Doctor and pass modifier 20 to `skillUse`; the advanced
  medical bags/kits pass 40. The normal consumption logic follows this call.
  This path is entered by using the item on the patient.
- `scripts/iilockdr.int`, `use_obj_on_p_proc` at 0x112e: obtains the used item's
  PID at 0x1136–0x1138. PID84 (ordinary picks) is compared at 0x11c6 and calls
  `Lockpick_Lock` / `Set_Lockpick_Lock`. PID410 (expanded picks) is compared at
  0x1238 and calls the separate `Super_Lockpick_Lock` /
  `Super_Set_Lockpick_Lock` procedures. Bare `use_skill_on_p_proc` is a separate
  procedure at 0x1004.
- `scripts/bspower.int`, SHA256 prefix `5a98b44020f28b9f`,
  `use_obj_on_p_proc` at 0x506: used-item PID75 selects modifier 10 at 0x52e–0x544;
  PID308 (super tool kit) selects 50 at 0x55c–0x572. The Repair roll is invoked
  with that modifier at 0x5cc. Bare `use_skill_on_p_proc` at 0x322 has rolls with
  modifier 0. This is evidence for that generator script, not a global +50 rule.
- `scripts/abpump.int`, SHA256 prefix `8c52b58edc67ce26`, `use_obj_on_p_proc`
  at 0x34c: PID75 and PID308 have separate branches and Repair modifiers -20
  and -10, respectively; these are additionally conditional on carrying PID89.
  This shows that item effects and prerequisites vary by target script.
- Local pro_item.msg names PID75 as tools, PID77 as electronic lockpick, PID84
  as lockpicks, PID308 as the super tool kit, PID410/411 as improved picks.

## Interpretation

For the inspected medical/tool interactions, equipping the item is not the
operation that invokes its use-on bonus. To obtain those item-specific effects,
use the item on the target. Selecting the corresponding bare skill runs the
target's skill handler instead. Other campaign scripts may implement their own
checks, so this audit does not establish a universal passive-item rule.

Build56 preserves these native branches and only retains the tool-use cursor
for explicit repeated clicks; it does not add bonuses or reroll automatically.
