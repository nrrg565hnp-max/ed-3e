/**
 * @file gemdrop.hpp
 *
 * ed-3e gem drops.
 *
 * Killing a monster can drop one of the twenty-five gems. The chance, the tier and the colour
 * follow the design table in `宝石掉落.xlsx`:
 *
 *  - chance per kill, scaled by how deep the monster is inside its difficulty:
 *      normal    monster 0.25%-0.50%, unique 2.5%-5%
 *      nightmare monster 0.50%-1.00%, unique 5%-7.5%
 *      hell      monster 1.00%-1.50%, unique 7.5%-10%
 *  - tier weights switch with the difficulty (chipped .. perfect)
 *  - the five colours share the rest equally
 */
#pragma once

#include "engine/point.hpp"
#include "items.h"
#include "monster.h"
#include "tables/itemdat.h"

namespace devilution {

/**
 * @brief Rolls a gem drop for a killed monster and spawns the gem.
 * @param monster The monster that died.
 * @param position Where the gem lands.
 * @param sendmsg Whether to tell the other players about the new item.
 */
void Ed3eTryDropGem(Monster &monster, Point position, bool sendmsg);

/** @brief The gem item to drop for the given difficulty, rolled from the tier weights. */
_item_indexes Ed3eRollGemItem(_difficulty difficulty);

/** @brief Drop chance in ten-thousandths (25 = 0.25%). Exposed for testing and tooltips. */
int Ed3eGemDropChanceBasisPoints(const Monster &monster, _difficulty difficulty);

} // namespace devilution
