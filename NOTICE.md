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

## Current inventory graphics — build60 onward

All eight category symbols, all three button states, the blank panel, and the
shared palette are prepared from new project-generated source artwork.
The built-in image_gen tool generated the icon atlas and blank housing from text
prompts, with **no input images**. No Inventory Filter PCX, old sprite, or old
palette is an input to the current preparation pipeline.

Sources and exact prompts are in `art/reference/controller-icons-v1.*` and
`controller-panel-v1.*`. SHA256 hashes, crop rectangles and preparation details
are in `controller-ui-v1.provenance.json`. `tools/prepare_inventory_filter_art.py`
extracts/resamples the source sprites, creates a shared palette, assembles panel
pieces and embeds the resulting bytes. The preview and native PNGs are in
`art/inventory-filter`. Generation is recorded as provenance, not as a guarantee
that no other image could ever resemble an output.

## Earlier development history

Builds through 59 used some graphics extracted from the author's local installed
Inventory Filter mod: `mods/InventoryFilter.dat/pcx/InvFilterArt/common/`.
The public mirror identifies the mod as by Mr.Stalin, based on JimTheDinosaur's
Inventory Sort Buttons idea: https://github.com/rotators/InventoryFilter.
No redistribution grant for those images was established in the inspected material.

Those images and derivative panels have been replaced in the current source tree
and new binaries. Earlier reference sheets are also removed from the current tree.
Old commits/tags in the private development repository still retain earlier files;
its history has not been rewritten. A current-tree source archive contains no Git
history. Use that clean snapshot for distribution or for starting a public mirror;
do not describe the old development history as containing only the new artwork.

This public repository begins with a clean build60 snapshot; it contains none of those older commits or tags. The private development repository is separate. See docs/publication.md.
