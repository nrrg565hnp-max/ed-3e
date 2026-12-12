/**
 * @file cow_level.hpp
 *
 * ed-3e: the secret cow level entry, see docs/奶牛关设计.md.
 *
 * After Diablo has been defeated in the current difficulty the town cows can be "milked": every
 * click that actually plays a moo counts once (the vanilla `TalkToCow` already refuses clicks while
 * a moo is still playing). When the counter reaches `Ed3eCowPortalClicksNeeded` the hero says a
 * line and the portal opens.
 */
#pragma once

#include <cstdint>

#include "player.h"
#include "sound_effect_enums.h"

namespace devilution {

/** @brief Number of moos needed to open the portal (the user left the value open; easy to change). */
constexpr int Ed3eCowPortalClicksNeeded = 13;

/** @brief Moo counter of the current game, shared by every town cow. */
extern int Ed3eCowClicks;
/** @brief True once the portal of this game has been opened. */
extern bool Ed3eCowPortalOpened;

/** @brief True when the cows can be milked: Diablo is dead in this difficulty and no portal is open. */
bool Ed3eCowPortalPending();

/** @brief Resets the per-game cow state (called when a game starts). */
void Ed3eResetCowPortal();

/**
 * @brief Registers one moo and opens the portal once the counter is full.
 *
 * @return true when this moo opened the portal.
 */
bool Ed3eCowMooed(Player &player);

/** @brief Fills the current level with cows (called while the cow level is created). */
void Ed3eSpawnCows();

/** @brief Warps the player into the secret cow level. */
void Ed3eEnterCowLevel();

/** @brief Opens the town portal to the cow level (called once the moo counter is full). */
void Ed3eOpenCowPortal();

/** @brief Per frame check: walking onto the open portal enters the cow level. */
void Ed3eCowPortalTick();

/** @brief Called once the cow level is created: opens the way back to town. */
void Ed3eCowLevelLoaded();

/** @brief Per frame check: standing on the exit tile returns to town. */
void Ed3eCowExitTick();

/** @brief Returns to town when the player is in the cow level, otherwise does nothing. */
void Ed3eLeaveCowLevel();

/** @brief True when the given tile is the town portal that leads to the cow level. */
bool Ed3eIsCowPortalPosition(Point position);

/** @brief Self-check of the counter rules, returns true when every rule holds. */
bool Ed3eCowSelfCheck();

} // namespace devilution
