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

#include <algorithm>
#include <cstring>

#include "control/control.hpp"
#include "cursor.h"
#include "diablo.h"
#include "ed3e/mercenary_entity.hpp"
#include "ed3e/mercenary_panel.hpp"
#include "engine/lighting_defs.hpp"
#include "inv.h"
#include "items.h"
#include "panels/ui_panels.hpp"
#include "player.h"
#include "utils/fixed_point.hpp"

namespace devilution {

namespace {

/**
 * @brief Sets the mercenary's attribute values so the engine's item code has something to work with.
 *
 * The values include the mercenary's automatic attribute growth, so the engine's own requirement
 * check (CalcSelfItems()) marks the gear it can not wear exactly like it does for the player.
 */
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

} // namespace

void RefreshMercenaryStats()
{
	Player &merc = GetMercenaryPlayer();
	// ed-3e: the mercenary has no light of its own, the invalid id keeps the engine's light
	// code away from the slots of the real players.
	merc.lightId = NO_LIGHT;
	// ed-3e: the real hit points live in the profile, but the player object needs a life value
	// as well - the engine treats a player without life as dead, and InitPlayerGFX() then loads
	// the death animation and drops the weapon graphic, which made the mercenary look unarmed.
	const Fixed26_6 life = Fixed26_6::fromInt(std::max(1, MercenaryHitPoints()));
	merc._pMaxHPBase = life;
	merc._pHPBase = life;
	// CalcPlrInv() runs CalcSelfItems() with the mercenary's attributes, so the gear it is not
	// strong/magical/dextrous enough for is flagged unusable - and then gives no bonuses, exactly
	// like the player's own sheet.
	CalcPlrInv(merc, false);
}

bool MercenaryCanEquipItem(MercenaryClass cls, const Item &item)
{
	// ed-3e: like the hero, the mercenary refuses to wear something nobody has identified yet.
	if (!Ed3eItemIsKnown(item))
		return false;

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

	for (int slot = 0; slot < NUM_INVLOC; slot++)
		merc.InvBody[slot] = profile.equipment[slot];

	// ed-3e: the "usable" flag is computed, never assumed: CalcPlrInv() marks the equipped items
	// (through CalcSelfItems()) and the backpack items that the mercenary cannot wear, is not
	// strong enough for, or that are not identified yet. It also has to run after the items are in
	// place - it used to run before them and every item was reset to "usable" afterwards, which is
	// why a freshly identified item kept looking red until the next click on the panel.
	CalcPlrInv(merc, false);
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

	// ed-3e: the equipped weapon decides the sprite set and the animation frame counts, so the
	// item values (and with them the weapon graphic) are recalculated before the animation restarts.
	RefreshMercenaryStats();
	RefreshMercenaryAnimation();
	PushMercenaryInventory();
}

} // namespace devilution
