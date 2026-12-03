/**
 * @file respec.hpp
 *
 * ed-3e attribute reset. Adria puts the hero's four attributes back to the values the class
 * starts with and hands back every point that was spent on them, for a fee.
 */
#pragma once

#include <cstdint>

namespace devilution {

struct Player;

/** @brief Gold Adria charges for one attribute reset. */
constexpr int Ed3eAttributeResetCost = 10000;

enum class Ed3eAttributeResetResult : uint8_t {
	/** The attributes were reset and the points went back into the pool. */
	Done,
	/** Every attribute is already at its starting value. */
	NothingToReset,
};

/**
 * @brief Resets the four base attributes to the class starting values and refunds the spent points.
 *
 * The caller is responsible for charging Ed3eAttributeResetCost; the gold itself is not touched.
 */
Ed3eAttributeResetResult Ed3eResetAttributes(Player &player);

/** @brief Whether at least one attribute is above its class starting value. */
bool Ed3eHasSpentAttributePoints(const Player &player);

} // namespace devilution
