/**
 * @file weapon_swap.hpp
 *
 * ed-3e second weapon set. Like Diablo II, the hero carries two sets of hands and can switch
 * between them; only the equipped set contributes to the character's stats.
 */
#pragma once

#include "engine/point.hpp"
#include "engine/surface.hpp"

namespace devilution {

/** @brief ed-3e: exchanges the equipped hands with the inactive weapon set. */
void Ed3eSwapWeaponSet();

/**
 * @brief ed-3e: draws the two small slots of the inactive weapon set.
 *
 * Shows what pressing the swap key will equip. The slots sit above the two hand slots of the
 * inventory panel and are display only - the swap itself is the hotkey.
 */
void Ed3eDrawWeaponSets(const Surface &out, Point panelPosition);

} // namespace devilution
