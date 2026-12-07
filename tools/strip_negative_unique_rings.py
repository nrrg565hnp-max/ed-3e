"""Ring and amulet cleanup.

* Constricting Ring: the life drain (`DRAINLIFE`) goes away and its "+75% all resist" drops to
  "+25% all resist" - the drain was the price for the 75, so without it the ring is rebalanced.
* Every other ring/amulet: the `*_CURSE` powers are removed (The Bleeder -10 life, The Bramble
  -2 all attributes, Ring of Regha -3 strength / -3 dexterity).
* Ring of Engagement is deliberately left alone (its `GETHIT 1-2` roll is intended).
"""

import io

PATH = r"D:\dx-mod\assets\txtdata\items\unique_itemdat.tsv"
BASES = {"RING", "TRING", "INFRARING", "OPTAMULET"}


def main():
    raw = io.open(PATH, encoding="utf-8", newline="").read()
    newline = "\r\n" if "\r\n" in raw else "\n"
    out = []
    changed = []
    for line in raw.split(newline):
        if not line.strip():
            continue
        fields = line.split("\t")
        if fields[2] not in BASES:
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
            if name == "Constricting Ring":
                if power == "DRAINLIFE":
                    continue
                if power == "ALLRES":
                    kept.append([power, "25", "25"])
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
        if before != " ".join("%s(%s,%s)" % tuple(p) for p in kept):
            changed.append((name, before, " ".join("%s(%s,%s)" % tuple(p) for p in kept)))
    io.open(PATH, "w", encoding="utf-8", newline="").write(newline.join(out) + newline)
    for name, before, after in changed:
        print("%-22s\n   before: %s\n   after : %s" % (name, before, after))
    print("rows:", len(out) - 1)


main()
