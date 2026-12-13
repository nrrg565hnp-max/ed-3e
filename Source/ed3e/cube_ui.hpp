/**
 * @file cube_ui.hpp
 *
 * ed-3e smith combine (合成) panel. The smith's menu opens it, items can be dropped into the
 * 3 x 4 grid and the button combines them. The recipes live in cube_ui.cpp: the potion, gem and
 * rune upgrades, three magic rings / amulets turning into one of the other kind, and six perfect
 * skulls rerolling the affixes of one magic item.
 */
#pragma once

#include <vector>

#include "engine/rectangle.hpp"

namespace devilution {

struct Item;
struct Surface;

/** @brief True while the combine panel is open. */
extern bool IsCubeOpen;

/**
 * @brief True while the cursor hovers an item in the slots.
 *
 * The info box clears its text every frame unless one of the "panel owns the cursor" flags is
 * set; the combine panel has no inventory index to hand over, so it has its own flag.
 */
extern bool CubePanelItemHovered;

/**
 * @brief The items currently lying in the 3 x 4 slots.
 *
 * The slots are deliberately not saved: while they hold items the hero cannot move, and leaving
 * the game with items still in them discards the items.
 */
std::vector<Item> &Ed3eGetCubeItems();

/** @brief Replaces the slot contents and closes the panel (new game, load, leaving the game). */
void Ed3eSetCubeItems(std::vector<Item> items);

/** @brief Opens the panel (closing the other panels first) and loads its artwork once. */
void OpenCubePanel();

/**
 * @brief Closes the panel, giving everything still in the slots back to the player.
 *
 * Items that do not fit in the backpack keep the panel open instead. The slots are not saved:
 * while they hold items the hero cannot move, and leaving the game discards whatever is left.
 */
void CloseCubePanel();

/** @brief Draws the panel, the items in the slots and the button label. */
void DrawCubePanel(const Surface &out);

/** @brief Fills the item info box when the mouse hovers over a filled slot. */
void CubePanelHover(Point mouse);

/** @brief The panel rectangle in screen coordinates (the same for drawing and for clicks). */
Rectangle GetCubePanelRect();

/**
 * @brief Handles a left click at the given position.
 * @return True when the click was inside the panel (the caller then keeps the panel open).
 */
bool CubePanelHandleClick(Point mouse);

/** @brief Test build: slot geometry and the provisional gem recipe. */
bool Ed3eCubeSelfCheck();

} // namespace devilution
