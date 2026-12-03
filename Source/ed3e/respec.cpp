/**
 * @file respec.cpp
 *
 * ed-3e attribute reset. The base attributes are handed back to the class starting values and the
 * life/mana bases are recomputed from scratch, so a hero can never end up with more life than the
 * class formula allows no matter how often the attributes are reset.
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

	// Undo the attribute points one attribute at a time. ModifyPlr* is what the character screen
	// uses to spend them, so the item requirement cache, the weapon graphics and (in multiplayer)
	// the values the other players know all follow along.
	const int removeStr = player._pBaseStr - startingAttributes.baseStr;
	const int removeMag = player._pBaseMag - startingAttributes.baseMag;
	const int removeDex = player._pBaseDex - startingAttributes.baseDex;
	const int removeVit = player._pBaseVit - startingAttributes.baseVit;
	if (removeStr > 0)
		ModifyPlrStr(player, -removeStr);
	if (removeMag > 0)
		ModifyPlrMag(player, -removeMag);
	if (removeDex > 0)
		ModifyPlrDex(player, -removeDex);
	if (removeVit > 0)
		ModifyPlrVit(player, -removeVit);

	// Recompute what the hero's own pools should be for these attributes instead of only reversing
	// the delta: a hero that was reset before this fix carries the life that the old reset handed
	// out twice, and this puts him back on the class curve. calculateBaseLife()/calculateBaseMana()
	// are the same formulas CreatePlayer() and the level up use.
	player._pMaxHPBase = player.calculateBaseLife();
	player._pMaxManaBase = player.calculateBaseMana();
	player._pHPBase = std::min(player._pHPBase, player._pMaxHPBase);
	player._pManaBase = std::min(player._pManaBase, player._pMaxManaBase);

	// Every point that went into the attributes goes back into the pool. A level 50 hero has at
	// most 245 of them, so the byte sized pool cannot really overflow - clamp anyway.
	player._pStatPts = static_cast<uint8_t>(std::min(255, static_cast<int>(player._pStatPts) + spentPoints));

	CalcPlrInv(player, true);

	// The pools are derived from the bases above; just make sure nothing sits above its maximum.
	player._pHitPoints = std::min(player._pHitPoints, player._pMaxHP);
	player._pMana = std::min(player._pMana, player._pMaxMana);
	return Ed3eAttributeResetResult::Done;
}

} // namespace devilution
