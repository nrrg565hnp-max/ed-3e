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
#include "utils/log.hpp"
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
	(void)player;
	// The rank is stored on its own and only ever raised by an actual Diablo kill.
	return static_cast<Ed3eTitleRank>(Ed3eTitleRankValue);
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

void Ed3eRaiseTitleRank(const Player &player)
{
	const int rank = static_cast<int>(Ed3eActiveDifficulty) + 1 + (Ed3eIsHardcoreHero(player) ? SoftcoreTitles : 0);
	Ed3eTitleRankValue = static_cast<uint8_t>(std::min<int>(std::max<int>(Ed3eTitleRankValue, rank), static_cast<int>(Ed3eTitleRank::King)));
}

void Ed3eAnnounceTitle(const Player &player)
{
	const Ed3eTitleRank rank = Ed3eGetTitleRank(player);
	LogInfo(StrCat("ed3e: title rank ", static_cast<int>(rank), ", difficulty ", static_cast<int>(Ed3eActiveDifficulty), ", hardcore ", Ed3eIsHardcoreHero(player) ? 1 : 0));
	if (rank == Ed3eTitleRank::None)
		return;
	InitDiabloMsg(FormatRuntime(_("You have earned the title: {:s}"), Ed3eGetTitleName(rank, Ed3eIsFemaleHero(player))));
}

} // namespace devilution
