"""Restore the Bovine Plate unique, add the Lightforge mace, and fix Schaefer's Hammer resist.

Context: the unique table was missing the Bovine Plate row, so the row that should sit at index 9
(what `UITEM_BOVINE` / the cow farmer's quest reward spawns) held the "Lightforge" data with a
base item (`LGTFORGE`) that no item uses. Deleting that row shifted every later unique by one and
left the enum out of sync with the table.

This script:
  * puts the Bovine Plate back at index 9 (base BOVINE, stats from the Hellfire data copy),
  * appends the Lightforge as a real Mace unique at the end of the table (plus its enum entry, so
    no existing index moves),
  * lowers Schaefer's Hammer lightning resistance from 80 to 75 (wiki value).
"""

import io

TSV = r"D:\dx-mod\assets\txtdata\items\unique_itemdat.tsv"
HEADER = r"D:\dx-mod\Source\items.h"

BOVINE = "\t".join([
    "Bovine Plate", "", "BOVINE", "1", "400",
    "SETAC", "150", "150", "INDESTRUCTIBLE", "", "", "LIGHT", "5", "5",
    "ALLRES", "30", "30", "MANA_CURSE", "50", "50", "SPLLVLADD", "-2", "-2",
])
LIGHTFORGE = "\t".join([
    "Lightforge", "", "MACE", "1", "26675",
    "ATTRIBS", "8", "8", "TOHIT", "25", "25", "DAMP", "150", "150",
    "FIREDAM", "10", "20", "LIGHT", "4", "4", "INDESTRUCTIBLE", "", "",
])

raw = io.open(TSV, encoding="utf-8", newline="").read()
newline = "\r\n" if "\r\n" in raw else "\n"
lines = [line for line in raw.split(newline) if line.strip()]
assert not any(line.startswith("Bovine Plate\t") for line in lines), "Bovine Plate already present"
assert not any(line.startswith("Lightforge\t") for line in lines), "Lightforge already present"

out = [lines[0]]
inserted_bovine = False
for line in lines[1:]:
    out.append(line)
    if not inserted_bovine and line.startswith("Griswold's Edge\t"):
        out.append(BOVINE)
        inserted_bovine = True
if not inserted_bovine:
    raise SystemExit("Griswold's Edge row not found")

# Schaefer's Hammer: lightning resistance 80 -> 75.
for index, line in enumerate(out):
    if not line.startswith("Schaefer's Hammer\t"):
        continue
    fields = line.split("\t")
    for power in range(6):
        if fields[5 + power * 3] == "LIGHTRES":
            print("Schaefer's LIGHTRES:", fields[6 + power * 3], "-> 75")
            fields[6 + power * 3] = fields[7 + power * 3] = "75"
    out[index] = "\t".join(fields)

out.append(LIGHTFORGE)
io.open(TSV, "w", encoding="utf-8", newline="").write(newline.join(out) + newline)
print("rows:", len(out) - 1)

header = io.open(HEADER, encoding="utf-8", newline="").read()
header_newline = "\r\n" if "\r\n" in header else "\n"
if "UITEM_LIGHTFORGE," not in header:
    anchor = "\tUITEM_ENGAGE," + header_newline
    if anchor not in header:
        raise SystemExit("UITEM_ENGAGE anchor not found")
    header = header.replace(anchor, anchor + "\tUITEM_LIGHTFORGE," + header_newline, 1)
    io.open(HEADER, "w", encoding="utf-8", newline="").write(header)
    print("added UITEM_LIGHTFORGE to the enum")
