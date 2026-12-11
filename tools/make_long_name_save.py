"""Create an EV-only UI test SAVE.DAT; never modify the source save.

Replaces one unequipped weapon in a copy with PID 162 (Red Ryder SE).
Uses the serialized layouts in object.cc/objectDataRead in proto.cc.
The caller must copy the rest of the source slot alongside the output.
"""
from pathlib import Path
import argparse
import hashlib
import re
import struct

from audit_inventory_info import Dat


def make_fixture(source, output, game):
    original = source.read_bytes()
    assert original.startswith(b"FALLOUT SAVE FILE"), "Not a Fallout save"
    dat = Dat(game / "master.dat")

    def read(path):
        loose = game / "data" / path.replace("\\", "/")
        return loose.read_bytes() if loose.exists() else dat.read(path)

    protos = {}
    for path in dat.entries:
        if path.startswith("proto\\items\\") and path.endswith(".pro"):
            proto = read(path)
            protos[struct.unpack_from(">i", proto)[0]] = proto

    def integer(data, offset):
        return struct.unpack_from(">i", data, offset)[0]

    def walk(data, pos, depth=0):
        assert depth < 20
        fields = struct.unpack_from(">18i", data, pos)
        pid, flags = fields[11], fields[9]
        count, capacity, _ = struct.unpack_from(">3i", data, pos + 72)
        assert 0 <= count <= capacity < 10000
        if pid >> 24 == 1:
            end, item_type = pos + 128, None
        else:
            assert pid >> 24 == 0 and pid in protos
            item_type = integer(protos[pid], 32)
            end = pos + 88 + {3: 8, 4: 4, 5: 4, 6: 4}.get(item_type, 0)
        nodes = [(pos, pid, flags, item_type, depth)]
        for _ in range(count):
            assert 0 < integer(data, end) < 10000000
            end, children = walk(data, end + 4, depth + 1)
            nodes.extend(children)
        assert end <= len(data)
        return end, nodes

    roots = []
    for pos in range(131 + 224 * 133 + 128, len(original) - 128):
        if integer(original, pos + 44) != 0x1000000:
            continue
        if (integer(original, pos + 32) >> 24) & 15 != 1:
            continue
        try:
            end, nodes = walk(original, pos)
            if len(nodes) > 1:
                roots.append((pos, end, nodes))
        except (AssertionError, struct.error):
            pass
    assert len(roots) == 1, f"Ambiguous player object: {len(roots)} roots"
    root, end, nodes = roots[0]
    candidates = [n for n in nodes if n[3] == 3 and n[4] == 1
                  and not n[2] & 0x7000000 and integer(original, n[0] + 72) == 0
                  and integer(original, n[0] - 4) == 1
                  and integer(original, n[0] + 64) == -1]
    assert candidates, "No single unequipped unscripted weapon to replace"
    pos, old_pid, *_ = candidates[0]
    target_pid = 162
    proto = protos[target_pid]
    assert integer(proto, 32) == 3
    ammo_pid, capacity = struct.unpack_from(">2i", proto, 113)
    result = bytearray(original)
    replacements = {
        pos + 32: integer(proto, 8),  # Ground art FID.
        pos + 44: target_pid,
        pos + 88: capacity,
        pos + 92: ammo_pid,
    }
    for offset, value in replacements.items():
        struct.pack_into(">i", result, offset, value)
    result[61:91] = b"UI TEST - LONG WEAPON".ljust(30, b"\0")
    after_end, after_nodes = walk(result, root)
    assert after_end == end and len(after_nodes) == len(nodes)
    assert len(original) == len(result)
    allowed = set(range(61, 91))
    for offset in replacements:
        allowed.update(range(offset, offset + 4))
    assert all(a == b or i in allowed for i, (a, b) in enumerate(zip(original, result)))
    # Exclusive create prevents accidental replacement of another fixture/save.
    with output.open("xb") as stream:
        stream.write(result)
    assert source.read_bytes() == original
    messages = dict(re.findall(rb"\{(\d+)\}\{[^}]*\}\{([^}]*)\}",
                              read("text\\english\\game\\pro_item.msg")))
    name = messages[str(integer(proto, 4)).encode()].decode("cp1251")
    print(f"Player offset {root}; {len(nodes) - 1} inventory objects verified")
    print(f"Copy only: weapon PID {old_pid} -> {target_pid}: {name}")
    print(f"Loaded ammo: {capacity}, PID {ammo_pid}")
    print("Source SHA256:", hashlib.sha256(original).hexdigest())
    print("Fixture SHA256:", hashlib.sha256(result).hexdigest())


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("game", type=Path)
    args = parser.parse_args()
    make_fixture(args.source, args.output, args.game)
