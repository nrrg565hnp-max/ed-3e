"""Strip the negative effects from the ten unique bows.

Same rule as the axes, swords and maces:
  * a power whose name ends with `_CURSE` is removed,
  * `SETDUR` is removed when it lowers durability below the base item's value: Bow of the Dead's
    30 is low on a Composite Bow (base 45), so it goes. Fleshstinger uses `DUR` (a percentage
    bonus, 35 -> 37), which is positive and stays.
"""

import io

PATH = r"D:\dx-mod\assets\txtdata\items\unique_itemdat.tsv"
BOW_BASES = {"SHORTBOW", "LONGBOW", "COMPBOW", "HUNTBOW", "BATTLEBOW", "WARBOW"}


def main():
    raw = io.open(PATH, encoding="utf-8", newline="").read()
    newline = "\r\n" if "\r\n" in raw else "\n"
    out = []
    changed = []
    for line in raw.split(newline):
        if not line.strip():
            continue
        fields = line.split("\t")
        if fields[2] not in BOW_BASES:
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
            if power.endswith("_CURSE") or power == "SETDUR":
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
