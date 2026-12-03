/**
 * @file gold_pile.cpp
 *
 * ed-3e gold pile. Gold keeps using the engine's gold item so none of the money handling has
 * to change, but the pile lives outside the inventory grid: it takes no visible slot, can not
 * be grabbed and is shown in a field at the bottom of the inventory panel instead.
 */
#include "ed3e/gold_pile.hpp"

#include <algorithm>
#include <cstdint>

#include "inv.h"
#include "player.h"

namespace devilution {

namespace {

/** @brief Drops every grid reference to the given inventory list index. */
void ClearGridReferences(Player &player, int invIndex)
{
	for (int8_t &cell : player.InvGrid) {
		if (std::abs(cell) - 1 == invIndex)
			cell = 0;
	}
}

} // namespace

int Ed3eGoldPileIndex()
{
	Player &player = *MyPlayer;
	for (int i = 0; i < player._pNumInv; i++) {
		if (player.InvList[i]._itype == ItemType::Gold)
			return i;
	}
	return -1;
}

int Ed3eGoldPileValue()
{
	const int index = Ed3eGoldPileIndex();
	if (index < 0)
		return 0;
	return MyPlayer->InvList[index]._ivalue;
}

void Ed3eEnsureGoldPile()
{
	Player &player = *MyPlayer;

	// Keep the first pile, merge every other one into it. Removing an entry shifts the list, so
	// the loop always restarts from the merged index.
	int pileIndex = -1;
	for (int i = 0; i < player._pNumInv;) {
		if (player.InvList[i]._itype != ItemType::Gold) {
			i++;
			continue;
		}
		if (pileIndex < 0) {
			pileIndex = i;
			i++;
			continue;
		}
		const int64_t merged = static_cast<int64_t>(player.InvList[pileIndex]._ivalue) + player.InvList[i]._ivalue;
		player.InvList[pileIndex]._ivalue = static_cast<int>(std::min<int64_t>(merged, Ed3eGoldPileLimit));
		player.RemoveInvItem(i, /*calcScrolls=*/false);
	}

	if (pileIndex < 0) {
		// No pile at all (a save from before gold was an item, or a fresh character): create one
		// that carries the player's gold so nothing is lost.
		pileIndex = player._pNumInv;
		if (pileIndex < InventoryGridCells) {
			Item &pile = player.InvList[pileIndex];
			MakeGoldStack(pile, 0);
			player._pNumInv++;
			player.InvList[pileIndex]._ivalue = player._pGold;
			SetPlrHandGoldCurs(player.InvList[pileIndex]);
		}
	}

	if (pileIndex >= 0) {
		// The pile never sits in the grid, whichever save it came from.
		ClearGridReferences(player, pileIndex);
		// Repair a pile that a broken transfer left negative.
		if (player.InvList[pileIndex]._ivalue < 0) {
			player.InvList[pileIndex]._ivalue = 0;
			SetPlrHandGoldCurs(player.InvList[pileIndex]);
		}
	}

	player._pGold = CalculateGold(player);
}

void Ed3eAddGoldToPile(int amount)
{
	if (amount <= 0)
		return;
	Player &player = *MyPlayer;
	int index = Ed3eGoldPileIndex();
	if (index < 0) {
		Ed3eEnsureGoldPile();
		index = Ed3eGoldPileIndex();
		if (index < 0)
			return; // the inventory list itself is full, nothing sensible to do
	}
	const int64_t total = static_cast<int64_t>(player.InvList[index]._ivalue) + amount;
	player.InvList[index]._ivalue = static_cast<int>(std::min<int64_t>(total, Ed3eGoldPileLimit));
	SetPlrHandGoldCurs(player.InvList[index]);
	player._pGold = CalculateGold(player);
}

int Ed3eTakeGoldFromPile(int amount)
{
	if (amount <= 0)
		return 0;
	Player &player = *MyPlayer;
	const int index = Ed3eGoldPileIndex();
	if (index < 0)
		return 0;
	if (player.InvList[index]._ivalue <= 0)
		return 0;
	const int taken = std::min(amount, player.InvList[index]._ivalue);
	player.InvList[index]._ivalue -= taken;
	SetPlrHandGoldCurs(player.InvList[index]);
	player._pGold = CalculateGold(player);
	return taken;
}

} // namespace devilution
