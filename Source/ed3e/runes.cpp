/**
 * @file runes.cpp
 *
 * ed-3e runes: the effect table and the drop table, see runes.hpp.
 */
#include "ed3e/runes.hpp"

#include <algorithm>
#include <cstdint>

#include "diablo.h"
#include "ed3e/expansion.hpp"
#include "ed3e/progress.hpp"
#include "ed3e/sockets.hpp"
#include "engine/random.hpp"
#include "items.h"
#include "levels/gendung_defs.hpp"
#include "player.h"
#include "spells.h"
#include "tables/itemdat.h"

namespace devilution {
namespace {

/** Drop chances are in basis points of one kill (100 = 1%). */
constexpr int BasisPointsPerPercent = 100;

/** Tier weights are in permille, one row per difficulty (normal, nightmare, hell). */
constexpr int TierWeights[3][RuneTierCount] = {
	// Ar..Om, Vor..Zur, Tharn..Myrren
	{ 900, 100, 0 },
	{ 650, 320, 30 },
	{ 380, 480, 140 },
};

int DifficultyIndex(_difficulty difficulty)
{
	switch (difficulty) {
	case DIFF_NIGHTMARE:
		return 1;
	case DIFF_HELL:
		return 2;
	default:
		return 0;
	}
}

/**
 * @brief How far the monster is into the level range of its difficulty, 0..1000.
 *
 * The design table gives a range per difficulty, so the low end applies to the monsters at the
 * start of that difficulty and the high end to the deepest ones.
 */
int ProgressInDifficulty(const Monster &monster, _difficulty difficulty)
{
	constexpr int RangeStart = 1;
	constexpr int RangeEnd = 24;
	const int level = static_cast<int>(monster.level(difficulty));
	const int clamped = std::clamp(level, RangeStart, RangeEnd);
	return (clamped - RangeStart) * 1000 / (RangeEnd - RangeStart);
}

/** @brief Item type masks of the "equipment type" column of the rune word table. */
constexpr uint16_t MeleeWeaponTypes = (1U << static_cast<int>(ItemType::Sword)) | (1U << static_cast<int>(ItemType::Axe))
    | (1U << static_cast<int>(ItemType::Mace));
constexpr uint16_t BowTypes = 1U << static_cast<int>(ItemType::Bow);
constexpr uint16_t StaffTypes = 1U << static_cast<int>(ItemType::Staff);
constexpr uint16_t ArmourTypes = (1U << static_cast<int>(ItemType::LightArmor))
    | (1U << static_cast<int>(ItemType::MediumArmor)) | (1U << static_cast<int>(ItemType::HeavyArmor));
constexpr uint16_t HelmTypes = 1U << static_cast<int>(ItemType::Helm);
constexpr uint16_t ShieldTypes = 1U << static_cast<int>(ItemType::Shield);

/** @brief One rune word of the design table in `符文之语.xlsx`. */
struct RuneWord {
	/** The item name the finished piece takes. */
	const char *name;
	/** Number of sockets the item must have; the runes are stored in socket order. */
	uint8_t runeCount;
	/** The runes, in the order they have to be inserted. */
	uint8_t runes[3];
	/** Item types the word works on. */
	uint16_t allowedTypes;
	/** What the finished word adds on top of the individual runes. */
	RuneBonus bonus;
};

/**
 * Runes by index: 0 Ar, 1 En, 2 Is, 3 Om, 4 Vor, 5 Ren, 6 Kael, 7 Zur, 8 Tharn, 9 Velm,
 * 10 Zorak, 11 Myrren. The order inside `runes` is the order the player has to insert them.
 *
 * The designators are written in RuneBonus declaration order, which C++20 requires.
 */
constexpr RuneWord RuneWords[] = {
	// 名字, 孔数, 顺序, 装备类型, 效果
	{ "断罪", 2, { 1, 0, 0 }, MeleeWeaponTypes,
	    { .lightRadius = 2, .toHit = 100, .weaponEffect = ItemSpecialEffect::Knockback } },
	{ "荣锋", 3, { 6, 3, 1 }, MeleeWeaponTypes,
	    { .toHit = 50, .damagePercent = 100, .strength = 10, .indestructible = true } },
	{ "蚀骨", 3, { 8, 10, 2 }, MeleeWeaponTypes,
	    { .toHit = -10, .undeadDamagePercent = 150, .stealLifePercent = 7, .weaponEffect = ItemSpecialEffect::FasterAttack } },
	{ "疾风", 2, { 1, 1, 0 }, BowTypes,
	    { .toHit = 100, .weaponEffect = ItemSpecialEffect::QuickAttack } },
	{ "准羽", 3, { 1, 6, 3 }, BowTypes,
	    { .toHit = 150, .durability = 50, .strength = 8, .weaponEffect = ItemSpecialEffect::Knockback } },
	{ "猎影", 3, { 8, 1, 11 }, BowTypes,
	    { .toHit = 75, .demonDamagePercent = 100, .allAttributes = 10, .weaponEffect = ItemSpecialEffect::FasterAttack } },
	{ "雷纹", 2, { 3, 0, 0 }, StaffTypes,
	    { .lightRadius = 2, .durability = 50, .lightningMin = 1, .lightningMax = 10 } },
	{ "梦呓", 3, { 6, 3, 7 }, StaffTypes,
	    { .spellLevels = 2, .strength = 10, .indestructible = true } },
	{ "回响", 3, { 11, 7, 5 }, StaffTypes,
	    { .charges = 5, .spellLevels = 2, .magic = 20, .allAttributes = 10 } },
	{ "铁壁", 2, { 1, 2, 0 }, ArmourTypes,
	    { .armorClass = 10, .damageTaken = -2, .durability = 10 } },
	{ "磐石", 3, { 4, 8, 2 }, ArmourTypes,
	    { .damageTaken = -2, .indestructible = true, .otherEffect = ItemSpecialEffect::FastBlock | ItemSpecialEffect::FasterHitRecovery } },
	{ "雄心", 3, { 10, 11, 6 }, ArmourTypes,
	    { .life = 100, .dexterity = 10, .vitality = 10, .allResist = 10 } },
	{ "晨曦", 2, { 0, 1, 0 }, HelmTypes,
	    { .lightRadius = 2, .armorClass = 10, .dexterity = 5 } },
	{ "洞悉", 2, { 5, 0, 0 }, HelmTypes,
	    { .lightRadius = 2, .life = 20, .otherEffect = ItemSpecialEffect::HalfTrapDamage } },
	{ "守望", 2, { 8, 7, 0 }, HelmTypes,
	    { .indestructible = true, .otherEffect = ItemSpecialEffect::FasterHitRecovery | ItemSpecialEffect::Thorns } },
	{ "誓约", 2, { 3, 2, 0 }, ShieldTypes,
	    { .damageTaken = -2, .indestructible = true } },
	{ "壁垒", 3, { 4, 8, 5 }, ShieldTypes,
	    { .armorClass = 10, .otherEffect = ItemSpecialEffect::FasterHitRecovery | ItemSpecialEffect::FastBlock | ItemSpecialEffect::HalfTrapDamage } },
	{ "庇护", 3, { 11, 10, 1 }, ShieldTypes,
	    { .lightRadius = -4, .armorClass = 10, .life = 100, .magic = -20, .allResist = 20 } },
};

static_assert(sizeof(RuneWords) / sizeof(RuneWords[0]) == RuneWordCount, "the rune word table and RuneWordCount disagree");

// ed-3e: no rune word may fit into a single socket. A magic or unique item only ever gets one
// socket (the crafting formula, Ed3eAddSocket()), so a one rune word would make it possible to
// turn an affixed item into a rune word item, which the design rules out on purpose.
static_assert([] {
	for (const RuneWord &word : RuneWords) {
		if (word.runeCount < 2)
			return false;
	}
	return true;
}(), "every rune word needs at least two runes, a magic item only ever gets one socket");

/** @brief Bakes one bonus block into the item's stat fields (shared by runes and rune words). */
void ApplyBonus(Item &item, const RuneBonus &bonus, int sign)
{
	item._iPLLight = static_cast<int16_t>(item._iPLLight + sign * bonus.lightRadius);
	item._iPLToHit = static_cast<int16_t>(item._iPLToHit + sign * bonus.toHit);
	item._iAC = static_cast<int16_t>(item._iAC + sign * bonus.armorClass);
	item._iPLGetHit = static_cast<int16_t>(item._iPLGetHit + sign * bonus.damageTaken);
	item._iPLDam = static_cast<int16_t>(item._iPLDam + sign * bonus.damagePercent);
	item._iPLStr = static_cast<int16_t>(item._iPLStr + sign * bonus.strength);
	item._iPLDex = static_cast<int16_t>(item._iPLDex + sign * bonus.dexterity);
	item._iPLMag = static_cast<int16_t>(item._iPLMag + sign * bonus.magic);
	item._iPLVit = static_cast<int16_t>(item._iPLVit + sign * bonus.vitality);
	if (bonus.allAttributes != 0) {
		item._iPLStr = static_cast<int16_t>(item._iPLStr + sign * bonus.allAttributes);
		item._iPLDex = static_cast<int16_t>(item._iPLDex + sign * bonus.allAttributes);
		item._iPLMag = static_cast<int16_t>(item._iPLMag + sign * bonus.allAttributes);
		item._iPLVit = static_cast<int16_t>(item._iPLVit + sign * bonus.allAttributes);
	}
	if (bonus.allResist != 0) {
		item._iPLFR = static_cast<int16_t>(item._iPLFR + sign * bonus.allResist);
		item._iPLLR = static_cast<int16_t>(item._iPLLR + sign * bonus.allResist);
		item._iPLMR = static_cast<int16_t>(item._iPLMR + sign * bonus.allResist);
	}
	if (bonus.life != 0)
		item._iPLHP += Fixed10_6::fromInt(sign * bonus.life);
	if (bonus.mana != 0)
		item._iPLMana += Fixed10_6::fromInt(sign * bonus.mana);
	if (bonus.spellLevels != 0)
		item._iSplLvlAdd = static_cast<int8_t>(item._iSplLvlAdd + sign * bonus.spellLevels);
	if (bonus.lightningMin != 0 || bonus.lightningMax != 0) {
		item._iLMinDam = static_cast<int16_t>(item._iLMinDam + sign * bonus.lightningMin);
		item._iLMaxDam = static_cast<int16_t>(item._iLMaxDam + sign * bonus.lightningMax);
		if (sign > 0)
			item._iFlags |= ItemSpecialEffect::LightningDamage;
	}

	if (sign > 0) {
		if (bonus.indestructible) {
			item._iMaxDur = DUR_INDESTRUCTIBLE;
			item._iDurability = DUR_INDESTRUCTIBLE;
		} else if (bonus.durability > 0 && item._iMaxDur > 0 && item._iMaxDur != DUR_INDESTRUCTIBLE) {
			item._iMaxDur += bonus.durability;
			item._iDurability = std::min(item._iDurability + bonus.durability, item._iMaxDur);
		}
		// ed-3e: charges only make sense on an item that already carries a spell, the design table
		// says the rune (and the words that grant charges) have no effect on a weapon without one.
		if (bonus.charges > 0 && item._iMaxCharges > 0 && IsValidSpell(item._iSpell)) {
			item._iMaxCharges += bonus.charges;
			item._iCharges += bonus.charges;
		}
	} else {
		// The revert has to mirror exactly what the apply did, including the charge condition.
		if (bonus.charges > 0 && item._iMaxCharges > 0 && IsValidSpell(item._iSpell)) {
			item._iMaxCharges = std::max(0, item._iMaxCharges - bonus.charges);
			item._iCharges = std::max(0, item._iCharges - bonus.charges);
		}
		if (bonus.durability > 0 && item._iMaxDur != DUR_INDESTRUCTIBLE) {
			item._iDurability = std::max(0, item._iDurability - bonus.durability);
			item._iMaxDur = std::max(0, item._iMaxDur - bonus.durability);
		}
	}

	// The flags are only ever added here; a caller that removes a block clears them itself
	// (Ed3eRevertRuneBonuses knows which ones the runes set).
	item._iFlags |= bonus.weaponEffect;
	item._iFlags |= bonus.otherEffect;
}

/** @brief The socket contents form the word (count, type and order all have to match). */
bool ContentsFormWord(const Item &item, const RuneWord &word)
{
	if (word.runeCount != Ed3eSocketCount(item))
		return false;
	if ((word.allowedTypes & (1U << static_cast<int>(item._itype))) == 0)
		return false;
	for (int i = 0; i < word.runeCount; i++) {
		// Only runes count: a socket that holds a gem (or nothing) breaks the word, so a three
		// socket item can never make a two rune word out of two runes and one gem.
		if (Ed3eSocketRune(item, i) != word.runes[i])
			return false;
	}
	return true;
}

} // namespace

int Ed3eRuneTier(int runeIndex)
{
	if (runeIndex < 0 || runeIndex >= RuneCount)
		return 0;
	return runeIndex / RunesPerTier;
}

RuneBonus Ed3eRuneWeaponBonus(int runeIndex)
{
	RuneBonus bonus;
	switch (runeIndex) {
	case 0: // Ar
		bonus.lightRadius = 2;
		break;
	case 1: // En
		bonus.toHit = 20;
		break;
	case 2: // Is
		bonus.undeadDamagePercent = 50;
		break;
	case 3: // Om
		bonus.durability = 50;
		break;
	case 4: // Vor
		// The design table's "反击目标" is the base game's own wording for the item tooltip
		// "knocks target back" (the wiki renders that line as 反击目标 on Griswold's Edge and
		// The Grizzly), so the weapon column is the Knockback flag - not Thorns (that is Zur's
		// armour column: "attacker takes 1-3 damage") and not a strike back.
		bonus.weaponEffect = ItemSpecialEffect::Knockback;
		break;
	case 5: // Ren
		bonus.charges = 3;
		break;
	case 6: // Kael
		bonus.strength = 7;
		break;
	case 7: // Zur
		bonus.spellLevels = 2;
		break;
	case 8: // Tharn
		// "极速攻击" is the base game's Chinese for the *Faster* tier (快速 = Quick, 更快 = Fast,
		// 极速 = Faster, 最快 = Fastest), so this must not be the Fastest flag.
		bonus.weaponEffect = ItemSpecialEffect::FasterAttack;
		break;
	case 9: // Velm
		bonus.stealManaPercent = 5;
		break;
	case 10: // Zorak
		bonus.stealLifePercent = 5;
		break;
	case 11: // Myrren
		bonus.allAttributes = 10;
		break;
	default:
		break;
	}
	return bonus;
}

RuneBonus Ed3eRuneOtherBonus(int runeIndex)
{
	RuneBonus bonus;
	switch (runeIndex) {
	case 0: // Ar
		bonus.lightRadius = 2;
		break;
	case 1: // En
		// The other column is a flat armour bonus, so it goes into the item's own armour value.
		// Item::_iPLAC is a *percentage* of that value (GetBonusAC() multiplies by it), which would
		// have turned "+10 armour" into "+10% of the item's armour" (one point on a normal helm).
		bonus.armorClass = 10;
		break;
	case 2: // Is
		bonus.damageTaken = -2;
		break;
	case 3: // Om
		bonus.durability = 50;
		break;
	case 4: // Vor
		bonus.otherEffect = ItemSpecialEffect::FastBlock;
		break;
	case 5: // Ren
		bonus.otherEffect = ItemSpecialEffect::HalfTrapDamage;
		break;
	case 6: // Kael
		bonus.dexterity = 7;
		break;
	case 7: // Zur
		bonus.otherEffect = ItemSpecialEffect::Thorns;
		break;
	case 8: // Tharn
		// "极速打击恢复" is the *Faster* tier in the base game's Chinese (快速 / 更快 / 极速 / 最快).
		bonus.otherEffect = ItemSpecialEffect::FasterHitRecovery;
		break;
	case 9: // Velm
		bonus.mana = 50;
		break;
	case 10: // Zorak
		bonus.life = 50;
		break;
	case 11: // Myrren
		bonus.allResist = 10;
		break;
	default:
		break;
	}
	return bonus;
}

void Ed3eApplyRuneBonus(Item &item, int runeIndex)
{
	if (runeIndex < 0 || runeIndex >= RuneCount)
		return;

	ApplyBonus(item, Ed3eIsWeaponItem(item) ? Ed3eRuneWeaponBonus(runeIndex) : Ed3eRuneOtherBonus(runeIndex), 1);
}

bool Ed3eIsRuneItem(const Item &item)
{
	const int index = static_cast<int>(item.IDidx);
	return index >= static_cast<int>(IDI_RUNE_AR) && index < static_cast<int>(IDI_RUNE_AR) + RuneCount;
}

int Ed3eRuneIndex(const Item &item)
{
	if (!Ed3eIsRuneItem(item))
		return -1;
	return static_cast<int>(item.IDidx) - static_cast<int>(IDI_RUNE_AR);
}

uint16_t Ed3eRuneItemTableIndex(int runeIndex)
{
	return static_cast<uint16_t>(IDI_RUNE_AR) + static_cast<uint16_t>(runeIndex);
}

int Ed3eFindRuneWord(const Item &item)
{
	for (int i = 0; i < RuneWordCount; i++) {
		if (ContentsFormWord(item, RuneWords[i]))
			return i + 1;
	}
	return 0;
}

const char *Ed3eRuneWordName(int wordIndex)
{
	if (wordIndex < 1 || wordIndex > RuneWordCount)
		return "";
	return RuneWords[wordIndex - 1].name;
}

int Ed3eRuneWordCount()
{
	return static_cast<int>(sizeof(RuneWords) / sizeof(RuneWords[0]));
}

int Ed3eRuneWordSocketCount(int wordIndex)
{
	if (wordIndex < 1 || wordIndex > RuneWordCount)
		return 0;
	return RuneWords[wordIndex - 1].runeCount;
}

int Ed3eRuneWordRuneAt(int wordIndex, int slot)
{
	if (wordIndex < 1 || wordIndex > RuneWordCount)
		return -1;
	const RuneWord &word = RuneWords[wordIndex - 1];
	if (slot < 0 || slot >= word.runeCount)
		return -1;
	return word.runes[slot];
}

uint16_t Ed3eRuneWordTypeMask(int wordIndex)
{
	if (wordIndex < 1 || wordIndex > RuneWordCount)
		return 0;
	return RuneWords[wordIndex - 1].allowedTypes;
}

RuneBonus Ed3eRuneWordBonus(int wordIndex)
{
	if (wordIndex < 1 || wordIndex > RuneWordCount)
		return RuneBonus {};
	return RuneWords[wordIndex - 1].bonus;
}

void Ed3eApplyRuneWordBonus(Item &item, int wordIndex)
{
	if (wordIndex < 1 || wordIndex > RuneWordCount)
		return;
	ApplyBonus(item, RuneWords[wordIndex - 1].bonus, 1);
}

void Ed3eRevertRuneBonuses(Item &item)
{
	const bool weapon = Ed3eIsWeaponItem(item);
	ItemSpecialEffect flags = ItemSpecialEffect::None;
	for (int socket = 0; socket < Ed3eSocketCount(item); socket++) {
		const int runeIndex = Ed3eSocketRune(item, socket);
		if (runeIndex < 0)
			continue;
		const RuneBonus bonus = weapon ? Ed3eRuneWeaponBonus(runeIndex) : Ed3eRuneOtherBonus(runeIndex);
		ApplyBonus(item, bonus, -1);
		flags |= bonus.weaponEffect;
		flags |= bonus.otherEffect;
	}
	// Only the flags the runes themselves set are cleared: a white socketed item has no prefix or
	// suffix that could have set any of them, and the socket-applied marker is not in this set.
	item._iFlags = static_cast<ItemSpecialEffect>(std::to_underlying(item._iFlags) & ~std::to_underlying(flags));
}

int Ed3ePlayerDemonDamagePercent(const Player &player)
{
	int percent = 0;
	for (const Item &item : player.InvBody) {
		if (item.isEmpty() || !item._iStatFlag || !Ed3eIsWeaponItem(item))
			continue;
		const int word = Ed3eRuneWordIndex(item);
		if (word != 0)
			percent += Ed3eRuneWordBonus(word).demonDamagePercent;
	}
	return percent;
}

int Ed3eRuneDropChanceBasisPoints(const Monster &monster, _difficulty difficulty)
{
	// ed-3e: the cow level is the rune farm of this build, so its monsters use fixed chances (the
	// low end of the elite range) instead of the range that grows with the monster level.
	const char *cowPath = monster.data().spritePath();
	if (cowPath != nullptr && cowPath[0] == 'c' && cowPath[1] == 'o' && cowPath[2] == 'w') {
		switch (DifficultyIndex(difficulty)) {
		case 1:
			return 200; // nightmare: 2%
		case 2:
			return 400; // hell: 4%
		default:
			return 100; // normal: 1%
		}
	}

	const bool boss = monster.isUnique() || monster.type().type == MT_DIABLO;

	int low;
	int high;
	switch (DifficultyIndex(difficulty)) {
	case 1: // nightmare: monster 0.2%-0.5%, unique 2%-4%
		low = boss ? 200 : 20;
		high = boss ? 400 : 50;
		break;
	case 2: // hell: monster 0.5%-1%, unique 4%-6%
		low = boss ? 400 : 50;
		high = boss ? 600 : 100;
		break;
	default: // normal: monster 0.1%-0.2%, unique 1%-2%
		low = boss ? 100 : 10;
		high = boss ? 200 : 20;
		break;
	}

	return low + (high - low) * ProgressInDifficulty(monster, difficulty) / 1000;
}

_item_indexes Ed3eRollRuneItem(_difficulty difficulty)
{
	const int *weights = TierWeights[DifficultyIndex(difficulty)];
	int total = 0;
	for (int i = 0; i < RuneTierCount; i++)
		total += weights[i];

	int roll = GenerateRnd(total);
	int tier = 0;
	for (; tier < RuneTierCount - 1; tier++) {
		if (roll < weights[tier])
			break;
		roll -= weights[tier];
	}

	// The four runes of a tier share the rest equally.
	const int runeIndex = tier * RunesPerTier + GenerateRnd(RunesPerTier);
	return static_cast<_item_indexes>(static_cast<int>(IDI_RUNE_AR) + runeIndex);
}

void Ed3eTryDropRune(Monster &monster, Point position, bool sendmsg)
{
	// ed-3e: runes are expansion content, a classic hero never sees one.
	if (!Ed3eHeroIsExpansion())
		return;
	if (monster.isPlayerMinion())
		return;
	// Respect monsters that are meant to drop nothing at all.
	if ((monster.data().treasure & T_NODROP) != 0)
		return;

	// ed-3e: every client has to roll with the host's difficulty, otherwise the two sides consume
	// the same random values but compare them against different tables and spawn different runes.
	const _difficulty difficulty = gbIsMultiplayer
	    ? sgGameInitInfo.nDifficulty
	    : static_cast<_difficulty>(Ed3eActiveDifficulty);
	const int chance = Ed3eRuneDropChanceBasisPoints(monster, difficulty);
	if (chance <= 0)
		return;
	if (GenerateRnd(BasisPointsPerPercent * 100) >= chance)
		return;

	SpawnQuestItem(Ed3eRollRuneItem(difficulty), position, 0, SelectionRegion::None, sendmsg);
}

} // namespace devilution
