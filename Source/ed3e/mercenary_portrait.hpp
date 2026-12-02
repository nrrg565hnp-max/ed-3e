#pragma once

#include <expected>
#include <string>

#include "engine/rectangle.hpp"

namespace devilution {

struct Surface;

/**
 * @brief Draws the hired mercenary's class portrait with its health bar.
 *
 * ed-3e: the portrait sits in the top left corner of the view, the same place the
 * multiplayer party portraits use, and its health bar is drawn right above it. A potion
 * can be dragged onto the portrait to heal the mercenary.
 */
void DrawMercenaryPortrait(const Surface &out);

/** @brief The screen area that accepts a dropped potion (the portrait frame and its bar). */
Rectangle GetMercenaryPortraitRect();

/**
 * @brief Feeds the potion the player is holding on the cursor to the mercenary.
 *
 * @return true when the potion was accepted (the cursor item is used up), false when the
 * item is not a potion the mercenary drinks or when the mercenary is not hurt.
 */
bool FeedMercenaryPotionFromCursor();

/**
 * @brief Feeds the potion in the given belt slot to the mercenary (Shift + belt hotkey).
 *
 * @return true when a potion was fed, false when that belt slot holds no drinkable potion.
 */
bool FeedMercenaryPotionFromBelt(int beltSlot);

/** @brief Whether the portrait is on screen right now. */
bool IsMercenaryPortraitVisible();

/** @brief Loads the portrait frame artwork. */
std::expected<void, std::string> LoadMercenaryPortrait();

/** @brief Frees the portrait artwork. */
void FreeMercenaryPortrait();

} // namespace devilution
