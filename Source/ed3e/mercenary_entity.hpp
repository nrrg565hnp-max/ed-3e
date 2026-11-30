#pragma once

#include "engine/displacement.hpp"
#include "player.h"

namespace devilution {

/** @brief True while the mercenary is present in the current level. */
bool IsMercenarySpawned();

/** @brief The mercenary entity (a standalone player, not part of Players[]). */
Player &GetMercenaryPlayer();

/** @brief Pixel offset used to interpolate the current walking step (for rendering). */
Displacement GetMercenaryDrawOffset();

/**
 * @brief Spawns, follows and unblocks the mercenary entity.
 *
 * Called once per frame; does nothing when no mercenary is hired.
 */
void UpdateMercenaryEntity();

/**
 * @brief Forgets everything about the mercenary of the current game session.
 *
 * Called when the game is left and before another save is loaded: the entity, the
 * open panels and the hired state must never leak into the next save.
 */
void ResetMercenarySession();

/** @brief Removes the entity from the current level (death, new game, ...). */
void RemoveMercenaryEntity();

} // namespace devilution
