# Project-generated inventory artwork — build60

The eight category buttons and panel have been replaced in full. This includes
All, Weapons, Ammo, Medicine, Books, Armor, Keys and Misc, each with normal,
hover and selected states. Input/action/layout code is unchanged.

The built-in image_gen tool created two new text-only source images:

- `art/reference/controller-icons-v1.png`: eight categories × three states.
- `art/reference/controller-panel-v1.png`: a blank metal housing.

Exact `.prompt.txt` files are next to the images. No old game/mod image was supplied
as a reference or edit target. The original source outputs remain untouched;
the pipeline crops and converts copies for the engine. Prepared buttons are
32×20; existing engine scaling supplies 48×30 on Deck. The blank frame supplies
50×214 vertical and 292×32 horizontal panels. Its shared palette is generated
from these new images, rather than borrowed from the former PCX.

The small book uses one closed volume, not a stack. Thick silhouettes keep the
key, cartridges, bottle and weapon visible at native size. The selected state
uses warm amber; filter state and click/L1 behavior are unchanged.

These instructions describe the historical [build 60 source](https://github.com/lightview/fallout2-ce-controller/tree/controller-v0.1.0-alpha.2).
For the current panel see [Inventory Filter in build 61](inventory-filter-reference.md).
