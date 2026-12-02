#pragma once

#include "engine/rectangle.hpp"

namespace devilution {

struct Surface;

/** @brief The gold field at the bottom of the player's inventory panel (screen coordinates). */
Rectangle GetInventoryGoldFieldRect();

/** @brief Draws the player's gold at the bottom of the inventory panel. */
void DrawInventoryGoldField(const Surface &out);

/**
 * @brief Handles a left click on the inventory gold field.
 *
 * opens the amount dialog that moves gold into the stash.
 *
 * @return true when the mouse position is inside the field.
 */
bool CheckInventoryGoldFieldClick(Point mousePosition);

} // namespace devilution
