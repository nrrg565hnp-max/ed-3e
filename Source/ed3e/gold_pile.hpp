#pragma once

namespace devilution {

/**
 * @brief Upper bound of one gold pile.
 *
 * ed-3e: gold has no practical limit, so a single pile holds all of it and never splits.
 */
constexpr int Ed3eGoldPileLimit = 1000000000;

/**
 * @brief Makes sure the player owns exactly one gold pile, held outside the inventory grid.
 *
 * ed-3e: gold keeps using the engine's gold pile item - every gold calculation in the game
 * (buying, selling, dropping, picking up, the stash, ...) stays untouched - but the pile is
 * not placed in any inventory cell. It therefore never takes a visible slot and can not be
 * picked up or moved; the inventory panel shows the amount in its own field instead.
 *
 * Existing piles are merged into one and their grid references are dropped, so old saves keep
 * their gold.
 */
void Ed3eEnsureGoldPile();

/** @brief Index of the player's gold pile in InvList, or -1 when it has none. */
int Ed3eGoldPileIndex();

/** @brief Gold stored in the pile. */
int Ed3eGoldPileValue();

/** @brief Adds gold to the pile (no upper limit). */
void Ed3eAddGoldToPile(int amount);

/**
 * @brief Removes gold from the pile.
 * @return The amount that was actually removed (less than requested when the pile is smaller).
 */
int Ed3eTakeGoldFromPile(int amount);

} // namespace devilution
