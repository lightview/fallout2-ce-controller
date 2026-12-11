"""Carry fetched dependencies' actual notices alongside preview binaries."""
import shutil
import sys
from pathlib import Path

build = Path(sys.argv[1])
destination = build / 'notices'
destination.mkdir(exist_ok=True)
for source in sorted((build / '_deps').glob('*-src')):
    files = set()
    for pattern in ('LICENSE*', 'COPYING*', 'COPYRIGHT*', 'README*'):
        files.update(p for p in source.glob(pattern) if p.is_file())
    # fpattern embeds its permission notice in the source header.
    if source.name == 'fpattern-src':
        files.update(source.glob('fpattern.[ch]'))
    assert files, f'No notices found for {source}'
    target = destination / source.name.removesuffix('-src')
    target.mkdir(exist_ok=True)
    for file in files:
        shutil.copy2(file, target / file.name)
assert (destination / 'fpattern').is_dir(), 'Missing linked fpattern notices'
