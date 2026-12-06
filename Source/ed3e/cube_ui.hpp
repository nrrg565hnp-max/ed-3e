/**
 * @file cube_ui.hpp
 *
 * ed-3e smith combine (合成) panel. This is the window only - it is opened from Griswold's menu
 * and shows a 3 x 4 grid of item cells like the Horadric Cube; the recipes are not wired up yet.
 */
#pragma once

#include "engine/rectangle.hpp"

namespace devilution {

struct Surface;

/** @brief True while the combine panel is open. */
extern bool IsCubeOpen;

/** @brief Opens the panel (closing the other panels first) and loads its artwork once. */
void OpenCubePanel();

/** @brief Closes the panel. */
void CloseCubePanel();

/** @brief Draws the panel and its labels. */
void DrawCubePanel(const Surface &out);

/** @brief The panel rectangle in screen coordinates (the same for drawing and for clicks). */
Rectangle GetCubePanelRect();

/**
 * @brief Handles a left click at the given position.
 * @return True when the click was inside the panel (the caller then keeps the panel open).
 */
bool CubePanelHandleClick(Point mouse);

} // namespace devilution
