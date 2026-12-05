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

/** @brief Draws the revive portrait (monster picture and health bar) under the mercenary one. */
void Ed3eDrawRevivePortrait(const Surface &out);

} // namespace devilution
