"""Strip the negative effects from the 17 unique swords (and set Inferno's fire resist to 75).

Rules, applied only to the sword bases:
  * a power whose name ends with `_CURSE` is removed,
  * `SETDUR` (the "low durability" lines: Black Razor 5, Ice Shank 15) is removed as well,
  * Inferno's `FIRERES` drops from 80 to 75,
  * every other (positive) power keeps its value and order.
"""

import io
import sys

PATH = r"D:\dx-mod\assets\txtdata\items\unique_itemdat.tsv"
SWORD_BASES = {
    "DAGGER", "SABRE", "FALCHION", "BROADSWR", "LONGSWR", "SCIMITAR", "CLAYMORE",
    "TWOHANDSWR", "GREATSWR", "BASTARDSWR", "GRISWOLD", "SMALLSWR",
}


def main():
    raw = io.open(PATH, encoding="utf-8", newline="").read()
    newline = "\r\n" if "\r\n" in raw else "\n"
    out = []
    changed = []
    for line in raw.split(newline):
        if not line.strip():
            continue
        fields = line.split("\t")
        if fields[2] not in SWORD_BASES:
            out.append(line)
            continue
        powers = []
        for i in range(6):
            power = fields[5 + i * 3]
            if not power:
                continue
            v1 = fields[6 + i * 3]
            v2 = fields[7 + i * 3]
            powers.append([power, v1, v2])
        before = " ".join("%s(%s,%s)" % tuple(p) for p in powers)
        kept = []
        for power, v1, v2 in powers:
            if power.endswith("_CURSE") or power == "SETDUR":
                continue
            if fields[0] == "Inferno" and power == "FIRERES":
                v1 = v2 = "75"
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
        print("%-26s\n   before: %s\n   after : %s" % (name, before, after))
    print("rows:", len(out) - 1)


main()
