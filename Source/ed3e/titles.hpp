/**
 * @file titles.hpp
 *
 * ed-3e hero titles.
 *
 * Killing Diablo earns the hero a title. It depends on the difficulty the Dark Lord was beaten on,
 * on whether the hero is an expert (hardcore) hero, and on whether the hero is an expansion hero:
 *
 *   difficulty   classic ordinary   classic expert     expansion ordinary   expansion expert
 *   normal       Sir / Dame         Count / Countess   Slayer               Destroyer
 *   nightmare    Lord / Lady        Duke / Duchess     Champion             Conqueror
 *   hell         Baron / Baroness   King / Queen       Patriarch / Matriarch Guardian
 *
 * Only the hell title of an ordinary expansion hero is gendered (Patriarch / Matriarch), all other
 * expansion titles are the same for both genders; the classic ladder is gendered everywhere.
 *
 * The numeric rank is the same in both ladders (1..3 ordinary, 4..6 expert), so a hero converted
 * from classic to expansion keeps the progress it earned and only changes the words of its title.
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
	/** Ordinary hero: Diablo beaten on normal, nightmare, hell. */
	Tier1,
	Tier2,
	Tier3,
	/** Expert hero: Diablo beaten on normal, nightmare, hell. */
	Tier4,
	Tier5,
	Tier6,
};

/** @brief The highest title a hero can earn. */
constexpr Ed3eTitleRank MaxTitleRank = Ed3eTitleRank::Tier6;

/**
 * @brief The title earned by the given progress.
 * @param diabloKillLevel Player::pDiabloKillLevel (0 before the first kill, then difficulty + 1).
 * @param hardcore Whether the hero is an expert hero.
 */
[[nodiscard]] Ed3eTitleRank Ed3eTitleRankFromProgress(int diabloKillLevel, bool hardcore);

/** @brief The highest title the hero has earned, or None when Diablo is still alive. */
[[nodiscard]] Ed3eTitleRank Ed3eGetTitleRank(const Player &player);

/**
 * @brief Puts the title in front of a bare hero name.
 * @param expansion Whether the hero is an expansion hero (picks the expansion ladder).
 */
[[nodiscard]] std::string Ed3eTitledName(std::string_view name, Ed3eTitleRank rank, bool female, bool expansion);

/** @brief Whether the hero uses the female title forms (the rogue, and the Hellfire bard). */
[[nodiscard]] bool Ed3eIsFemaleHero(const Player &player);

/**
 * @brief The translated title text for a rank, gender and hero kind, e.g. "Countess".
 * @param expansion Whether the hero is an expansion hero (picks the expansion ladder).
 */
[[nodiscard]] std::string_view Ed3eGetTitleName(Ed3eTitleRank rank, bool female, bool expansion);

/** @brief "Title Name", or just the name when the hero has no title yet. */
[[nodiscard]] std::string Ed3eGetTitledPlayerName(const Player &player);

/** @brief Raises the stored title rank for a Diablo kill on the active difficulty. */
void Ed3eRaiseTitleRank(const Player &player);

/** @brief Shows the new title as a message when the hero earned one, does nothing otherwise. */
void Ed3eAnnounceTitle(const Player &player);

} // namespace devilution
