/**
 * @file hardcore.hpp
 *
 * ed-3e expert (hardcore) mode. A hero created with the expert flag has one life: dying is
 * permanent. The save file is not deleted, it is marked as dead instead, so the character
 * stays visible (and deletable) on the hero selection screen.
 */
#pragma once

#include "player.h"

namespace devilution {

/**
 * @brief Whether the given hero dies permanently.
 *
 * Works in single player and multiplayer alike (like Diablo II's hardcore mode): a dead
 * expert hero is gone for good, no matter where the death happened.
 */
[[nodiscard]] bool Ed3eIsHardcoreHero(const Player &player);

/**
 * @brief Called once when the local hero has finished its death animation.
 *
 * Marks the save as dead right away, so the death survives a crash or a hard exit.
 */
void Ed3eOnHeroDied();

/**
 * @brief Ends the run of an expert hero.
 *
 * Death cannot be undone, so instead of restarting in town the player returns to the hero
 * selection screen. The save is kept and shown there as a dead character.
 */
void Ed3eEndHardcoreRun();

} // namespace devilution
