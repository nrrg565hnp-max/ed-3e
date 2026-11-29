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

} // namespace devilution
