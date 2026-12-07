"""Read-only audit: does any Diablo 1 unique/affix still carry Hellfire content?

Facts this relies on:
  * `AllItemsList` is built in `itemdat.tsv` row order; `LoadItemDatFromFile()` skips the `id`
    column, so a row's *position* is its `_item_indexes` value. The `id` column is a label only.
  * `IsItemAvailable()` (items.cpp:2414) blocks whole id ranges when Hellfire is off.
  * `item_effect_type` is split at `IPL_LASTDIABLO`: everything after it is Hellfire-only.
  * `mods/hf/txtdata` holds the Hellfire tables; uniques there are not in the D1 table.

Prints a per-item report for the ten axes, seventeen swords and ten maces, then the affix summary.
"""

import io
import re
import subprocess
import sys

sys.stdout = io.TextIOWrapper(sys.stdout.buffer, encoding="utf-8", errors="replace")
ROOT = r"D:\dx-mod"


def read(rel):
    return io.open(ROOT + "\\" + rel, encoding="utf-8", newline="").read()


def git_show(rev, rel):
    out = subprocess.run(["git", "show", rev + ":" + rel], cwd=ROOT, capture_output=True)
    return out.stdout.decode("utf-8") if out.returncode == 0 else ""


def rows(text):
    lines = [l.split("\t") for l in text.splitlines() if l.strip()]
    header = lines[0]
    return [dict(zip(header, line)) for line in lines[1:]]


# --- power enum: name -> value, and the Diablo 1 / Hellfire split ----------------------
header_text = read(r"Source\tables\itemdat.h")
start = header_text.index("enum item_effect_type")
block = header_text[start:header_text.index("};", start)]
# The enum assigns explicit values at several points (IPL_MULT_ARROWS = 41, ...). Parse the
# real numbers instead of the position in the list.
power_index = {}
next_value = 0
for line in block.splitlines():
    match = re.match(r"\s*(IPL_[A-Z_0-9]+)\s*(?:=\s*([A-Za-z_0-9]+))?,?\s*(?:/\*.*)?$", line)
    if not match:
        continue
    name, explicit = match.group(1), match.group(2)
    if explicit is not None:
        if explicit.isdigit():
            value = int(explicit)
        else:
            value = power_index.get(explicit, next_value)
        next_value = value
    power_index[name] = next_value
    next_value += 1
last_diablo = power_index["IPL_LASTDIABLO"]
print("powers:", len(power_index), "| IPL_LASTDIABLO =", last_diablo)


def power_value(name):
    return power_index.get("IPL_" + name)


# --- item table: row position is the item index ----------------------------------------
items = rows(read(r"assets\txtdata\items\itemdat.tsv"))
first_index_of_id = {}
for index, row in enumerate(items):
    first_index_of_id.setdefault(row["id"], index)
    # The first row with a given id owns that index; later rows with the same id are variants.

HF_EXCLUSIVE_NAMES = {
    "Blacksmith Oil", "Oil of Accuracy", "Oil of Sharpness", "Oil", "Oil of Mastery",
    "Bovine Plate", "Brown Suit", "Grey Suit", "Auric Amulet", "Rune Bomb", "Theodore",
    "Rune of Fire", "Rune of Lightning", "Greater Rune of Fire", "Greater Rune of Lightning",
    "Rune of Stone", "Scroll of Search",
}


def item_index_range_hf():
    oil = first_index_of_id.get("IDI_OIL")
    grey = first_index_of_id.get("IDI_GREYSUIT")
    return oil, grey


OIL, GREY = item_index_range_hf()


def availability(index):
    if index is None:
        return "not in item table"
    if OIL is not None and GREY is not None and OIL <= index <= GREY:
        return "blocked range (Hellfire items)"
    if 83 <= index <= 86 or index == 92 or 161 <= index <= 165:
        return "blocked range (oils/runes/scroll)"
    if index == first_index_of_id.get("IDI_LGTFORGE"):
        return "blocked (Bovine Plate)"
    return "ok"


base_to_row = {}
for index, row in enumerate(items):
    base = row["uniqueBaseItem"]
    if base in ("NONE", ""):
        continue
    base_to_row.setdefault(base, (index, row["name"]))

# --- unique tables ---------------------------------------------------------------------
current = rows(read(r"assets\txtdata\items\unique_itemdat.tsv"))
baseline = rows(git_show("c60833a", "assets/txtdata/items/unique_itemdat.tsv"))
hf = rows(git_show("c60833a", "mods/hf/txtdata/items/unique_itemdat.tsv"))
hf_only_names = {row["name"] for row in hf} - {row["name"] for row in baseline}
baseline_by_name = {row["name"]: row for row in baseline}
print("current uniques:", len(current), "| baseline:", len(baseline), "| HF-only names:", len(hf_only_names))

AXE = {"CLEAVER", "LARGEAXE", "BROADAXE", "BATTLEAXE", "GREATAXE", "SMALLAXE"}
SWORD = {"DAGGER", "SABRE", "FALCHION", "BROADSWR", "LONGSWR", "SCIMITAR", "CLAYMORE",
         "TWOHANDSWR", "GREATSWR", "BASTARDSWR", "GRISWOLD", "SMALLSWR"}
MACE = {"MACE", "MAUL", "FLAIL", "MORNSTAR", "SPIKCLUB", "WARHAMMER", "CLUB"}


def audit(title, bases):
    print()
    print("=" * 104)
    print(title)
    total = 0
    bad = 0
    for row in current:
        if row["uniqueBaseItem"] not in bases:
            continue
        total += 1
        name = row["name"]
        problems = []
        if name in hf_only_names:
            problems.append("HELLFIRE-ONLY NAME")
        base = row["uniqueBaseItem"]
        found = base_to_row.get(base)
        if found is None:
            problems.append("BASE NOT IN ITEM TABLE")
            index, base_name = None, "-"
        else:
            index, base_name = found
            state = availability(index)
            if state != "ok":
                problems.append("base " + state)
            if base_name in HF_EXCLUSIVE_NAMES:
                problems.append("base item is a Hellfire item")
        powers = []
        for i in range(6):
            power = row["power%d" % i]
            if not power:
                continue
            powers.append(power)
            value = power_value(power)
            if value is None:
                problems.append("UNKNOWN POWER " + power)
            elif value > last_diablo:
                problems.append("HELLFIRE POWER " + power)
        before = baseline_by_name.get(name)
        changed = []
        if before is not None:
            for key in before:
                if key != "name" and before.get(key, "") != row.get(key, ""):
                    changed.append(key)
        if problems:
            bad += 1
        print("%-25s base=%-10s item#%-3s %-7s %s" % (
            name, base, index if index is not None else "-",
            "OK" if not problems else "PROBLEM", " ".join(powers)))
        if problems:
            print("      !! " + "; ".join(sorted(set(problems))))
        if changed:
            print("      changed vs upstream:", len(changed), "columns (" + changed[0] + "...)")
    print("  ->", total, "items,", bad, "with problems")


audit("AXES", AXE)
audit("SWORDS", SWORD)
audit("MACES", MACE)

# --- whole unique table -----------------------------------------------------------------
print()
print("=" * 104)
print("WHOLE UNIQUE TABLE")
orphans = [row["name"] for row in current if row["uniqueBaseItem"] not in base_to_row]
hf_names_present = [row["name"] for row in current if row["name"] in hf_only_names]
base_removed = {row["name"] for row in baseline} - {row["name"] for row in current}
base_added = {row["name"] for row in current} - {row["name"] for row in baseline}
print("orphan bases:", orphans or "-")
print("Hellfire-only names present:", hf_names_present or "-")
print("removed vs upstream:", sorted(base_removed) or "-")
print("added vs upstream:", sorted(base_added) or "-")

# --- affix tables -----------------------------------------------------------------------
print()
print("=" * 104)
print("AFFIX TABLES")
hf_prefix = {row["name"] for row in rows(git_show("c60833a", "mods/hf/txtdata/items/item_prefixes.tsv"))}
hf_suffix = {row["name"] for row in rows(git_show("c60833a", "mods/hf/txtdata/items/item_suffixes.tsv"))}
base_prefix = {row["name"] for row in rows(git_show("c60833a", "assets/txtdata/items/item_prefixes.tsv"))}
base_suffix = {row["name"] for row in rows(git_show("c60833a", "assets/txtdata/items/item_suffixes.tsv"))}
for label, rel, hf_names, base_names in (
        ("prefixes", r"assets\txtdata\items\item_prefixes.tsv", hf_prefix, base_prefix),
        ("suffixes", r"assets\txtdata\items\item_suffixes.tsv", hf_suffix, base_suffix)):
    table = rows(read(rel))
    names = {row["name"] for row in table}
    hf_only = (hf_names - base_names) & names
    bad_power = sorted({row["power"] for row in table
                        if power_value(row["power"]) is not None
                        and power_value(row["power"]) > last_diablo})
    missing = sorted(base_names - names)
    print("%-9s rows=%-3d added=%s hf-only-names=%s hf-powers=%s removed=%d" % (
        label, len(table), sorted(names - base_names) or "-", sorted(hf_only) or "-",
        bad_power or "-", len(missing)))
    if missing:
        print("          removed: " + ", ".join(missing))
