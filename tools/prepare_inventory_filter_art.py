"""Prepare project-generated inventory artwork, with no external mod files.

Pillow is used only for sprite extraction, size/palette conversion and atlas
assembly. Creative source artwork is generated with the built-in image_gen tool.
"""
import argparse
import hashlib
import json
from pathlib import Path
from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[1]
CATEGORIES = ['all', 'weapon', 'ammo', 'drug', 'books', 'armor', 'keys', 'misc']
STATES = ['off', 'hover_off', 'on']
COLUMNS = [(24 + 189 * i, 193 + 189 * i) for i in range(8)]
ROWS = [(203, 362), (435, 595), (667, 827)]
PANEL_CROP = (304, 64, 720, 1472)


def prepare(root):
    reference = root / 'art/reference'
    output = root / 'art/inventory-filter'
    atlas = Image.open(reference / 'controller-icons-v1.png').convert('RGB')
    source_panel = Image.open(reference / 'controller-panel-v1.png').convert('RGB')
    assert atlas.size == (1536, 1024) and source_panel.size == (1024, 1536)
    images = {}
    for category, (x0, x1) in zip(CATEGORIES, COLUMNS):
        for state, (y0, y1) in zip(STATES, ROWS):
            images[f'{category}-{state}'] = atlas.crop((x0, y0, x1, y1)).resize((32, 20), Image.Resampling.NEAREST)
    vertical = source_panel.crop(PANEL_CROP).resize((50, 214), Image.Resampling.NEAREST)
    images['panel-vertical'] = vertical
    # Nine-slice extraction of the new blank housing. No old PCX/palette input.
    horizontal = Image.new('RGB', (292, 32))
    for y in range(32):
        sy = y if y < 8 else 214 - 32 + y if y >= 24 else 8 + (y - 8) % 198
        for x in range(292):
            sx = x if x < 8 else 50 - 292 + x if x >= 284 else 8 + (x - 8) % 34
            horizontal.putpixel((x, y), vertical.getpixel((sx, sy)))
    images['panel-horizontal'] = horizontal
    # Build a shared palette exclusively from the newly generated pixels.
    pixels = [pixel for image in images.values()
              for pixel in (image.get_flattened_data() if hasattr(image, 'get_flattened_data') else image.getdata())]
    height = (len(pixels) + 255) // 256
    samples = Image.new('RGB', (256, height))
    samples.putdata(pixels + [(16, 17, 14)] * (256 * height - len(pixels)))
    palette = samples.quantize(colors=256, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
    output.mkdir(parents=True, exist_ok=True)
    for name, image in images.items():
        image.quantize(palette=palette, dither=Image.Dither.NONE).save(output / f'{name}.png')
    sources = ['controller-icons-v1.png', 'controller-panel-v1.png',
               'controller-icons-v1.prompt.txt', 'controller-panel-v1.prompt.txt']
    manifest = {
        'version': 1, 'tool': 'built-in image_gen', 'input_images': [],
        'sources': {name: hashlib.sha256((reference / name).read_bytes()).hexdigest() for name in sources},
        'categories': CATEGORIES, 'states': STATES,
        'columns': COLUMNS, 'rows': ROWS, 'panel_crop': PANEL_CROP,
        'native_button_size': [32, 20], 'deck_button_size': [48, 30],
        'preparation': 'crop, resample, shared palette, nine-slice blank panel; no Inventory Filter pixels or palette',
        'prepared': {path.name: hashlib.sha256(path.read_bytes()).hexdigest()
                     for path in sorted(output.glob('*.png')) if path.name != 'native-sprites-preview.png'},
    }
    (reference / 'controller-ui-v1.provenance.json').write_bytes((json.dumps(manifest, indent=2) + '\n').encode())


def header(root):
    output = root / 'art/inventory-filter'
    images = [Image.open(output / f'{category}-{state}.png') for category in CATEGORIES for state in STATES]
    panels = [Image.open(output / f'panel-{name}.png') for name in ['vertical', 'horizontal']]
    palette = images[0].getpalette()
    assert len(palette) == 768
    for image in images + panels:
        assert image.mode == 'P' and image.getpalette() == palette
    assert all(image.size == (32, 20) for image in images)
    assert [image.size for image in panels] == [(50, 214), (292, 32)]
    for category in range(8):
        assert len({image.tobytes() for image in images[category * 3:category * 3 + 3]}) == 3
    def values(data, indent='    '):
        return '\n'.join(indent + ', '.join(str(v) for v in data[i:i + 32]) + ',' for i in range(0, len(data), 32))
    lines = ['// Generated from project-created artwork by tools/prepare_inventory_filter_art.py.',
             '// Provenance: art/reference/controller-ui-v1.provenance.json',
             '#ifndef FALLOUT_INVENTORY_FILTER_ART_H', '#define FALLOUT_INVENTORY_FILTER_ART_H', '',
             'namespace fallout {', '', 'static constexpr unsigned char kInventoryFilterPalette[768] = {',
             values(bytes(palette)), '};', '',
             'static constexpr unsigned char kInventoryFilterButtonPixels[8][3][32 * 20] = {']
    for category, name in enumerate(CATEGORIES):
        lines.append('    { // ' + name)
        for image in images[category * 3:category * 3 + 3]:
            lines += ['        {', values(image.tobytes(), '            '), '        },']
        lines.append('    },')
    lines += ['};', '']
    for name, size, image in zip(['Vertical', 'Horizontal'], ['50 * 214', '292 * 32'], panels):
        lines += [f'static constexpr unsigned char kInventoryFilter{name}Pixels[{size}] = {{', values(image.tobytes()), '};', '']
    lines += ['} // namespace fallout', '', '#endif', '']
    return '\n'.join(lines).encode()


def preview(root):
    source = root / 'art/inventory-filter'
    image = Image.new('RGB', (1056, 648), '#161914')
    draw = ImageDraw.Draw(image)
    draw.text((16, 10), 'NEW GENERATED SET / native 32x20 shown at 3x; columns: normal / hover / selected rows', fill='#d6c487')
    for category, name in enumerate(CATEGORIES):
        x = 16 + category * 126
        draw.text((x, 32), name, fill='#d6c487')
        for row, state in enumerate(STATES):
            sprite = Image.open(source / f'{name}-{state}.png').convert('RGB')
            image.paste(sprite.resize((96, 60), Image.Resampling.NEAREST), (x, 54 + row * 74))
    # Actual rendering geometry, at 1x and the Deck's existing 1.5x scale.
    panel = Image.open(source / 'panel-vertical.png').convert('RGB')
    for index, name in enumerate(CATEGORIES):
        panel.paste(Image.open(source / f'{name}-off.png').convert('RGB'), (9, 10 + index * 24))
    draw.text((16, 286), 'COMPACT 1x', fill='#d6c487')
    image.paste(panel, (16, 306))
    draw.text((110, 286), 'DECK 1.5x', fill='#d6c487')
    # Real-size Deck panel, including all eight categories.
    image.paste(panel.resize((75, 321), Image.Resampling.NEAREST), (110, 306))
    for category, name in enumerate(CATEGORIES):
        x = 245 + category * 96
        draw.text((x, 292), name, fill='#d6c487')
        sprite = Image.open(source / f'{name}-off.png').convert('RGB')
        image.paste(sprite, (x, 318))
        image.paste(sprite.resize((48, 30), Image.Resampling.NEAREST), (x, 360))
    draw.text((245, 415), 'Actual sizes above: desktop 32x20, Steam Deck 48x30.', fill='#d6c487')
    image.save(source / 'native-sprites-preview.png')


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--root', type=Path, default=ROOT)
    parser.add_argument('--prepare', action='store_true', help='Extract generated references into native PNGs')
    parser.add_argument('--check', action='store_true', help='Verify prepared assets, provenance and embedded header')
    args = parser.parse_args()
    if args.prepare:
        prepare(args.root)
    content = header(args.root)
    target = args.root / 'src/inventory_filter_art.h'
    if args.check:
        assert target.read_bytes() == content, 'Embedded inventory art is outdated'
        manifest = json.loads((args.root / 'art/reference/controller-ui-v1.provenance.json').read_text())
        assert manifest['input_images'] == []
        for name, digest in manifest['sources'].items():
            assert hashlib.sha256((args.root / 'art/reference' / name).read_bytes()).hexdigest() == digest, name
        for name, digest in manifest['prepared'].items():
            assert hashlib.sha256((args.root / 'art/inventory-filter' / name).read_bytes()).hexdigest() == digest, name
        print('Generated artwork: 24 sprites, both panels, states, shared palette, source hashes and embedded pixels verified')
    else:
        target.write_bytes(content)
        preview(args.root)
        print('Prepared and embedded project-generated inventory artwork')
