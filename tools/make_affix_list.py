"""Generate the complete Diablo (non-Hellfire) prefix/suffix list for ed-3e.

Source data: assets/txtdata/items/item_prefixes.tsv and item_suffixes.tsv (the game's own
tables, loaded into `ItemPrefixes` / `ItemSuffixes`). Each row has an English name, an item
power, its value range, a minimum item level, the item types it can roll on and an alignment
(Any / Good / Evil).

The "useful" column of the table is exactly the good/bad split the design asks for:
  useful = true  -> the affix adds a stat (good),
  useful = false -> the affix takes a stat away (curse / bad).

None of the Hellfire-only powers (Doppelganger, Crystalline, Fireball, TripleDemonDamage,
AllResZero, MultipleArrows, RandomArrowVelocity) appear in the tables, so this is the original
Diablo 1 list without the expansion.

Writes docs/词缀表.md (readable, Chinese) and docs/affixes.csv (raw data for tooling).
"""

import io
import os

import polib

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
PREFIXES = os.path.join(ROOT, "assets", "txtdata", "items", "item_prefixes.tsv")
SUFFIXES = os.path.join(ROOT, "assets", "txtdata", "items", "item_suffixes.tsv")
PO = os.path.join(ROOT, "Translations", "zh_CN.po")
DOC = os.path.join(ROOT, "docs", "词缀表.md")
CSV = os.path.join(ROOT, "docs", "affixes.csv")

TYPE_NAMES = {
    "Weapon": "近战武器",
    "Bow": "弓",
    "Staff": "法杖",
    "Armor": "盔甲",
    "Shield": "盾牌",
    "Misc": "杂项",
}
ALIGN_NAMES = {"Any": "任意", "Good": "善良", "Evil": "邪恶"}


def to_hit_range(param):
    """Same mapping as CalculateToHitBonus() in Source/items.cpp."""
    table = {-50: (6, 10, -1), -25: (1, 5, -1), 20: (1, 5, 1), 36: (6, 10, 1), 51: (11, 15, 1), 66: (16, 20, 1)}
    low, high, sign = table.get(param, (0, 0, 1))
    if low == high:
        return ("+" if sign > 0 else "−") + str(low) + "%"
    return ("+" if sign > 0 else "−") + "%d-%d%%" % (low, high)


def range_text(v1, v2, suffix=""):
    if v1 == v2:
        return "%s%s" % (v1, suffix)
    return "%s-%s%s" % (v1, v2, suffix)


def effect_text(power, v1, v2):
    v1i = int(v1) if v1 else 0
    v2i = int(v2) if v2 else 0
    table = {
        "TOHIT": lambda: "命中率 +" + range_text(v1, v2, "%"),
        "TOHIT_CURSE": lambda: "命中率 −" + range_text(v1, v2, "%"),
        "DAMP": lambda: "伤害 +" + range_text(v1, v2, "%"),
        "DAMP_CURSE": lambda: "伤害 −" + range_text(v1, v2, "%"),
        "TOHIT_DAMP": lambda: "伤害 +" + range_text(v1, v2, "%") + "，命中 " + to_hit_range(v1i),
        "TOHIT_DAMP_CURSE": lambda: "伤害 −" + range_text(v1, v2, "%") + "，命中 " + to_hit_range(-v1i),
        "ACP": lambda: "护甲 +" + range_text(v1, v2, "%"),
        "ACP_CURSE": lambda: "护甲 −" + range_text(v1, v2, "%"),
        "FIRERES": lambda: "火抗 +" + range_text(v1, v2, "%"),
        "LIGHTRES": lambda: "电抗 +" + range_text(v1, v2, "%"),
        "MAGICRES": lambda: "魔抗 +" + range_text(v1, v2, "%"),
        "ALLRES": lambda: "全抗 +" + range_text(v1, v2, "%"),
        "SPLLVLADD": lambda: "法术等级 +" + str(v1i),
        "CHARGES": lambda: "充能次数 ×" + str(v1i),
        "FIREDAM": lambda: "火焰伤害 " + range_text(v1, v2),
        "LIGHTDAM": lambda: "闪电伤害 " + range_text(v1, v2),
        "MANA": lambda: "法力 +" + range_text(v1, v2),
        "MANA_CURSE": lambda: "法力 −" + range_text(v1, v2),
        "STR": lambda: "力量 +" + range_text(v1, v2),
        "STR_CURSE": lambda: "力量 −" + range_text(v1, v2),
        "DEX": lambda: "敏捷 +" + range_text(v1, v2),
        "DEX_CURSE": lambda: "敏捷 −" + range_text(v1, v2),
        "MAG": lambda: "魔法 +" + range_text(v1, v2),
        "MAG_CURSE": lambda: "魔法 −" + range_text(v1, v2),
        "VIT": lambda: "体力 +" + range_text(v1, v2),
        "VIT_CURSE": lambda: "体力 −" + range_text(v1, v2),
        "ATTRIBS": lambda: "全属性 +" + range_text(v1, v2),
        "ATTRIBS_CURSE": lambda: "全属性 −" + range_text(v1, v2),
        "GETHIT": lambda: "受到伤害 −" + range_text(v1, v2),
        "GETHIT_CURSE": lambda: "受到伤害 +" + range_text(v1, v2),
        "LIFE": lambda: "生命 +" + range_text(v1, v2),
        "LIFE_CURSE": lambda: "生命 −" + range_text(v1, v2),
        "DUR": lambda: "耐久 +" + range_text(v1, v2, "%"),
        "DUR_CURSE": lambda: "耐久 −" + range_text(v1, v2, "%"),
        "INDESTRUCTIBLE": lambda: "无法破坏",
        "LIGHT": lambda: "光照范围 +" + str(v1i),
        "LIGHT_CURSE": lambda: "光照范围 −" + str(v1i),
        "FIRE_ARROWS": lambda: "火焰箭伤害 " + range_text(v1, v2),
        "LIGHT_ARROWS": lambda: "闪电箭伤害 " + range_text(v1, v2),
        "THORNS": lambda: "攻击者受到 " + range_text(v1, v2) + " 点伤害",
        "NOMANA": lambda: "最大法力归零（不能施法）",
        "KNOCKBACK": lambda: "击退敌人",
        "ABSHALFTRAP": lambda: "陷阱伤害减半",
        "STEALMANA": lambda: "偷取法力 " + str(v1i) + "%",
        "STEALLIFE": lambda: "偷取生命 " + str(v1i) + "%",
        "TARGAC": lambda: "降低敌人护甲 " + range_text(v1, v2),
        "DAMMOD": lambda: "伤害 +" + range_text(v1, v2, "%"),
        "FASTATTACK": lambda: "攻击速度：" + {1: "快速", 2: "更快", 3: "极速", 4: "最快"}.get(v1i, "?"),
        "FASTRECOVER": lambda: "打击恢复：" + {1: "快速", 2: "更快", 3: "最快"}.get(v1i, "?"),
        "FASTBLOCK": lambda: "快速格挡",
    }
    if power in table:
        return table[power]()
    return power + " " + range_text(v1, v2)


REMOVED_TSV = os.path.join(ROOT, "docs", "removed_curse_affixes.tsv")


def removed_rows():
    rows = [line.rstrip("\n").split("\t") for line in io.open(REMOVED_TSV, encoding="utf-8") if line.strip()]
    header = rows[0]
    return [dict(zip(header, row)) for row in rows[1:]]


def removed_effect(row):
    return effect_text(row["power"], row["power.value1"], row["power.value2"])


def load_rows(path):
    lines = [line.rstrip("\n").split("\t") for line in io.open(path, encoding="utf-8") if line.strip()]
    header = lines[0]
    return [dict(zip(header, line)) for line in lines[1:]]


def main():
    names = {}
    for entry in polib.pofile(PO):
        if entry.msgid:
            names[entry.msgid] = entry.msgstr

    prefixes = load_rows(PREFIXES)
    suffixes = load_rows(SUFFIXES)

    def chinese(name):
        return names.get(name) or names.get(name.lower()) or ""

    def types(text):
        return " / ".join(TYPE_NAMES.get(token, token) for token in text.split(","))

    def render(rows, kind):
        out = []
        header = "| 英文名 | 中文名 | 效果 | 数值 | 最低等级 | 可出类型 | 阵营 |" if kind == "prefix" else \
                 "| 英文名 | 中文名 | 效果 | 数值 | 最低等级 | 可出类型 | 阵营 |"
        out.append(header)
        out.append("|" + "---|" * 7)
        for row in rows:
            power = row["power"]
            v1 = row["power.value1"]
            v2 = row["power.value2"]
            out.append("| %s | %s | %s | %s | %s | %s | %s |" % (
                row["name"], chinese(row["name"]), effect_text(power, v1, v2),
                (v1 + "–" + v2) if v1 != v2 else v1,
                row["minLevel"], types(row["itemTypes"]), ALIGN_NAMES.get(row["alignment"], row["alignment"])))
        return out

    good_prefixes = [r for r in prefixes if r["useful"] == "true"]
    bad_prefixes = [r for r in prefixes if r["useful"] != "true"]
    good_suffixes = [r for r in suffixes if r["useful"] == "true"]
    bad_suffixes = [r for r in suffixes if r["useful"] != "true"]

    doc = []
    doc.append("# 一代（不含地狱火）全部前后缀")
    doc.append("")
    doc.append("数据来自游戏自己的词缀表（`assets/txtdata/items/item_prefixes.tsv` / `item_suffixes.tsv`），"
               "现在共 **%d 个前缀 + %d 个后缀**，全部是**加属性**的好词缀（差词缀已删除，见第二节）。"
               % (len(prefixes), len(suffixes)))
    doc.append("")
    doc.append("地狱火专属的 power（Doppelganger / Crystalline / Fireball / TripleDemonDamage / "
               "AllResZero / MultipleArrows / RandomArrowVelocity）在这些表里**一条都没有**，所以这份就是原版一代的完整表。")
    doc.append("")
    doc.append("统计：前缀 **%d**、后缀 **%d**。" % (len(prefixes), len(suffixes)))
    doc.append("")
    doc.append("说明：")
    doc.append("- **可出类型**：近战武器（剑/斧/棍棒）、弓、法杖、盔甲、盾牌、杂项（戒指/项链/其它）")
    doc.append("- **阵营**：任意 / 善良阵营角色（Good）/ 邪恶阵营角色（Evil）")
    doc.append("- 后缀在游戏里显示为「of XXX」（中文是「XXX 之」的前缀式写法），这里只列词本身")
    doc.append("- 「数值」是 `power.value1–value2`，实际生成时在这个范围内随机")
    doc.append("- 中文名取自游戏的中文翻译（`Translations/zh_CN.po`），也就是游戏里实际显示的字样；"
               "个别词条复用了法术/物品的译名（例如 Lightning 前缀显示为「闪电术」、Gold 前缀显示为「金币」），这里照抄游戏显示")
    doc.append("")
    doc.append("## 一、现有词缀（全部加属性）")
    doc.append("")
    doc.append("### 1.1 前缀（%d 个）" % len(prefixes))
    doc.append("")
    doc.extend(render(prefixes, "prefix"))
    doc.append("")
    doc.append("### 1.2 后缀（%d 个）" % len(suffixes))
    doc.append("")
    doc.extend(render(suffixes, "suffix"))
    doc.append("")
    doc.append("## 二、差词缀（减属性 / 诅咒）：已全部删除")
    doc.append("")
    doc.append("2026-12-06 按需求把 30 条差词缀从 `item_prefixes.tsv` / `item_suffixes.tsv` 里**整行删掉**了，"
               "新掉落的物品不可能再带它们。原版表里的 `Sharp`（TOHIT_DAMP：加伤害和少量命中）虽然 `useful` 标成 false，"
               "但效果是**加属性**，所以保留。")
    doc.append("")
    doc.append("| 表 | 英文名 | power | 删掉的效果 |")
    doc.append("|---|---|---|---|")
    for row in removed_rows():
        doc.append("| %s | %s | %s | %s |" % (row["table"].replace("item_prefixes.tsv", "前缀").replace("item_suffixes.tsv", "后缀"),
                                               row["name"], row["power"], removed_effect(row)))
    doc.append("")
    doc.append("存档兼容：物品存的是词缀的 power（`_iPrePower` / `_iSufPower`）和已经算好的数值，名字也早就写进 "
               "`_iIName`，表里没有按位置索引，所以老存档里已有的诅咒装备照样保留名字和属性。")
    doc.append("")
    io.open(DOC, "w", encoding="utf-8", newline="").write("\n".join(doc) + "\n")
    print("wrote", DOC, "(%d prefixes, %d suffixes)" % (len(prefixes), len(suffixes)))

    csv = ["kind,name,name_zh,effect,value1,value2,minLevel,itemTypes,alignment,useful"]
    for kind, rows in (("prefix", prefixes), ("suffix", suffixes)):
        for row in rows:
            csv.append(",".join([
                kind, row["name"], chinese(row["name"]),
                effect_text(row["power"], row["power.value1"], row["power.value2"]).replace(",", "；"),
                row["power.value1"], row["power.value2"], row["minLevel"], row["itemTypes"],
                row["alignment"], row["useful"]]))
    io.open(CSV, "w", encoding="utf-8", newline="").write("\n".join(csv) + "\n")
    print("wrote", CSV)


main()
