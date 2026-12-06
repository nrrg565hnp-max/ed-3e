"""Remove every cursed ("差") affix from the two affix tables.

A cursed affix is one whose effect takes stats away: its power is one of the `_CURSE` powers
(TOHIT_CURSE, DAMP_CURSE, TOHIT_DAMP_CURSE, ACP_CURSE, MANA_CURSE, GETHIT_CURSE, STR_CURSE,
DEX_CURSE, MAG_CURSE, VIT_CURSE, ATTRIBS_CURSE, LIFE_CURSE, DUR_CURSE, LIGHT_CURSE, AC_CURSE)
or NOMANA ("of corruption": maximum mana becomes 0). Those rows are deleted outright.

The tables' `useful` column is *not* used as the criterion: the retail data marks the good
"Sharp" prefix (TOHIT_DAMP: damage and a small to-hit bonus) as `useful = false`, and deleting
it would remove a beneficial affix. `Sharp` is kept.

Nothing indexes these tables by position:
  * an item stores the affix *power* (`_iPrePower` / `_iSufPower`) and its baked numbers,
  * the item's full name is stored in `_iIName` at creation time,
so existing saves keep their names and stats, and only new rolls are affected - they simply
cannot roll a cursed affix any more.

Usage: python remove_curse_affixes.py
"""

import io
import os

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)

TABLES = [
    os.path.join(ROOT, "assets", "txtdata", "items", "item_prefixes.tsv"),
    os.path.join(ROOT, "assets", "txtdata", "items", "item_suffixes.tsv"),
]

CURSED_POWERS = {"NOMANA"}


def is_cursed(power):
    return power in CURSED_POWERS or power.endswith("_CURSE")


def main():
    removed = []
    for path in TABLES:
        raw = io.open(path, encoding="utf-8", newline="").read()
        newline = "\r\n" if "\r\n" in raw else "\n"
        lines = raw.split(newline)
        header = lines[0].split("\t")
        power_column = header.index("power")
        kept = [lines[0]]
        for line in lines[1:]:
            if not line.strip():
                continue
            fields = line.split("\t")
            if is_cursed(fields[power_column].strip()):
                removed.append((os.path.basename(path), fields[0], fields[power_column]))
            else:
                kept.append(line)
        io.open(path, "w", encoding="utf-8", newline="").write(newline.join(kept) + newline)
        print("wrote", path, "with", len(kept) - 1, "rows")
    print("removed", len(removed), "cursed affixes:")
    for table, name, power in removed:
        print("  %-22s %-16s %s" % (table, name, power))


main()
