/**
 * @file titles.cpp
 *
 * ed-3e hero titles, see titles.hpp.
 */
#include "ed3e/titles.hpp"

#include <algorithm>

#include "diablo_msg.hpp"
#include "ed3e/hardcore.hpp"
#include "ed3e/progress.hpp"
#include "tables/playerdat.hpp"
#include "utils/format.hpp"
#include "utils/language.h"
#include "utils/str_cat.hpp"

namespace devilution {
namespace {

constexpr int SoftcoreTitles = 3;

/** Male and female name of every rank, in the order of Ed3eTitleRank. */
constexpr const char *MaleTitles[] = {
	"",
	// TRANSLATORS: Hero title for beating Diablo on normal difficulty (softcore).
	N_("Sir"),
	// TRANSLATORS: Hero title for beating Diablo on nightmare difficulty (softcore).
	N_("Lord"),
	// TRANSLATORS: Hero title for beating Diablo on hell difficulty (softcore).
	N_("Baron"),
	// TRANSLATORS: Hero title for beating Diablo on normal difficulty (hardcore).
	N_("Count"),
	// TRANSLATORS: Hero title for beating Diablo on nightmare difficulty (hardcore).
	N_("Duke"),
	// TRANSLATORS: Hero title for beating Diablo on hell difficulty (hardcore).
	N_("King"),
};

constexpr const char *FemaleTitles[] = {
	"",
	// TRANSLATORS: Hero title for beating Diablo on normal difficulty (softcore), female hero.
	N_("Dame"),
	// TRANSLATORS: Hero title for beating Diablo on nightmare difficulty (softcore), female hero.
	N_("Lady"),
	// TRANSLATORS: Hero title for beating Diablo on hell difficulty (softcore), female hero.
	N_("Baroness"),
	// TRANSLATORS: Hero title for beating Diablo on normal difficulty (hardcore), female hero.
	N_("Countess"),
	// TRANSLATORS: Hero title for beating Diablo on nightmare difficulty (hardcore), female hero.
	N_("Duchess"),
	// TRANSLATORS: Hero title for beating Diablo on hell difficulty (hardcore), female hero.
	N_("Queen"),
};

Ed3eTitleRank ClampRank(int rank)
{
	if (rank <= 0)
		return Ed3eTitleRank::None;
	if (rank > static_cast<int>(Ed3eTitleRank::King))
		return Ed3eTitleRank::King;
	return static_cast<Ed3eTitleRank>(rank);
}

} // namespace

bool Ed3eIsFemaleHero(const Player &player)
{
	// The design table says the warrior and the sorcerer are male and the rogue is female; the
	// Hellfire classes follow the same split (bard female, monk and barbarian male).
	return player._pClass == HeroClass::Rogue || player._pClass == HeroClass::Bard;
}

Ed3eTitleRank Ed3eTitleRankFromProgress(int diabloKillLevel, bool hardcore)
{
	// pDiabloKillLevel is 0 before the first kill and then the beaten difficulty plus one, and
	// it is only ever raised, so the title cannot go down.
	const int conquered = std::min(diabloKillLevel, SoftcoreTitles);
	if (conquered <= 0)
		return Ed3eTitleRank::None;
	return ClampRank(conquered + (hardcore ? SoftcoreTitles : 0));
}

Ed3eTitleRank Ed3eGetTitleRank(const Player &player)
{
	// Two sources, whichever is higher: the engine's pDiabloKillLevel and ed-3e's own
	// "difficulty completed" flags. The flags are what the difficulty menu unlocks on, so the
	// title follows exactly the difficulties the hero has actually beaten.
	int conquered = 0;
	for (int d = 0; d < Ed3eDifficultyCount; d++) {
		if (Ed3eProgress[d].completed != 0)
			conquered = std::max(conquered, d + 1);
	}
	conquered = std::max<int>(conquered, player.pDiabloKillLevel);
	return Ed3eTitleRankFromProgress(conquered, Ed3eIsHardcoreHero(player));
}

std::string_view Ed3eGetTitleName(Ed3eTitleRank rank, bool female)
{
	const int index = static_cast<int>(rank);
	if (index <= 0 || index > static_cast<int>(Ed3eTitleRank::King))
		return {};
	return _(female ? FemaleTitles[index] : MaleTitles[index]);
}

std::string Ed3eTitledName(std::string_view name, Ed3eTitleRank rank, bool female)
{
	if (rank == Ed3eTitleRank::None)
		return std::string { name };
	// The title goes in front of the name, the expert marker stays behind it.
	return StrCat(Ed3eGetTitleName(rank, female), " ", name);
}

std::string Ed3eGetTitledPlayerName(const Player &player)
{
	return Ed3eTitledName(player._pName, Ed3eGetTitleRank(player), Ed3eIsFemaleHero(player));
}

void Ed3eSyncDiabloKillLevel(Player &player)
{
	int conquered = player.pDiabloKillLevel;
	for (int d = 0; d < Ed3eDifficultyCount; d++) {
		if (Ed3eProgress[d].completed != 0)
			conquered = std::max(conquered, d + 1);
	}
	player.pDiabloKillLevel = static_cast<uint8_t>(std::min<int>(conquered, SoftcoreTitles));
}

void Ed3eAnnounceTitle(const Player &player)
{
	const Ed3eTitleRank rank = Ed3eGetTitleRank(player);
	if (rank == Ed3eTitleRank::None)
		return;
	InitDiabloMsg(FormatRuntime(_("You have earned the title: {:s}"), Ed3eGetTitleName(rank, Ed3eIsFemaleHero(player))));
}

} // namespace devilution
