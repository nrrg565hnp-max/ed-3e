#pragma once

#include "ed3e/mercenary.hpp"
#include "engine/displacement.hpp"
#include "player.h"

namespace devilution {

/** @brief True while the mercenary is present in the current level. */
bool IsMercenarySpawned();

/** @brief ed-3e: multiplayer games have no mercenary at all (like Diablo III). */
bool IsMercenaryAllowed();

/** @brief True while a mercenary is present in the level and may fight. */
bool IsMercenaryFighting();

/** @brief The mercenary entity (a standalone player, not part of Players[]). */
Player &GetMercenaryPlayer();

/**
 * @brief Plays the hit reaction after a monster hit the mercenary.
 * @param attacker Tile the blow came from, the mercenary turns towards it.
 */
void StartMercenaryGotHit(Point attacker);

/** @brief True when the mercenary stands on (or is stepping into) the given tile. */
bool IsMercenaryAt(Point position);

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

/**
 * @brief Reloads the mercenary's sprites and restarts its animation.
 *
 * The weapon graphic is derived from the equipped items, so every equipment change has to
 * reload the sprite set. InitPlayerGFX() drops the animation's sprite list, so the running
 * animation must be restarted afterwards or the renderer would use a freed sprite list.
 */
void RefreshMercenaryAnimation();

} // namespace devilution
