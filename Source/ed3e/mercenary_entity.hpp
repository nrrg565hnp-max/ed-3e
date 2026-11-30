#pragma once

#include "ed3e/mercenary.hpp"
#include "engine/displacement.hpp"
#include "player.h"

namespace devilution {

/** @brief True while the mercenary is present in the current level. */
bool IsMercenarySpawned();

/**
 * @brief True when the mercenary of this client actually fights.
 *
 * Only the owner of the game (single player, or the host in multiplayer) runs the
 * mercenary; guests only see the host's mercenary as a remote entity.
 */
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
 * @brief Stores the mercenary state received from the game host (guests only).
 *
 * The guests do not own a mercenary during a multiplayer game; they render the host's
 * mercenary next to the host's character.
 */
void SetRemoteMercenaryState(bool hired, MercenaryClass cls, int hitPoints);

/** @brief Sends the mercenary state to the guests (host side, rate limited). */
void SendMercenaryStateToGuests();

} // namespace devilution
