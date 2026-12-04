/** @file gold_pile.cpp
 *
 * ed-3e gold pile. Gold keeps using the engine's gold item so none of the money handling has
 * to change, but the pile lives outside the inventory: it takes no grid cell and does not count
 * towards _pNumInv, it can not be grabbed, and the inventory panel shows the amount in its own
 * field instead.
 */
#include "ed3e/gold_pile.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdlib>

#include "inv.h"
#include "player.h"

namespace devilution {

namespace {

/**
 * @brief Inventory list slot that holds the pile.
 *
 * Player::InvList has one slot per grid cell plus this one, so a full backpack still has room
 * for the pile and every grid cell stays usable. The pile must never be part of _pNumInv, or
 * the engine could place an item into its slot.
 */
constexpr int GoldPileSlot = InventoryGridCells;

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
	// A save written by an older build may still carry the pile inside the item list.
	for (int i = 0; i < player._pNumInv; i++) {
		if (player.InvList[i]._itype == ItemType::Gold)
			return i;
	}
	if (player.InvList[GoldPileSlot]._itype == ItemType::Gold)
		return GoldPileSlot;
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

	// Gold that still sits in the item list (vanilla saves, saves from older ed-3e builds) is
	// collected into the pile slot and removed, so it never occupies a grid cell.
	int64_t listGold = 0;
	for (int i = 0; i < player._pNumInv;) {
		if (player.InvList[i]._itype != ItemType::Gold) {
			i++;
			continue;
		}
		listGold += player.InvList[i]._ivalue;
		player.RemoveInvItem(i, /*calcScrolls=*/false);
	}

	// The packed gold value, the gold items and the pile all describe the same money, so take the
	// largest of them instead of adding them: a save written with the pile outside the list has no
	// gold items at all, and its money only exists in _pGold. Never taking a smaller value also
	// means a stale _pGold can not wipe the pile.
	Item &pile = player.InvList[GoldPileSlot];
	const int64_t pileGold = pile._itype == ItemType::Gold ? pile._ivalue : 0;
	const int64_t total = std::max<int64_t>({ static_cast<int64_t>(player._pGold), listGold, pileGold });
	MakeGoldStack(pile, static_cast<int>(std::min<int64_t>(total, Ed3eGoldPileLimit)));

	if (pile._ivalue < 0)
		pile._ivalue = 0;
	SetPlrHandGoldCurs(pile);

	// Repair a save written by a build that let the item list overflow into the belt: the count
	// can not legitimately exceed the number of grid cells, and no cell may point past the list.
	while (player._pNumInv > InventoryGridCells)
		player.RemoveInvItem(player._pNumInv - 1, /*calcScrolls=*/false);
	for (int8_t &cell : player.InvGrid) {
		const int index = std::abs(cell) - 1;
		if (cell != 0 && (index < 0 || index >= player._pNumInv))
			cell = 0;
	}

	player._pGold = CalculateGold(player);
}

void Ed3eAddGoldToPile(int amount)
{
	if (amount <= 0)
		return;
	Player &player = *MyPlayer;
	if (Ed3eGoldPileIndex() < 0)
		Ed3eEnsureGoldPile();
	Item &pile = player.InvList[GoldPileSlot];
	if (pile._itype != ItemType::Gold)
		return;
	const int64_t total = static_cast<int64_t>(pile._ivalue) + amount;
	pile._ivalue = static_cast<int>(std::min<int64_t>(total, Ed3eGoldPileLimit));
	SetPlrHandGoldCurs(pile);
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
	Item &pile = player.InvList[index];
	if (pile._ivalue <= 0)
		return 0;
	const int taken = std::min(amount, pile._ivalue);
	pile._ivalue -= taken;
	SetPlrHandGoldCurs(pile);
	player._pGold = CalculateGold(player);
	return taken;
}

} // namespace devilution
