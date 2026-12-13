/**
 * @file crafted.hpp
 *
 * ed-3e crafted (手工) equipment. A crafted item never drops and is never sold - the only way to
 * get one is the smith's combine window. It is its own item quality, so it is drawn with an orange
 * name and the socket formula (which only takes magic and unique gear) leaves it alone.
 *
 * The first crafted item is the all resistance amulet, made from one magic amulet and one perfect
 * gem of every kind. Its resistance is rolled from the hero's level, see Ed3eRollCraftedResist().
 */
#pragma once

#include <string>

#include "items.h"

namespace devilution {

/** @brief True when the item is a crafted item (any of them). */
bool Ed3eIsCraftedItem(const Item &item);

/**
 * @brief The chance in percent that a craft gives the best resistance (30) at the given level.
 *
 * It grows linearly with the level and stops at 60, so even a maximum level hero gets the best
 * roll less often than not.
 */
int Ed3eCraftedBestChancePercent(int level);

/**
 * @brief Rolls the all resistance of a freshly crafted amulet, 1..30.
 *
 * The best value (30) has Ed3eCraftedBestChancePercent() percent chance; everything else is
 * uniform in 1..29.
 */
int Ed3eRollCraftedResist(int level);

/** @brief Builds a crafted all resistance amulet with the given resistance (clamped to 1..30). */
Item Ed3eCreateCraftedAmulet(int resist);

/**
 * @brief Rebuilds a crafted item from a hero record (the RecreateItem() path).
 *
 * The item record of a hero archive does not carry the stat fields, so the rolled resistance is
 * read back from the crafted value bits of dwBuff (see Ed3eCreateCraftedAmulet()).
 */
void Ed3eRecreateCraftedItem(Item &item, _item_indexes idx, uint32_t icreateinfo, uint32_t iseed, uint32_t dwBuff);

/** @brief The "+X% To all Resistances" line for the info box, empty when it is not crafted. */
std::string Ed3eCraftedBonusLine(const Item &item);

} // namespace devilution
