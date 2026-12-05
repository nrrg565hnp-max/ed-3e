#pragma once

#include "engine/point.hpp"

namespace devilution {

struct Monster;
struct Player;
struct Surface;

/**
 * @brief Summons the elemental companion for the caster (ed-3e).
 *
 * The spell used to fire a homing missile. It now raises a real fire elemental that stays until
 * it dies or until its owner leaves the level: it follows the player like the mercenary and
 * fights monsters with fireballs.
 *
 * Only one elemental exists at a time; summoning again replaces the previous one.
 *
 * @return false when no room or no monster graphics could be found (the spell then fizzles).
 */
bool Ed3eSummonElemental(const Player &caster, Point target);

/**
 * @brief Removes every other player minion (revive, golem, older elemental).
 *
 * The revive, the golem and the elemental share one companion slot: whatever is summoned last
 * wins and the previous companion disappears without a corpse.
 */
void Ed3eClearOtherMinions();

/** @brief Draws the elemental portrait (picture and health bar) under the mercenary one. */
void Ed3eDrawElementalPortrait(const Surface &out);

/** @brief The living elemental of the local player, or nullptr. */
Monster *Ed3eGetElemental();

/** @brief True while the local player has a living elemental. */
bool Ed3eHasElemental();

/** @brief Forgets the elemental, e.g. when a new game starts. */
void Ed3eClearElementalState();

/**
 * @brief Removes the elemental when the level is replaced.
 *
 * A minion survives DeleteMonsterList (the golem flag keeps it), and its animation points into
 * the monster graphics of the level it was summoned on. After a level change those are gone, so
 * the creature has to be removed before the new level is initialised or drawing it crashes.
 */
void Ed3eElementalOnLevelChanged();

/** @brief Ends the elemental once the player left its level. Called every frame. */
void Ed3eCheckElementalLevel();

/** @brief Steers the elemental toward its owner when it lags behind. Called once per game tick. */
void Ed3eTickElemental();

/** @brief The elemental died; it leaves no corpse and never comes back. */
void Ed3eOnElementalDied();

} // namespace devilution
