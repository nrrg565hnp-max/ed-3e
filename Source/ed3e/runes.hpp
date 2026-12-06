/**
 * @file runes.hpp
 *
 * ed-3e runes.
 *
 * Twelve runes, four per tier, one per design table entry in `符文.xlsx`:
 *
 *   tier 1  Ar / En / Is / Om      tier 2  Vor / Ren / Kael / Zur
 *   tier 3  Tharn / Velm / Zorak / Myrren
 *
 * A rune is pushed into a socket exactly like a gem. Its effect depends on where it is socketed:
 * the weapon column applies to swords, axes, staves and bows, the other column applies to armour,
 * helmets and shields (see runes.cpp for the table).
 *
 * Which runes drop follows `符文掉率.xlsx`: one roll per kill, a chance per difficulty and monster
 * kind that scales with how deep the monster is inside its difficulty, then a tier weight per
 * difficulty, then one of the four runes of that tier.
 */
#pragma once

#include <cstdint>

#include "engine/point.hpp"
#include "items.h"
#include "monster.h"
#include "tables/itemdat.h"

namespace devilution {

/** Number of runes. */
constexpr int RuneCount = 12;
/** Tiers (four runes each), ordered by how strong they are. */
constexpr int RuneTierCount = 3;
constexpr int RunesPerTier = 4;

/**
 * @brief The bonuses one rune gives. Zero means "this rune does nothing in that column".
 *
 * The weapon and armour columns are separate tables, so a caller asks for exactly one of them.
 */
struct RuneBonus {
	int lightRadius = 0;
	int toHit = 0;
	int armorClass = 0;
	int undeadDamagePercent = 0;
	int demonDamagePercent = 0;
	int damageTaken = 0;
	int damagePercent = 0;
	int durability = 0;
	int charges = 0;
	int spellLevels = 0;
	int stealLifePercent = 0;
	int stealManaPercent = 0;
	int life = 0;
	int mana = 0;
	int strength = 0;
	int dexterity = 0;
	int magic = 0;
	int vitality = 0;
	int allAttributes = 0;
	int allResist = 0;
	int lightningMin = 0;
	int lightningMax = 0;
	bool indestructible = false;
	ItemSpecialEffect weaponEffect = ItemSpecialEffect::None;
	ItemSpecialEffect otherEffect = ItemSpecialEffect::None;
};

/** @brief Number of rune words. */
constexpr int RuneWordCount = 18;

/** @brief The weapon column of the rune table (swords, axes, staves, bows). */
RuneBonus Ed3eRuneWeaponBonus(int runeIndex);

/** @brief The other column of the rune table (armour, helmets, shields). */
RuneBonus Ed3eRuneOtherBonus(int runeIndex);

/**
 * @brief Bakes the rune's bonus into the item's own stat fields.
 *
 * Like a gem, this has to run exactly once per rune - see ItemSpecialEffect::SocketBonusApplied.
 */
void Ed3eApplyRuneBonus(Item &item, int runeIndex);

/** @brief 0, 1 or 2 for the three tiers. */
int Ed3eRuneTier(int runeIndex);

/** @brief True when the item is one of the twelve runes. */
bool Ed3eIsRuneItem(const Item &item);

/** @brief Index 0..11 of a rune item, or -1 when the item is not a rune. */
int Ed3eRuneIndex(const Item &item);

/** @brief Item table index (IDI_RUNE_*) of a rune from its 0..11 index. */
uint16_t Ed3eRuneItemTableIndex(int runeIndex);

/** @brief Rolls a rune drop for a killed monster and spawns the rune. */
void Ed3eTryDropRune(Monster &monster, Point position, bool sendmsg);

/** @brief The rune item to drop for the given difficulty, rolled from the tier weights. */
_item_indexes Ed3eRollRuneItem(_difficulty difficulty);

/** @brief Drop chance in basis points (100 = 1%). Exposed for testing. */
int Ed3eRuneDropChanceBasisPoints(const Monster &monster, _difficulty difficulty);

/**
 * @brief 1-based index of the rune word the item's sockets form, or 0 when they form none.
 *
 * A word needs the exact socket count (a three socket item can never hold a two rune word), the
 * matching item type and the runes in the listed order.
 */
int Ed3eFindRuneWord(const Item &item);

/** @brief The name the item takes once its word is complete (never null for a valid index). */
const char *Ed3eRuneWordName(int wordIndex);

/** @brief Number of rune words in the design table. */
int Ed3eRuneWordCount();

/** @brief Sockets the word needs. */
int Ed3eRuneWordSocketCount(int wordIndex);

/** @brief The rune (0..11) that goes into the given socket of the word, or -1. */
int Ed3eRuneWordRuneAt(int wordIndex, int slot);

/** @brief Item type mask (one bit per ItemType) the word works on. */
uint16_t Ed3eRuneWordTypeMask(int wordIndex);

/** @brief The effects a completed word adds on top of the individual runes. */
RuneBonus Ed3eRuneWordBonus(int wordIndex);

/** @brief Bakes a completed word's effects into the item's stat fields. */
void Ed3eApplyRuneWordBonus(Item &item, int wordIndex);

/**
 * @brief Takes the bonuses of the runes currently socketed in the item back off it.
 *
 * The design table's rune word effects already include the individual runes, so a word replaces
 * them instead of adding to them (see Ed3eTryFormRuneWord() in sockets.cpp).
 */
void Ed3eRevertRuneBonuses(Item &item);

/** @brief Damage percent against demons granted by the rune words in the player's hands. */
int Ed3ePlayerDemonDamagePercent(const Player &player);

} // namespace devilution
