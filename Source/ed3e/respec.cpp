/**
 * @file respec.cpp
 *
 * ed-3e attribute reset. Only the base attributes are touched: the current values, life,
 * mana, carrying capacity, item requirements and the weapon graphics are all derived from
 * them, so a single CalcPlrInv() after the change puts everything back in sync.
 */
#include "ed3e/respec.hpp"

#include <algorithm>

#include "items.h"
#include "player.h"
#include "tables/playerdat.hpp"

namespace devilution {

namespace {

/** @brief Points the player put into the four attributes on top of the class starting values. */
int SpentAttributePoints(const Player &player)
{
	const ClassAttributes &startingAttributes = player.getClassAttributes();
	return (player._pBaseStr - startingAttributes.baseStr)
	    + (player._pBaseMag - startingAttributes.baseMag)
	    + (player._pBaseDex - startingAttributes.baseDex)
	    + (player._pBaseVit - startingAttributes.baseVit);
}

} // namespace

bool Ed3eHasSpentAttributePoints(const Player &player)
{
	return SpentAttributePoints(player) > 0;
}

Ed3eAttributeResetResult Ed3eResetAttributes(Player &player)
{
	const ClassAttributes &startingAttributes = player.getClassAttributes();
	const int spentPoints = SpentAttributePoints(player);
	if (spentPoints <= 0)
		return Ed3eAttributeResetResult::NothingToReset;

	player._pBaseStr = startingAttributes.baseStr;
	player._pBaseMag = startingAttributes.baseMag;
	player._pBaseDex = startingAttributes.baseDex;
	player._pBaseVit = startingAttributes.baseVit;

	// Every point that went into the attributes goes back into the pool. A level 50 hero has at
	// most 245 of them, so the byte sized pool cannot really overflow - clamp anyway.
	player._pStatPts = static_cast<uint8_t>(std::min(255, static_cast<int>(player._pStatPts) + spentPoints));

	CalcPlrInv(player, true);

	// Lowering vitality or magic lowers the maximums, so the current values follow them down.
	player._pHitPoints = std::min(player._pHitPoints, player._pMaxHP);
	player._pMana = std::min(player._pMana, player._pMaxMana);
	return Ed3eAttributeResetResult::Done;
}

} // namespace devilution
