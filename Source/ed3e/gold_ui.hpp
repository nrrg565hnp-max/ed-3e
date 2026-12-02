#pragma once

#include "engine/rectangle.hpp"

namespace devilution {

struct Surface;

/**
 * @brief The gold field at the bottom of the player's inventory panel (screen coordinates).
 */
Rectangle GetInventoryGoldFieldRect();

/**
 * @brief Draws the player's gold at the bottom of the inventory panel.
 *
 * ed-3e: gold is a plain number (Diablo II style), so instead of a gold pile item the
 * inventory shows the amount in a small field along its bottom edge.
 */
void DrawInventoryGoldField(const Surface &out);

/**
 * @brief Handles a left click on the inventory gold field: all backpack gold moves to the stash.
 *
 * @return true when the mouse position is inside the field (the click was processed).
 */
bool CheckInventoryGoldFieldClick(Point mousePosition);

} // namespace devilution
