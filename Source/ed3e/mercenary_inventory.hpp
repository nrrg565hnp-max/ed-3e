#pragma once

#include "ed3e/mercenary.hpp"
#include "engine/surface.hpp"

namespace devilution {

/**
 * @brief Copies the hired mercenary's saved equipment and backpack into its player object.
 *
 * ed-3e: the mercenary is a real Player object (not in Players[]) so the engine's own
 * inventory helpers can be reused for its equipment panel.
 */
void PullMercenaryInventory();

/**
 * @brief Copies the mercenary player object's equipment and backpack back into the save data.
 */
void PushMercenaryInventory();

/**
 * @brief Recalculates the mercenary's item derived values (damage, to-hit, armor, weapon graphic).
 *
 * ed-3e: the mercenary ignores item requirements - the class rules are its only limit - so the
 * values are calculated a second time with every equipped item counted as usable. Call this
 * after the equipment changed and before refreshing the animation or using the attack values.
 */
void RefreshMercenaryStats();

/**
 * @brief Draws the mercenary equipment panel (player inventory art) on the left side.
 */
void DrawMercenaryEquipmentPanel(const Surface &out);

/**
 * @brief Left click inside the mercenary equipment panel: picks up or places an item.
 */
void MercenaryEquipmentClick(bool isShiftHeld, bool isCtrlHeld);

/**
 * @brief Whether the given item may be equipped by the given mercenary class.
 *
 * Helm, armor, amulet and rings fit every class. The hands are class locked:
 * warrior - melee weapons (no staves) and shields, rogue - bows, sorcerer - staves.
 */
bool MercenaryCanEquipItem(MercenaryClass cls, const Item &item);

} // namespace devilution
