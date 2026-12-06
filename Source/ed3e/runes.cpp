/**
 * @file runes.cpp
 *
 * ed-3e runes: the effect table and the drop table, see runes.hpp.
 */
#include "ed3e/runes.hpp"

#include <algorithm>
#include <cstdint>

#include "diablo.h"
#include "ed3e/progress.hpp"
#include "ed3e/sockets.hpp"
#include "engine/random.hpp"
#include "items.h"
#include "levels/gendung_defs.hpp"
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
		// The weapon column is a counter, not the Thorns flag: "attacker takes 1-3 damage" is a
		// passive that only triggers while the player is being hit (the unique item The Protector
		// carries it), and the design table gives Vor's weapon column its own entry.
		bonus.weaponEffect = ItemSpecialEffect::Riposte;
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

	const RuneBonus bonus = Ed3eIsWeaponItem(item) ? Ed3eRuneWeaponBonus(runeIndex) : Ed3eRuneOtherBonus(runeIndex);

	item._iPLLight = static_cast<int16_t>(item._iPLLight + bonus.lightRadius);
	item._iPLToHit = static_cast<int16_t>(item._iPLToHit + bonus.toHit);
	item._iAC = static_cast<int16_t>(item._iAC + bonus.armorClass);
	item._iPLGetHit = static_cast<int16_t>(item._iPLGetHit + bonus.damageTaken);
	item._iPLStr = static_cast<int16_t>(item._iPLStr + bonus.strength);
	item._iPLDex = static_cast<int16_t>(item._iPLDex + bonus.dexterity);
	item._iPLMag = static_cast<int16_t>(item._iPLMag + bonus.magic);
	item._iPLVit = static_cast<int16_t>(item._iPLVit + bonus.vitality);
	if (bonus.allAttributes != 0) {
		item._iPLStr = static_cast<int16_t>(item._iPLStr + bonus.allAttributes);
		item._iPLDex = static_cast<int16_t>(item._iPLDex + bonus.allAttributes);
		item._iPLMag = static_cast<int16_t>(item._iPLMag + bonus.allAttributes);
		item._iPLVit = static_cast<int16_t>(item._iPLVit + bonus.allAttributes);
	}
	if (bonus.allResist != 0) {
		item._iPLFR = static_cast<int16_t>(item._iPLFR + bonus.allResist);
		item._iPLLR = static_cast<int16_t>(item._iPLLR + bonus.allResist);
		item._iPLMR = static_cast<int16_t>(item._iPLMR + bonus.allResist);
	}
	if (bonus.life != 0)
		item._iPLHP += Fixed10_6::fromInt(bonus.life);
	if (bonus.mana != 0)
		item._iPLMana += Fixed10_6::fromInt(bonus.mana);
	if (bonus.spellLevels != 0)
		item._iSplLvlAdd = static_cast<int8_t>(item._iSplLvlAdd + bonus.spellLevels);

	if (bonus.durability > 0 && item._iMaxDur > 0 && item._iMaxDur != DUR_INDESTRUCTIBLE) {
		item._iMaxDur += bonus.durability;
		item._iDurability = std::min(item._iDurability + bonus.durability, item._iMaxDur);
	}
	// ed-3e: charges only make sense on an item that already carries a spell, the design table
	// says the rune has no effect on a weapon without one.
	if (bonus.charges > 0 && item._iMaxCharges > 0 && IsValidSpell(item._iSpell)) {
		item._iMaxCharges += bonus.charges;
		item._iCharges += bonus.charges;
	}

	item._iFlags |= bonus.weaponEffect;
	item._iFlags |= bonus.otherEffect;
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

int Ed3eRuneDropChanceBasisPoints(const Monster &monster, _difficulty difficulty)
{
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
