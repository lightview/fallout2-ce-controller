"""Extract real target and outline functions for the headless combat test.

Usage: python tests/combat_target_test.py src/combat.cc /tmp/combat-opponent.inc
Then compile combat_target.cc + draw.cc + combat_target_test.cc with -I/tmp.
"""
from pathlib import Path
import sys

source = Path(sys.argv[1]).read_text()
for signature, output in [
    ('bool combatIsPlayerTarget(Object* object)', Path(sys.argv[2])),
    ('void _combat_update_critter_outline_for_los(Object* critter, bool a2)',
     Path(sys.argv[2]).with_name('combat-outline.inc')),
]:
    start = source.index(signature + '\n{')
    end = source.index('\n}\n', start) + 3
    output.write_text(source[start:end])
