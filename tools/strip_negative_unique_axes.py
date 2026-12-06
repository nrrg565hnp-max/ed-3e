"""Rewrite the ten unique axes without their negative effects (Wiki values, user's list).

The Butcher's Cleaver : +10 Strength, unusual item damage 4-24
The Mangler           : +200% damage
Sharp Beak            : +20 life
Bloodslayer           : +100% damage, +200% damage vs. demons
The Celestial Axe     : no strength requirement, +15 to hit, +15 life
Wicked Axe            : +30 to hit, +10 dexterity, -1..-6 damage from enemies, indestructible
Stonecleaver          : +30 life, +20 to hit, +50% damage, +40% lightning resistance
Aguinara's Hatchet    : +1 spell level, +10 magic, +75% magic resistance
Hellslayer            : +8 strength, +8 vitality, +25 life, +100% damage
Messerschmidt's Reaver: +5 all attributes, +15 damage, +200% damage, 2-12 fire damage
"""

import io

PATH = r"D:\dx-mod\assets\txtdata\items\unique_itemdat.tsv"

# name -> [(power, value1, value2), ...]
PLANS = {
    "The Butcher's Cleaver": [("STR", "10", "10"), ("SETDAM", "4", "24")],
    "The Mangler": [("DAMP", "200", "200")],
    "Sharp Beak": [("LIFE", "20", "20")],
    "Bloodslayer": [("DAMP", "100", "100"), ("3XDAMVDEM", "", "")],
    "The Celestial Axe": [("NOMINSTR", "", ""), ("TOHIT", "15", "15"), ("LIFE", "15", "15")],
    "Wicked Axe": [("TOHIT", "30", "30"), ("DEX", "10", "10"), ("GETHIT", "1", "6"), ("INDESTRUCTIBLE", "", "")],
    "Stonecleaver": [("LIFE", "30", "30"), ("TOHIT", "20", "20"), ("DAMP", "50", "50"), ("LIGHTRES", "40", "40")],
    "Aguinara's Hatchet": [("SPLLVLADD", "1", "1"), ("MAG", "10", "10"), ("MAGICRES", "75", "75")],
    "Hellslayer": [("STR", "8", "8"), ("VIT", "8", "8"), ("DAMP", "100", "100"), ("LIFE", "25", "25")],
    "Messerschmidt's Reaver": [("DAMP", "200", "200"), ("DAMMOD", "15", "15"), ("ATTRIBS", "5", "5"), ("FIREDAM", "2", "12")],
}


def main():
    raw = io.open(PATH, encoding="utf-8", newline="").read()
    newline = "\r\n" if "\r\n" in raw else "\n"
    lines = raw.split(newline)
    out = []
    changed = 0
    for line in lines:
        if not line.strip():
            continue
        fields = line.split("\t")
        name = fields[0]
        if name not in PLANS:
            out.append(line)
            continue
        plan = PLANS[name]
        if len(plan) > 6:
            raise SystemExit("too many powers for " + name)
        head = fields[0:5]  # name, cursorGraphic, uniqueBaseItem, minLevel, value
        powers = []
        for power, v1, v2 in plan:
            powers.extend([power, v1, v2])
        while len(powers) < 18:
            powers.append("")
        row = head + powers
        out.append("\t".join(row))
        changed += 1
    io.open(PATH, "w", encoding="utf-8", newline="").write(newline.join(out) + newline)
    print("rewrote", changed, "rows")


main()
