/**
 * @file expansion.cpp
 *
 * ed-3e: expansion and classic (non-expansion) heroes, see expansion.hpp.
 */
#include "ed3e/expansion.hpp"

#include "ed3e/d2_art.hpp"
#include "game_mode.hpp"
#include "player.h"

namespace devilution {

bool Ed3eExpansionArtAvailable()
{
	return Ed3eD2ArchivesPresent();
}

bool Ed3eHeroIsExpansion()
{
	return MyPlayer != nullptr && MyPlayer->pExpansion;
}

int Ed3eDifficultyResistPenalty()
{
	// A classic hero plays without the expansion content, and that includes the difficulty
	// penalty.
	if (!Ed3eHeroIsExpansion())
		return 0;

	switch (sgGameInitInfo.nDifficulty) {
	case DIFF_NIGHTMARE:
		return Ed3eNightmareResistPenalty;
	case DIFF_HELL:
		return Ed3eHellResistPenalty;
	default:
		return 0;
	}
}

} // namespace devilution
