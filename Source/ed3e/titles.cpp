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

constexpr int ExpertTitles = 3;

/**
 * @brief Male and female name of every rank, in the order of Ed3eTitleRank.
 *
 * Two ladders share the rank numbers: a classic hero gets the Diablo titles, an expansion hero the
 * Diablo II ones. The expansion ladder is only gendered on hell (Patriarch / Matriarch), so the
 * male and female tables repeat the same string there.
 */
constexpr const char *ClassicMaleTitles[] = {
	"",
	// TRANSLATORS: Hero title of a classic (non-expansion) hero that beat Diablo on normal.
	N_("Sir"),
	// TRANSLATORS: Hero title of a classic (non-expansion) hero that beat Diablo on nightmare.
	N_("Lord"),
	// TRANSLATORS: Hero title of a classic (non-expansion) hero that beat Diablo on hell.
	N_("Baron"),
	// TRANSLATORS: Hero title of a classic (non-expansion) expert hero that beat Diablo on normal.
	N_("Count"),
	// TRANSLATORS: Hero title of a classic (non-expansion) expert hero that beat Diablo on nightmare.
	N_("Duke"),
	// TRANSLATORS: Hero title of a classic (non-expansion) expert hero that beat Diablo on hell.
	N_("King"),
};

constexpr const char *ClassicFemaleTitles[] = {
	"",
	N_("Dame"),
	N_("Lady"),
	N_("Baroness"),
	N_("Countess"),
	N_("Duchess"),
	N_("Queen"),
};

constexpr const char *ExpansionMaleTitles[] = {
	"",
	// TRANSLATORS: Hero title of an expansion hero that beat Diablo on normal.
	N_("Slayer"),
	// TRANSLATORS: Hero title of an expansion hero that beat Diablo on nightmare.
	N_("Champion"),
	// TRANSLATORS: Hero title of an expansion hero that beat Diablo on hell (male hero).
	N_("Patriarch"),
	// TRANSLATORS: Hero title of an expansion expert hero that beat Diablo on normal.
	N_("Destroyer"),
	// TRANSLATORS: Hero title of an expansion expert hero that beat Diablo on nightmare.
	N_("Conqueror"),
	// TRANSLATORS: Hero title of an expansion expert hero that beat Diablo on hell.
	N_("Guardian"),
};

constexpr const char *ExpansionFemaleTitles[] = {
	"",
	N_("Slayer"),
	N_("Champion"),
	N_("Matriarch"),
	N_("Destroyer"),
	N_("Conqueror"),
	N_("Guardian"),
};

const char *const *TitleTable(bool female, bool expansion)
{
	if (expansion)
		return female ? ExpansionFemaleTitles : ExpansionMaleTitles;
	return female ? ClassicFemaleTitles : ClassicMaleTitles;
}

Ed3eTitleRank ClampRank(int rank)
{
	if (rank <= 0)
		return Ed3eTitleRank::None;
	if (rank > static_cast<int>(MaxTitleRank))
		return MaxTitleRank;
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
	const int conquered = std::min(diabloKillLevel, ExpertTitles);
	if (conquered <= 0)
		return Ed3eTitleRank::None;
	return ClampRank(conquered + (hardcore ? ExpertTitles : 0));
}

Ed3eTitleRank Ed3eGetTitleRank(const Player &player)
{
	(void)player;
	// The rank is stored on its own and only ever raised by an actual Diablo kill.
	return static_cast<Ed3eTitleRank>(Ed3eTitleRankValue);
}

std::string_view Ed3eGetTitleName(Ed3eTitleRank rank, bool female, bool expansion)
{
	const int index = static_cast<int>(rank);
	if (index <= 0 || index > static_cast<int>(MaxTitleRank))
		return {};
	return _(TitleTable(female, expansion)[index]);
}

std::string Ed3eTitledName(std::string_view name, Ed3eTitleRank rank, bool female, bool expansion)
{
	if (rank == Ed3eTitleRank::None)
		return std::string { name };
	// The title goes in front of the name, the expert marker stays behind it.
	return StrCat(Ed3eGetTitleName(rank, female, expansion), " ", name);
}

std::string Ed3eGetTitledPlayerName(const Player &player)
{
	return Ed3eTitledName(player._pName, Ed3eGetTitleRank(player), Ed3eIsFemaleHero(player), player.pExpansion);
}

void Ed3eRaiseTitleRank(const Player &player)
{
	const int rank = static_cast<int>(Ed3eActiveDifficulty) + 1 + (Ed3eIsHardcoreHero(player) ? ExpertTitles : 0);
	Ed3eTitleRankValue = static_cast<uint8_t>(std::min<int>(std::max<int>(Ed3eTitleRankValue, rank), static_cast<int>(MaxTitleRank)));
}

void Ed3eAnnounceTitle(const Player &player)
{
	const Ed3eTitleRank rank = Ed3eGetTitleRank(player);
	LogInfo(StrCat("ed3e: title rank ", static_cast<int>(rank), ", difficulty ", static_cast<int>(Ed3eActiveDifficulty), ", hardcore ", Ed3eIsHardcoreHero(player) ? 1 : 0, ", expansion ", player.pExpansion ? 1 : 0));
	if (rank == Ed3eTitleRank::None)
		return;
	InitDiabloMsg(FormatRuntime(_("You have earned the title: {:s}"), Ed3eGetTitleName(rank, Ed3eIsFemaleHero(player), player.pExpansion)));
}

} // namespace devilution
