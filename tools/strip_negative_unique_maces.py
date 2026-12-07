"""Strip the negative effects from the ten unique maces.

Rule (same as the axes and the swords):
  * a power whose name ends with `_CURSE` is removed,
  * `SPLLVLADD` with a negative value is removed (Crackrust's -1 spell level),
  * `SETDUR` is only removed when it lowers durability below the base item's value: Baranar's
    Star's 60 is *high* durability on a Morning Star (base 40), so it stays.
"""

import io
import sys

PATH = r"D:\dx-mod\assets\txtdata\items\unique_itemdat.tsv"
MACE_BASES = {"MACE", "MAUL", "FLAIL", "MORNSTAR", "SPIKCLUB", "WARHAMMER", "CLUB"}


def main():
    raw = io.open(PATH, encoding="utf-8", newline="").read()
    newline = "\r\n" if "\r\n" in raw else "\n"
    out = []
    changed = []
    for line in raw.split(newline):
        if not line.strip():
            continue
        fields = line.split("\t")
        if fields[2] not in MACE_BASES:
            out.append(line)
            continue
        powers = []
        for i in range(6):
            power = fields[5 + i * 3]
            if not power:
                continue
            powers.append([power, fields[6 + i * 3], fields[7 + i * 3]])
        before = " ".join("%s(%s,%s)" % tuple(p) for p in powers)
        kept = []
        for power, v1, v2 in powers:
            if power.endswith("_CURSE"):
                continue
            if power == "SPLLVLADD" and v1.startswith("-"):
                continue
            kept.append([power, v1, v2])
        flat = []
        for power, v1, v2 in kept:
            flat.extend([power, v1, v2])
        while len(flat) < 18:
            flat.append("")
        out.append("\t".join(fields[0:5] + flat))
        changed.append((fields[0], before, " ".join("%s(%s,%s)" % tuple(p) for p in kept)))
    io.open(PATH, "w", encoding="utf-8", newline="").write(newline.join(out) + newline)
    for name, before, after in changed:
        print("%-22s\n   before: %s\n   after : %s" % (name, before, after))
    print("rows:", len(out) - 1)


main()
