"""Undo the Hellfire rows: the D1 unique table must stay D1-only.

The previous change was wrong: `Bovine Plate` is a Hellfire-only unique (it exists only in
`mods/hf/txtdata/items/unique_itemdat.tsv`, and the Jersey/cow farmer quest is Hellfire content).
This script removes that row again, removes the appended `Lightforge` row and its enum entry, and
fixes the real problem instead: upstream's D1 `Lightforge` row points at the base item `LGTFORGE`,
which no D1 item uses. The wiki lists the Lightforge as a Mace, so its base becomes `MACE` and it
keeps its original slot (index 9).
"""

import io

TSV = r"D:\dx-mod\assets\txtdata\items\unique_itemdat.tsv"
HEADER = r"D:\dx-mod\Source\items.h"

raw = io.open(TSV, encoding="utf-8", newline="").read()
newline = "\r\n" if "\r\n" in raw else "\n"
lines = [line for line in raw.split(newline) if line.strip()]

out = []
for line in lines:
    name = line.split("\t")[0]
    if name in ("Bovine Plate", "Lightforge") and line.split("\t")[2] in ("BOVINE", "MACE"):
        # Drop the two Hellfire-mixing additions; the original Lightforge row (base LGTFORGE)
        # is kept and patched below.
        print("drop:", line.split("\t")[0], "base", line.split("\t")[2])
        continue
    out.append(line)

# Fix the original Lightforge row: base LGTFORGE -> MACE.
for index, line in enumerate(out):
    fields = line.split("\t")
    if fields[0] == "Lightforge" and fields[2] == "LGTFORGE":
        fields[2] = "MACE"
        out[index] = "\t".join(fields)
        print("patched Lightforge base -> MACE (row", index - 1, ")")

io.open(TSV, "w", encoding="utf-8", newline="").write(newline.join(out) + newline)
print("rows:", len(out) - 1)

header = io.open(HEADER, encoding="utf-8", newline="").read()
if "UITEM_LIGHTFORGE," in header:
    header = header.replace("\tUITEM_LIGHTFORGE," + ("\r\n" if "\r\n" in header else "\n"), "", 1)
    io.open(HEADER, "w", encoding="utf-8", newline="").write(header)
    print("removed UITEM_LIGHTFORGE from the enum")
