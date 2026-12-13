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
#include <string>

#include "ed3e/build_flags.hpp"
#include "player.h"
#include "sound_effect_enums.h"

namespace devilution {

struct Monster;

/** @brief True once the portal of this game has been opened. */
extern bool Ed3eCowPortalOpened;

/** @brief True while the player is on the cow level. */
bool Ed3eInCowLevel();

/**
 * @brief True when the cow level can be entered at all.
 *
 * The cow graphics come out of the player's own Diablo II archives, so without d2data.mpq and
 * d2exp.mpq the level stays closed.
 */
bool Ed3eCowLevelAvailable();

/** @brief True when Cain can open the way: Diablo is dead in this difficulty and no portal is open. */
bool Ed3eCowPortalPending();

/** @brief Resets the per-game cow state (called when a game starts). */
void Ed3eResetCowPortal();

/** @brief Talking to Cain opens the portal once Diablo is dead in this difficulty. */
void Ed3eCowCainTalked(Player &player);

/** @brief Adds the "open the cow level portal" entry to Cain's dialog once it is available. */
void Ed3eRegisterCowLevelDialogOption();

/** @brief Fills the current level with cows (called while the cow level is created). */
void Ed3eSpawnCows();

/** @brief Re-places the cows that were alive when the level was left. */
void Ed3eSpawnCowSurvivors();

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

/** @brief True when the given tile is the portal that leads back to town. */
bool Ed3eIsCowExitPosition(Point position);

/**
 * @brief Town tile the player should return to after the cow level.
 *
 * @return false when the next return is not a cow level return.
 */
bool Ed3eCowReturnPosition(Point &position);

/** @brief ed-3e: remembers where a cow level entered through a town portal must return to. */
void Ed3eSetCowReturnPosition(Point position);

/** @brief Finishes the cow return: the town load has used the remembered position. */
void Ed3eClearCowReturn();

#if ED3E_TEST_BUILD
/** @brief Self-check of the counter rules, returns true when every rule holds. */
bool Ed3eCowSelfCheck();

/** @brief Loads the cow sprites and describes the resulting sheets (test build self-check). */
std::string Ed3eCowSpriteReport();

/** @brief Temporary diagnostics: logs the state of a cow monster right before it is drawn. */
void Ed3eDebugCowMonster(const Monster &monster);

/** @brief Temporary diagnostics: logs the sprite geometry used for a cow. */
void Ed3eDebugCowSprite(const ClxSprite &sprite, const Displacement &offset);
#endif // ED3E_TEST_BUILD

} // namespace devilution
