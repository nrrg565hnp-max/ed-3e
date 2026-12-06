/**
 * @file revive.hpp
 *
 * ed-3e revive: the Resurrect spell raises a monster corpse as a temporary ally.
 *
 * One revived monster at a time: raising another one removes the previous one without leaving a
 * corpse behind (a removed revive therefore cannot be raised again). Unique (gold) monsters
 * cannot be revived. The revived monster keeps its own statistics and attack behaviour; only
 * its faction changes, so it fights the other monsters, is attacked by them, and cannot be hit
 * by the player, the mercenary or other players.
 */
#pragma once

#include "engine/point.hpp"
#include "monster.h"

namespace devilution {

struct Surface;
class Monster;

/** @brief Remembers which monster left the corpse on its tile (called from MonsterDeath). */
void Ed3eNoteMonsterCorpse(const Monster &monster);

/** @brief Forgets every corpse and removes the revived monster (new level / new game). */
void Ed3eClearReviveState();

/**
 * @brief Raises the corpse on the given tile as an ally.
 * @return true when a monster was revived.
 */
bool Ed3eReviveCorpseAt(Point tile);

/** @brief Whether a revived monster is currently alive. */
bool Ed3eHasRevivedMonster();

/** @brief The revived monster, or nullptr. */
Monster *Ed3eGetRevivedMonster();
/** @brief ed-3e: like Ed3eIsTrackedElemental, for the revived monster. */
bool Ed3eIsTrackedRevived(const Monster &monster);

/**
 * @brief Called when a new level is initialised: the revive does not leave its level.
 *
 * The revive carries the golem flag, so the engine would keep it across a level change together
 * with its stale monster type index, which broke the level it was carried into.
 */
void Ed3eOnLevelChanged();

/**
 * @brief Removes the revive and forgets it, without clearing the corpse knowledge.
 *
 * Used when another minion takes the single companion slot.
 */
void Ed3eForgetRevive();

/** @brief The revived monster died (no corpse): the revive is gone for good. */
void Ed3eOnReviveDied();

/** @brief Keeps the stored hit points of the revive up to date. */
void Ed3eUpdateReviveHealth();

/**
 * @brief Ends the revive once the player left its level.
 *
 * Called every frame. Revisiting a level reuses the monsters that are still in memory, so a
 * revive would otherwise still be standing there when the player comes back.
 */
void Ed3eCheckReviveLevel();

/**
 * @brief Steers the revived monster toward the player when it lags behind.
 *
 * Called once per game tick after the monster AI ran. Combat, wandering and everything else stay
 * with the monster's own AI, so the revive attacks exactly like the creature it was.
 */
void Ed3eTickRevivedMonster();

/** @brief Draws the revive portrait (monster picture and health bar) under the mercenary one. */
void Ed3eDrawRevivePortrait(const Surface &out);

} // namespace devilution
