#pragma once

#include <cstdint>

#include "items.h"

namespace devilution {

/** @brief The three mercenary classes that can be hired from Ogden. */
enum class MercenaryClass : uint8_t {
	Warrior = 0,
	Rogue = 1,
	Sorcerer = 2,
};

constexpr int NumMercenaryClasses = 3;
/** @brief Equipment slots, matching the player's (head, rings, amulet, hands, chest). */
constexpr int MercenaryEquipSlots = 8;
/** @brief Inventory cells, matching the player's inventory grid. */
constexpr int MercenaryInventoryCells = 40;

/** @brief Persistent state of one mercenary class (equipment is never shared between classes). */
struct MercenaryProfile {
	uint8_t level = 1;
	uint32_t experience = 0;
	/** @brief Current hit points (the maximum is derived from level, class and gear). */
	int32_t hitPoints = 0;
	Item equipment[MercenaryEquipSlots] = {};
	Item inventory[MercenaryInventoryCells] = {};
};

/** @brief Everything the save file keeps about the hired mercenary. */
struct MercenaryState {
	bool hired = false;
	MercenaryClass activeClass = MercenaryClass::Warrior;
	MercenaryProfile profiles[NumMercenaryClasses] = {};
};

extern MercenaryState MercenaryStateData;

inline MercenaryProfile &ActiveMercenaryProfile()
{
	return MercenaryStateData.profiles[static_cast<int>(MercenaryStateData.activeClass)];
}

/** @brief Reset everything to "no mercenary hired" (used for new games and old saves). */
void ResetMercenaryState();

/** @brief Maximum mercenary level, same as the player cap. */
constexpr int MaxMercenaryLevel = 50;

/** @brief Derived combat stats of the hired mercenary (items will add to these later). */
struct MercenaryStats {
	int maxHitPoints = 0;
	int toHit = 0;
	int armor = 0;
	int fireResistance = 0;
	int lightningResistance = 0;
	int magicResistance = 0;
	int minDamage = 0;
	int maxDamage = 0;
};

/** @brief Whether the given class may wear the item in the given equipment slot. */
bool MercenaryCanEquip(MercenaryClass cls, const Item &item, int slot);

MercenaryStats ComputeMercenaryStats();

/**
 * @brief Applies damage to the hired mercenary.
 *
 * When the hit points reach zero the mercenary dies: it is removed from the
 * level, no longer counts as hired (so it must be hired again) and its
 * equipment and backpack are kept for the next hire.
 */
void MercenaryTakeDamage(int damage);
void MercenaryGainExperience(int monsterLevel, uint32_t experience);

/** @brief Gold price for hiring: the player's character level * 500. */
int MercenaryHirePrice();
/**
 * @brief Hire the given class if no mercenary is hired and the player can pay.
 * @return 0 on success, 1 when a mercenary is already hired, 2 when gold is missing.
 */
int HireMercenary(MercenaryClass cls);

} // namespace devilution
