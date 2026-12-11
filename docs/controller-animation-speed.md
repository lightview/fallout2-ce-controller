# Animation speed — build 58

Press R3 to open the speed selector in the game world:

| D-pad | Animation speed |
|---|---|
| Down | 1x |
| Left | 2x |
| Right | 3x |
| Up | 5x |

One direction applies the speed and closes the selector. B or R3 closes it
without changing the speed. A persistent CRT indicator above the interface bar
at the lower right shows the current multiplier, including 1x. It stays clear
of the combat-target panel at the top of the screen. Labels use native font101
and Russian CP1251 text when the game language is Russian, English otherwise.

The selector works in exploration and combat, including enemy animation turns.
While it is open, world controller actions are blocked; existing animations
continue. Its B/directions cannot also exit combat, open inventory/Skilldex or
move a loot/skill/combat target when it closes. Held buttons and triggers are
sampled and suppressed until release where appropriate. R3 held across a modal
screen is not treated as a fresh press on return. Other menus own their usual
controls, and hide the speed UI.

Speed starts at 1x for a fresh engine process. Loading a save retains the
session preference; it is not written into savegame data. Disconnection closes
the selector. An already selected accelerated speed remains indicated until
changed or the engine is restarted.

## Timing

Only the animation frame scheduler changes. Shared SDL/game clocks, input
repeat/cursor speed, menu timing, world-map time and audio playback are not
multiplied. Existing art FPS and combat-speed preferences remain the base
cadence. The runtime multiplier also applies to animations already running.

At 1x there is one original animation pass per ticker call and the original
frame-deadline cadence. Higher speeds keep remaining frame-time credit and
perform up to 2/3/5 complete native passes per poll. This avoids the 60Hz
rounding/cap that a simple shorter-delay check would introduce. Frames are
processed in order rather than skipped; native movement, spatial callbacks,
completion callbacks and AP logic execute through their existing code. New
animations and stalls longer than 250ms start their next deadline fresh rather
than replaying a large backlog after a pause. Actual throughput remains bounded
by rendering/CPU performance and the per-poll catch-up limit.

The gamepad layer queues state commands only. `_object_animate` applies pending
speed changes and runs native animation passes. `renderPresent` draws the speed
windows at a safe rendering point, also allowing an immediate indicator update
when no animation is active. Load/reset/exit close the windows before teardown.

## Checks

`tests/animation_speed_test.cc` links the actual speed module and native drawing
functions with headless window/font/world doubles. It checks the four direction
bindings, R3/B cancellation, held/UI-return presses, queued changes, old 1x
cadence, faster deadlines/catch-up, new animations, stall/wrap guards, running
speed changes, and menu/indicator bounds/lifecycle at 640×480 and 1280×800.

`tests/animation_speed_native_test.py` extracts the real animation pass, wrapper
and compaction bodies into a harness with art/world doubles. It checks full
forward/reverse frame sequences, one completion/hide callback, bounded forever
animations, no replay burst after a stall, and the same movement/spatial
callback count/AP consumption at 1x and 5x.

Manual Deck check: walk/run and fight at 1x, R3 -> right for 3x, R3 -> up for 5x,
then R3 -> down for 1x. Confirm the displayed rate, smooth sequences and native
AP/ammo/skill costs. Try R3 during enemy movement, B to close the selector, then
hold a direction/A/trigger through closing: there must be no extra world action.
Open inventory, Skilldex and save/load menus; their controls and timing must
stay normal. Check both the target panel and speed indicator remain readable.
