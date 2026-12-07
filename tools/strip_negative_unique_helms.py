"""Strip the negative effects from the nine unique helmets.

Every `*_CURSE` power goes, and so does `SETDUR`. That second part also fixes the Thinking Cap:
its `SETDUR 1` pinned durability to 1, which is unplayable in this build because there are no
Hellfire oils to repair or improve it. Removing the power leaves the Skull Cap's own durability
(20), and the Overlord's Helm goes back to 30 (the Helm base).
"""

import io

PATH = r"D:\dx-mod\assets\txtdata\items\unique_itemdat.tsv"
HELM_BASES = {"HELM", "SKCROWN", "SKULLCAP", "HARCREST", "CROWN", "GREATHELM", "STEELVEIL"}


def main():
    raw = io.open(PATH, encoding="utf-8", newline="").read()
    newline = "\r\n" if "\r\n" in raw else "\n"
    out = []
    changed = []
    for line in raw.split(newline):
        if not line.strip():
            continue
        fields = line.split("\t")
        if fields[2] not in HELM_BASES:
            out.append(line)
            continue
        powers = []
        for i in range(6):
            power = fields[5 + i * 3]
            if not power:
                continue
            powers.append([power, fields[6 + i * 3], fields[7 + i * 3]])
        before = " ".join("%s(%s,%s)" % tuple(p) for p in powers)
        kept = [[p, v1, v2] for p, v1, v2 in powers if not p.endswith("_CURSE") and p != "SETDUR"]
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
