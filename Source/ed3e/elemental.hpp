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
 * @brief Summons the blood knight companion for the caster (ed-3e).
 *
 * The golem spell raises a blood knight instead of a golem: a melee tank with the blood knight's
 * own hit points for the current difficulty and its own resistances, but only one point of melee
 * damage. It uses the same companion slot as the elemental and the revive, lives on one level
 * only, leaves no corpse and disappears when its owner leaves the level.
 *
 * @return false when no room or no monster graphics could be found (the spell then fizzles).
 */
bool Ed3eSummonBloodKnight(const Player &caster, Point target);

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
/**
 * @brief ed-3e: true when this monster is the companion slot's summon, even if it is dying.
 *
 * Ed3eGetElemental() hides a summon as soon as it has no life left, so comparing its result to a
 * monster that is in its death animation never matched and the death handler never cleared the
 * tracked index.
 */
bool Ed3eIsTrackedElemental(const Monster &monster);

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
