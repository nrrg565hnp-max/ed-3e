"""Armor cleanup: match the wiki's Scavenger Carapace armor range and drop the other negatives.

* Scavenger Carapace: the Breast Plate rolls 20-24 AC (items.cpp:3229). The wiki lists the unique's
  armor as 6-10, so the flat penalty becomes `AC_CURSE 14` (20-24 minus 14 = 6-10) instead of 30.
* Other armor uniques: every `*_CURSE` power is removed (Leather of Aut -5 magic, The Gladiator's
  Bane -3 all attributes, Nightscape -40% light radius).
"""

import io

PATH = r"D:\dx-mod\assets\txtdata\items\unique_itemdat.tsv"
ARMOR_BASES = {"CLOAK", "RAGS", "LEATHARMOR", "ROBE", "STUDARMOR", "CHAINMAIL", "BREASTPLATE",
               "ARMOFVAL", "CAPE", "PLATEMAIL", "FULLPLATE", "LEATHARMOR"}
SPECIAL = {"Scavenger Carapace": ("AC_CURSE", "14", "14")}


def main():
    raw = io.open(PATH, encoding="utf-8", newline="").read()
    newline = "\r\n" if "\r\n" in raw else "\n"
    out = []
    changed = []
    for line in raw.split(newline):
        if not line.strip():
            continue
        fields = line.split("\t")
        if fields[2] not in ARMOR_BASES:
            out.append(line)
            continue
        name = fields[0]
        powers = []
        for i in range(6):
            power = fields[5 + i * 3]
            if not power:
                continue
            powers.append([power, fields[6 + i * 3], fields[7 + i * 3]])
        before = " ".join("%s(%s,%s)" % tuple(p) for p in powers)
        kept = []
        for power, v1, v2 in powers:
            if name in SPECIAL and power == SPECIAL[name][0]:
                kept.append([power, SPECIAL[name][1], SPECIAL[name][2]])
                continue
            if power.endswith("_CURSE"):
                continue
            kept.append([power, v1, v2])
        flat = []
        for power, v1, v2 in kept:
            flat.extend([power, v1, v2])
        while len(flat) < 18:
            flat.append("")
        out.append("\t".join(fields[0:5] + flat))
        changed.append((name, before, " ".join("%s(%s,%s)" % tuple(p) for p in kept)))
    io.open(PATH, "w", encoding="utf-8", newline="").write(newline.join(out) + newline)
    for name, before, after in changed:
        print("%-22s\n   before: %s\n   after : %s" % (name, before, after))
    print("rows:", len(out) - 1)


main()
