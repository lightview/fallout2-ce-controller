# Front end controller navigation (build 51)

Keyboard hotkeys and mouse controls remain available. Navigation is handled
in each screen's own loop. The input layer only queues actions; it never draws.

| Screen | Control | Action |
| --- | --- | --- |
| Main menu | Up/Down, A | Select / open; default New Game |
| Main menu | X, Y, Start | Load, New Game, Options (existing shortcuts) |
| Hero selector | Left/Right | Previous / next premade hero |
| Hero selector | Up/Down, A | Take / Modify / Create / Back |
| Hero selector | Y / C; X / M | Create new / modify current hero; initial focus is Create |
| Creation | L1/R1; keyboard Tab | Previous / next editable section |
| Creation | Up/Down | Select within SPECIAL, tag skills, traits |
| Identity section | Left/Right | Select Name / Age / Gender; A opens the field |
| Creation | Left/Right | Native SPECIAL adjustment; native tag-skill toggle |
| Traits section | Up/Down; Left/Right | Move within the current column; move to the other column in the same row |
| Traits section | A / Space | Toggle the selected trait |
| Creation | A; keyboard Space | Mark skill/trait or edit identity field |
| Creation | Start; keyboard Enter | Done, with native validation |
| Age | Arrows, A | Change age / accept |
| Gender | Left/Right, A | Change gender / accept |
| Name keyboard | Arrows, A | Select / insert character |
| Name keyboard | L1, R1 | English/Russian; letter case |
| Name keyboard | X, Y, Start | Delete, space, accept |
| All screens | B; keyboard Esc | Native cancel/back (main menu: exit) |

Focus outlines are bright, 3 pixels thick. The main-menu outline follows the
native metal plate's x=16..206 bounds (including configured menu offsets), rather
than the red button's x=30 position. Hero actions and identity fields also use
the thicker outline.

The name grid uses familiar QWERTY / ЙЦУКЕН letter rows and a number row,
13 columns by 4 rows. It accepts mouse clicks and physical keyboard input too. It is used
when a controller is attached; keyboard-only PCs keep the original name dialog.
Name length remains the native 11 bytes in CP1251. B with an edited nonempty
name asks whether to save: A/Start accepts, X discards, B resumes editing.
Unchanged-name cancellation preserves the old name immediately.
The creation hint strip sits above the original sheet when vertical padding is
at least 34px; at minimum 640x480 it is omitted so it cannot cover native controls.

`ui_gamepad.cc` snapshots held buttons on entry. Up/Down navigation repeats after
350ms at 120ms intervals, accelerating to 60ms after a one-second hold. The name
grid also repeats Left/Right. A, section changes and other actions never repeat.
A screen
sets its input context only for its own `inputGetInput` call, so child dialogs
get their own controls. Native child-dialog polls suspend the parent context:
on return it snapshots held controls, preventing the popup's B from cancelling
the editor too. Creation A never means Done. Gameplay reload, attack,
highlight and paddle actions are consumed in these front end contexts.

Automated checks:

- `tests/ui_gamepad_test.cc`: contexts, controls, held entry, navigation repeat
  and acceleration, no action repeat, timer rollover, modal B suppression,
  trait grid, section boundaries and native IDs.
- `tests/gamepad_text_input_test.cc`: actual name-dialog loop with headless
  windows and native buffer drawing; language/case, deletion, max length,
  cancellation, save/discard/resume after B, empty confirmation, mouse/keyboard input, and element bounds at
  640x480 and 1280x800.
- `tests/interface_reload_test.py`: isolates the current reload function
  bodies from `interface.cc` into a C++ harness with fake game state, checking
  mode preservation and AP costs for successful and repeated no-op reloads.

Manual Deck check: main menu → Create → assign SPECIAL/tag skills/traits →
change name/age/gender → Done → start game. Also check Back and validation when
points/tags remain. Try repeated X/R reloads on a full magazine: attack mode and
AP must stay unchanged; successful reload keeps the current shot/aim/burst mode.
