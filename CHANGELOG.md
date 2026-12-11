# Controller Preview changelog

## v0.1.0-alpha.2 — build 60

- Replace all eight inventory category graphics and all three button states with
  new text-generated artwork. Generate a new blank frame and a new shared palette.
- Include untouched image-generation sources, exact prompts and hashed provenance.
- Remove older source/reference sheets from the current tree and eliminate the
  preparation dependency on an installed Inventory Filter mod.
- Preserve filter behavior, layout, mouse clicks, L1 selection and Deck scaling.
- Add verification of artwork source hashes, native dimensions, palette and exact
  embedded bytes; package a current-tree source snapshot without Git history.


## v0.1.0-alpha.1 — build 59

First packaged preview of this modified Fallout 2 CE fork.

- Native Steam Deck controls, menus, character creation, QWERTY/ЙЦУКЕН name input.
- Inventory filters and item summaries; controller loot, quantity and barter UI.
- Ground-loot selection, View corpse/combat selection, cyan target outline.
- Skill targeting and explicit retries, active-hand use, preserved native checks.
- Reload and theft-hotkey fixes, sneak-preserving movement.
- R3 speed selector: 1× / 2× / 3× / 5× and visible current multiplier.
- Bilingual added interface (English/Russian); persisted automatic/manual language.
- In-game controls guide on F1, main-menu View/mouse, world L5.
- Headless regression suite and Linux/Windows/macOS build workflow.

Early test release. Build59 still needs manual gameplay/visual testing in both
languages and across supported platforms. Borrowed artwork permission remains
unresolved; this package stays in draft (NOTICE.md).
