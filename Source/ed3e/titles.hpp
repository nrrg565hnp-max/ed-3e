/**
 * @file titles.hpp
 *
 * ed-3e hero titles.
 *
 * Killing Diablo earns the hero a title. The title depends on the difficulty the Dark Lord was
 * beaten on and on whether the hero is an expert (hardcore) hero:
 *
 *   difficulty            softcore              expert
 *   normal                Sir / Dame            Count / Countess
 *   nightmare             Lord / Lady           Duke / Duchess
 *   hell                  Baron / Baroness      King / Queen
 *
 * A title only ever goes up: the rank is derived from Player::pDiabloKillLevel (which is raised
 * with std::max) plus the fixed expert flag, so beating a lower difficulty again cannot take a
 * higher title away. The title is shown in front of the hero name, the expert marker stays behind
 * it.
 */
#pragma once

#include <string>
#include <string_view>

#include "player.h"

namespace devilution {

/** @brief Title ranks in ascending prestige; the numeric value is the prestige. */
enum class Ed3eTitleRank : uint8_t {
	None = 0,
	Sir,
	Lord,
	Baron,
	Count,
	Duke,
	King,
};

/**
 * @brief The title earned by the given progress.
 * @param diabloKillLevel Player::pDiabloKillLevel (0 before the first kill, then difficulty + 1).
 * @param hardcore Whether the hero is an expert hero.
 */
[[nodiscard]] Ed3eTitleRank Ed3eTitleRankFromProgress(int diabloKillLevel, bool hardcore);

/** @brief The highest title the hero has earned, or None when Diablo is still alive. */
[[nodiscard]] Ed3eTitleRank Ed3eGetTitleRank(const Player &player);

/** @brief Puts the title in front of a bare hero name. */
[[nodiscard]] std::string Ed3eTitledName(std::string_view name, Ed3eTitleRank rank, bool female);

/** @brief Whether the hero uses the female title forms (the rogue, and the Hellfire bard). */
[[nodiscard]] bool Ed3eIsFemaleHero(const Player &player);

/** @brief The translated title text for a rank and gender, e.g. "Countess". */
[[nodiscard]] std::string_view Ed3eGetTitleName(Ed3eTitleRank rank, bool female);

/** @brief "Title Name", or just the name when the hero has no title yet. */
[[nodiscard]] std::string Ed3eGetTitledPlayerName(const Player &player);

/**
 * @brief Raises Player::pDiabloKillLevel to the highest completed difficulty.
 *
 * The hero selection list shows that value, so it has to follow ed-3e's completion flags even
 * for a hero whose engine side value is stale.
 */
void Ed3eSyncDiabloKillLevel(Player &player);

/** @brief Shows the new title as a message when the hero earned one, does nothing otherwise. */
void Ed3eAnnounceTitle(const Player &player);

} // namespace devilution
