/**
 * @file crafted.hpp
 *
 * ed-3e crafted (手工) equipment. A crafted item never drops and is never sold - the only way to
 * get one is the smith's combine window. It is its own item quality, so it is drawn with an orange
 * name and the socket formula (which only takes magic and unique gear) leaves it alone.
 *
 * The crafted items so far:
 *   - all resistance amulet: one magic amulet + one perfect gem of every kind, 1..30% all res,
 *   - fire resistance ring: one magic ring + one perfect ruby, 1..75% fire res,
 *   - lightning resistance ring: one magic ring + one perfect topaz, 1..75% lightning res,
 *   - magic resistance ring: one magic ring + one perfect diamond, 1..75% magic res.
 *
 * The resistance is rolled from the hero's level, see Ed3eRollCraftedResist().
 */
#pragma once

#include <string>

#include "items.h"

namespace devilution {

/** @brief True when the item is a crafted item (any of them). */
bool Ed3eIsCraftedItem(const Item &item);

/** @brief True when the item table index is one of the crafted items. */
bool Ed3eIsCraftedItemIndex(_item_indexes idx);

/**
 * @brief The chance in percent that a craft gives the best possible resistance.
 *
 * The best roll is a maximum level reward: 0 below the maximum character level (a hero there can
 * never roll it) and 100 at the maximum level.
 */
int Ed3eCraftedBestChancePercent(int level);

/**
 * @brief Rolls a resistance for a freshly crafted item, 1..maxResist.
 *
 * Below the maximum character level the value is uniform in 1..maxResist-1, so the best value never
 * drops; at the maximum level every craft gives maxResist.
 */
int Ed3eRollCraftedResist(int level, int maxResist);

/** @brief The highest resistance the all resistance amulet can roll. */
constexpr int CraftedAmuletMaxResist = 30;
/** @brief The highest resistance the single resistance rings can roll. */
constexpr int CraftedRingMaxResist = 75;

/** @brief Builds a crafted all resistance amulet with the given resistance (clamped to 1..30). */
Item Ed3eCreateCraftedAmulet(int resist);

/** @brief Builds a crafted ring of the given resistance with the given value (clamped to 1..75). */
Item Ed3eCreateCraftedRing(_item_indexes ringIndex, int resist);

/**
 * @brief Rebuilds a crafted item from a hero record (the RecreateItem() path).
 *
 * The item record of a hero archive does not carry the stat fields, so the rolled resistance is
 * read back from the low seven bits of the create info. Saves written before that move only carry
 * it in the old dwBuff bits, which are migrated here.
 */
void Ed3eRecreateCraftedItem(Item &item, _item_indexes idx, uint32_t icreateinfo, uint32_t iseed, uint32_t dwBuff);

/**
 * @brief Moves a loaded crafted item's resistance into the create info (and clears the old dwBuff
 * bits). Called for every loaded item; does nothing for items that already use the new field.
 */
void Ed3eMigrateCraftedItem(Item &item);

/** @brief The "+X% ... Resistance" line for the info box, empty when it is not crafted. */
std::string Ed3eCraftedBonusLine(const Item &item);

} // namespace devilution
