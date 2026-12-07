"""Shield cleanup: drop the negatives, and follow the wiki for Stormshield.

* Every `*_CURSE` and `SETDUR` power on the shield uniques is removed.
* Stormshield: the wiki card lists armor 40 / +10 strength / fast block / indestructible / (+4
  damage from enemies, which is a negative and goes too). Our upstream row carries an extra
  "Resist Lightning +50%" that the wiki does not list, so it is removed as well.
"""

import io

PATH = r"D:\dx-mod\assets\txtdata\items\unique_itemdat.tsv"
SHIELD_BASES = {"BUCKLER", "KITESHIELD", "SMALLSHIELD", "LARGESHIELD", "GOTHSHIELD", "TOWERSHIELD"}
DROP_EXTRA = {"Stormshield": {"LIGHTRES"}}


def main():
    raw = io.open(PATH, encoding="utf-8", newline="").read()
    newline = "\r\n" if "\r\n" in raw else "\n"
    out = []
    changed = []
    for line in raw.split(newline):
        if not line.strip():
            continue
        fields = line.split("\t")
        if fields[2] not in SHIELD_BASES:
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
        extra = DROP_EXTRA.get(name, set())
        kept = [[p, v1, v2] for p, v1, v2 in powers
                if not p.endswith("_CURSE") and p != "SETDUR" and p not in extra]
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
