"""Read-only audit of item names with the actual font101 from a Fallout DAT."""
from pathlib import Path
import argparse
import re
import struct
import zlib


class Dat:
    def __init__(self, path):
        self.path = path
        with path.open("rb") as stream:
            stream.seek(0, 2)
            size = stream.tell()
            stream.seek(-8, 2)
            tree, total = struct.unpack("<II", stream.read(8))
            self.base = size - total
            stream.seek(size - tree - 8)
            data = stream.read(tree)
        self.entries = {}
        offset = 4
        for _ in range(struct.unpack_from("<I", data)[0]):
            length = struct.unpack_from("<I", data, offset)[0]
            offset += 4
            name = data[offset:offset + length].decode("cp1251").lower()
            offset += length
            self.entries[name] = struct.unpack_from("<BIII", data, offset)
            offset += 13

    def read(self, name):
        compressed, size, packed, offset = self.entries[name.lower()]
        with self.path.open("rb") as stream:
            stream.seek(self.base + offset)
            data = stream.read(packed if compressed else size)
        return zlib.decompress(data) if compressed else data


def audit(root):
    dat = Dat(root / "master.dat")

    def read(name):
        loose = root / "data" / Path(name.replace("\\", "/"))
        return loose.read_bytes() if loose.exists() else dat.read(name)

    font = read("font1.aaf")
    height, spacing, space, line_spacing = struct.unpack_from(">4H", font, 4)
    widths = [struct.unpack_from(">H", font, 12 + i * 8)[0] for i in range(256)]

    def measure(text):
        return sum((space if ch == 32 else widths[ch]) + spacing for ch in text.encode("cp1251", errors="replace"))

    messages = {int(key): value.decode("cp1251") for key, value in re.findall(
        rb"\{(\d+)\}\{[^}]*\}\{([^}]*)\}", read("text\\english\\game\\pro_item.msg"))}
    names = []
    weapons = []
    for path in dat.entries:
        if not path.startswith("proto\\items\\") or not path.endswith(".pro"):
            continue
        proto = read(path)
        if len(proto) < 57:
            continue
        fields = struct.unpack_from(">14i", proto)
        pid, message = fields[0:2]
        item_type, weight, cost = fields[8], fields[11], fields[12]
        name = messages.get(message, "")
        if not name:
            continue
        names.append((measure(name), pid, name))
        if item_type == 3 and len(proto) >= 121:
            capacity = struct.unpack_from(">i", proto, 57 + 15 * 4)[0]
            line = f"РУКА 1: {name} | ВЕС {weight} | ${cost} | ${cost // weight if weight > 0 else 0}/ФУНТ | ПАТРОНЫ: {capacity}/{capacity}"
            weapons.append((measure(line), pid, name, line))

    result = [f"Font101: height={height}, line spacing={line_spacing}, total={height + line_spacing}px.",
              f"Deck item-info text area: 574 - 28 = 546px; fixed display height 40px.",
              f"Audited {len(names)} named item prototypes, {len(weapons)} weapons from this installed EV.",
              "Uses base prototype prices/weights/full magazine, not every runtime modifier or stack quantity.",
              "Current text/english folder is Russian CP1251; other localizations/mod versions are not certified by this audit.",
              "", "Longest weapon info lines:"]
    for pixels, pid, name, line in sorted(weapons, reverse=True)[:8]:
        result.append(f"{pixels}px, pid {pid}: {line}")
    result.append(f"Weapon base info lines exceeding 546px: {sum(w > 546 for w, *_ in weapons)}")
    result.extend(["", "Longest item names:"])
    for pixels, pid, name in sorted(names, reverse=True)[:6]:
        result.append(f"{pixels}px, pid {pid}: {name}")
    lst = read("art\\intrface\\intrface.lst").decode("cp1251").splitlines()
    for index in [119, 120, 121]:
        name = lst[index].split(";")[0].split(",")[0].strip()
        frm = read("art\\intrface\\" + name)
        result.append(f"Skilldex art {index} {name}: first frame {struct.unpack_from('>HH', frm, 62)}")
    return "\n".join(result) + "\n"


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--game-root", type=Path, required=True)
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    report = audit(args.game_root)
    if args.output:
        args.output.write_text(report, encoding="utf-8")
    print(report)
