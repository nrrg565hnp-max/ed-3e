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

/** @brief Removes the entity from the current level (death, new game, ...). */
void RemoveMercenaryEntity();

} // namespace devilution
