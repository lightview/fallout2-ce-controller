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

```sh
python3 -m pip install "Pillow>=9.1"
python3 tools/prepare_inventory_filter_art.py --prepare
python3 tools/prepare_inventory_filter_art.py --check
```

`--prepare` re-extracts the reference images and records a provenance manifest.
With no flag the tool only embeds already prepared native PNGs and builds the
preview. `--check` verifies source/prepared hashes, dimensions, shared palette,
three distinct states and exact agreement with the C++ header. It needs no game
installation or files from Inventory Filter.

Preview: `art/inventory-filter/native-sprites-preview.png` shows all three states,
32×20 and 48×30 actual sizes, and complete compact/Deck panels.

Old screenshots/borrowed imagery remain only in earlier private Git history.
The current source export is a snapshot without that history; see NOTICE.md.
