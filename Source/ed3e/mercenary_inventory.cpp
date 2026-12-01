/**
 * @file mercenary_inventory.cpp
 *
 * ed-3e mercenary equipment panel. The panel is the player's inventory art (paper doll
 * and 8x5 backpack) drawn on the left side of the screen. Everything item related is
 * handled by the engine's own inventory code: the mercenary is a real Player object
 * that is not part of Players[], so CheckInvPasteAt()/CheckInvCutAt() can place and
 * remove items in its InvBody/InvList/InvGrid exactly like they do for the player.
 *
 * The persistent data lives in MercenaryProfile (one per class), so every class keeps
 * its own equipment and backpack - hiring the same class again after the mercenary
 * died brings back the same equipment, hiring another class shows that class' gear.
 */
#include "ed3e/mercenary_inventory.hpp"

#include <cstring>

#include "control/control.hpp"
#include "cursor.h"
#include "diablo.h"
#include "ed3e/mercenary_entity.hpp"
#include "ed3e/mercenary_panel.hpp"
#include "inv.h"
#include "panels/ui_panels.hpp"
#include "player.h"

namespace devilution {

namespace {

/** @brief Sets the mercenary's attribute values so the engine's item code has something to work with. */
void ApplyMercenaryAttributes(Player &merc)
{
	const MercenaryAttributes attributes = GetActiveMercenaryAttributes();
	merc._pBaseStr = attributes.strength;
	merc._pStrength = attributes.strength;
	merc._pBaseMag = attributes.magic;
	merc._pMagic = attributes.magic;
	merc._pBaseDex = attributes.dexterity;
	merc._pDexterity = attributes.dexterity;
	merc._pBaseVit = attributes.vitality;
	merc._pVitality = attributes.vitality;
}

/**
 * @brief ed-3e: the mercenary has no attribute progression, so gear requirements are
 * ignored - the class rules of MercenaryCanEquipItem() are what limits its equipment.
 */
void MarkMercenaryItemsUsable(Player &merc)
{
	for (Item &item : merc.InvBody)
		item._iStatFlag = !item.isEmpty();
	for (Item &item : merc.InvList)
		item._iStatFlag = !item.isEmpty();
}

} // namespace

bool MercenaryCanEquipItem(MercenaryClass cls, const Item &item)
{
	switch (item._iLoc) {
	case ILOC_HELM:
	case ILOC_ARMOR:
	case ILOC_AMULET:
	case ILOC_RING:
		return true;
	default:
		break;
	}

	if (item._itype == ItemType::Shield)
		return cls == MercenaryClass::Warrior;

	switch (item._itype) {
	case ItemType::Sword:
	case ItemType::Axe:
	case ItemType::Mace:
		// One and two handed melee weapons. Staves (`ItemType::Staff`) are not melee.
		return cls == MercenaryClass::Warrior;
	case ItemType::Bow:
		return cls == MercenaryClass::Rogue;
	case ItemType::Staff:
		return cls == MercenaryClass::Sorcerer;
	default:
		return false;
	}
}

void PullMercenaryInventory()
{
	if (!MercenaryStateData.hired)
		return;
	Player &merc = GetMercenaryPlayer();
	const MercenaryProfile &profile = ActiveMercenaryProfile();
	ApplyMercenaryAttributes(merc);

	for (Item &item : merc.InvList)
		item.clear();
	std::memset(merc.InvGrid, 0, sizeof(merc.InvGrid));
	merc._pNumInv = 0;

	// The profile keeps the items in list order; InvGrid references them as +/- (index + 1).
	// Old saves may contain gaps in the list, so copy the used items densely and remap the
	// grid references to keep the engine's "the list is packed" invariant.
	int8_t remappedIndex[MercenaryInventoryCells] = {};
	for (int i = 0; i < MercenaryInventoryCells; i++) {
		if (profile.inventory[i].isEmpty())
			continue;
		remappedIndex[i] = static_cast<int8_t>(merc._pNumInv + 1);
		merc.InvList[merc._pNumInv] = profile.inventory[i];
		merc.InvList[merc._pNumInv]._iStatFlag = true;
		merc._pNumInv++;
	}
	for (int cell = 0; cell < InventoryGridCells; cell++) {
		const int8_t reference = profile.grid[cell];
		if (reference == 0)
			continue;
		const int oldIndex = std::abs(reference) - 1;
		if (oldIndex < 0 || oldIndex >= MercenaryInventoryCells || remappedIndex[oldIndex] == 0)
			continue;
		merc.InvGrid[cell] = reference > 0 ? remappedIndex[oldIndex] : static_cast<int8_t>(-remappedIndex[oldIndex]);
	}

	for (int slot = 0; slot < NUM_INVLOC; slot++) {
		merc.InvBody[slot] = profile.equipment[slot];
		merc.InvBody[slot]._iStatFlag = !merc.InvBody[slot].isEmpty();
	}
}

void PushMercenaryInventory()
{
	MercenaryProfile &profile = ActiveMercenaryProfile();
	const Player &merc = GetMercenaryPlayer();

	for (Item &item : profile.inventory)
		item.clear();
	for (int i = 0; i < MercenaryInventoryCells; i++) {
		if (i < merc._pNumInv)
			profile.inventory[i] = merc.InvList[i];
	}
	std::memcpy(profile.grid, merc.InvGrid, sizeof(profile.grid));
	for (int slot = 0; slot < NUM_INVLOC; slot++)
		profile.equipment[slot] = merc.InvBody[slot];
}

void DrawMercenaryEquipmentPanel(const Surface &out)
{
	if (!MercenaryInventoryOpen || !MercenaryStateData.hired || !IsMercenarySpawned())
		return;

	DrawInvAt(out, GetPanelPosition(UiPanels::Character, { 0, 0 }), GetMercenaryPlayer(), pcursmercinvitem);
}

void MercenaryEquipmentClick(bool isShiftHeld, bool isCtrlHeld)
{
	if (!MercenaryInventoryOpen || !MercenaryStateData.hired || !IsMercenarySpawned())
		return;

	Player &merc = GetMercenaryPlayer();
	Player &me = *MyPlayer;
	if (me._pmode > PM_WALK_SIDEWAYS)
		return;

	const Point panelPosition = GetPanelPosition(UiPanels::Character, { 0, 0 });
	if (!me.HoldItem.isEmpty()) {
		// Place the item the player is holding into the mercenary's equipment or backpack.
		// CheckInvPasteAt() gives the item it displaced back in merc.HoldItem.
		merc.HoldItem = me.HoldItem;
		me.HoldItem.clear();
		CheckInvPasteAt(merc, MousePosition, panelPosition);
		me.HoldItem = merc.HoldItem;
		merc.HoldItem.clear();
	} else {
		// Pick up (or auto move) the item under the cursor in the mercenary's panel.
		CheckInvCutAt(merc, MousePosition, isShiftHeld, isCtrlHeld, panelPosition);
		me.HoldItem = merc.HoldItem;
		merc.HoldItem.clear();
	}

	if (!me.HoldItem.isEmpty()) {
		NewCursor(me.HoldItem);
	} else {
		NewCursor(CURSOR_HAND);
	}

	CalcPlrInv(merc, true);
	MarkMercenaryItemsUsable(merc);
	// The equipped weapon decides the sprite set and the animation frame counts.
	RefreshMercenaryAnimation();
	PushMercenaryInventory();
}

} // namespace devilution
