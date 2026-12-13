/**
 * @file expansion.cpp
 *
 * ed-3e: expansion and classic (non-expansion) heroes, see expansion.hpp.
 */
#include "ed3e/expansion.hpp"

#include "ed3e/d2_art.hpp"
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

} // namespace devilution
