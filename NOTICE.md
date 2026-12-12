# Modified software and artwork provenance

This is a **modified version** of Fallout 2 Community Edition by alexbatalov and
its contributors: https://github.com/alexbatalov/fallout2-ce. It is not the upstream
release. Preserve the Sustainable Use License 1.0 in LICENSE.md and existing notices.

This fork adds controller navigation, character creation and name entry, inventory
filters and summaries, loot/combat/skill targeting, active-hand shortcuts, animation
speeds, bilingual added UI and Help. DEVNOTES.md and Git history describe changes.
Linked dependencies retain their own notices, included with binary packages.

Fallout game data, fonts, movies, dialogue, original art archives, installed mods
and saved games are not supplied. Users provide their own game data.

## Inventory Filter artwork in build 61

[Inventory Filter](https://gitverse.ru/FalloutMods/Fallout2-InventoryFilter) by **Mr.Stalin** provides
the Weapons, Ammo, Medicine, Armor and Misc buttons in three states, the metal
frame used for both panel layouts and the shared palette. The filter concept
was inspired by JimTheDinosaur’s Inventory Sort Buttons.

Mr.Stalin confirmed authorship and gave this project permission to use the
graphics in its public source repository and distributed builds, including
resizing and extending the set. This permission applies to this project.
No separate license for reuse of the artwork in unrelated projects is implied.

The All, Books and Keys buttons are project additions prepared from generated
artwork for the earlier controller preview. The engine embeds the indexed PNGs
from `art/inventory-filter/`. Their hashes are recorded in `manifest.json`.
No external mod installation is needed for these buttons.

## Earlier public release

Build 60 used a fully generated set. Its source sheets and prompts under
`art/reference/` document that release. See `docs/publication.md` for the
origin of the public repository.
