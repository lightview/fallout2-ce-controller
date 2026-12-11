# Ground loot navigation (build 52)

Hold **L1**, press the **D-pad** towards a floor item or corpse, then press
**A while still holding L1** to pick up / search the selected target.
The cursor moves to an actual clickable sprite pixel and the monitor prints
the target's native name. Initial selection starts from the player; subsequent
directions start from the selected target. There is no directional wrap.

Candidates are visible floor items/pickable containers and dead critters with
inventory on the current elevation, within the world viewport. Hidden/no-save/
no-highlight objects, living NPCs, empty corpses and unpickable scenery are
excluded. The native roof/object picker checks visibility and occlusion.
Searching from the centre out includes single-pixel loot, with a bounded scan
to avoid an unbounded search on large occluded sprites.

A calls native `actionPickUp` / `_action_loot_container`. Movement, AP, weight,
scripts, locks and inventory interactions stay with those existing actions.
Selection is revalidated before activation and stored by object ID/map/elevation,
not a retained pointer. Activation consumes the selection. L1 edges reset it.
L1+D-pad consumes world D-pad hotkeys; A cannot also emit an accidental mouse
click when L1 is released while A remains held. Ordinary D-pad bindings work
without L1. The existing hold-to-highlight behavior remains available.

On entering the corpse/container window, already-held L1/A and other shortcuts
are sampled, not treated as new presses. The window starts with All; release
and press L1 again to intentionally change its category. Returning from the
quantity dialog also snapshots held controls. After Y successfully unloads
weapons, the target panel switches to All so the new ammo is visible, including
inside a nested container.

Input polling queues events only. The world `gameHandleKey` loop performs
selection, cursor movement, monitor messages and native actions.

`tests/ground_loot_navigation_test.cc` links the real module with headless
world/native-action mocks: directions, chord edges, filtering, occlusion,
single-pixel targets, pickup vs corpse search, UI/map guards, selection
consumption and successive directional movement.

Manual Deck check: drop a spear, hold L1, point the D-pad towards it and press A;
repeat with a nonempty corpse and in combat to check native AP/path behavior.

## View outside combat — build 54

Press View without holding L1 to focus the nearest visible nonempty corpse on
the current elevation. It gets a yellow outline, the cursor moves onto it, and
the monitor shows A: search / B: back (Russian when the game uses Russian).
This only selects; A calls the existing native corpse-loot action. Corpses are
sorted by hex distance with object ID breaking ties. Empty, living, hidden,
offscreen and occluded objects are skipped. Floor items remain selectable with
the existing L1+D-pad controls.

B, mouse movement, L1, combat start, map/load/reset or disconnect clears View
focus. Native loot entry consumes focus before opening its dialog. Held A is
suppressed as a mouse click until released, and View/A/B are sampled during UI
polls so a child dialog cannot activate a parent shortcut on return. Modal
windows own their normal controls. Searching retains native movement, scripts
and costs; selection itself spends nothing.

The headless ground-loot test additionally checks nearest-corpse ties, empty
and covered corpses, focus colour restoration, native-action dispatch, modal
held buttons, manual-cursor cancellation and map/combat/disconnect guards.
Manual check: View -> A on several corpses, including an empty one; hold A
through entry and verify no item transfers until a fresh press.

Build57: B also restores the movement cursor when cancelling View corpse focus.
