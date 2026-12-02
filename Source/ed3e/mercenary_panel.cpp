/**
 * @file mercenary_panel.cpp
 *
 * ed-3e mercenary panels. For now this is the stats panel (default key O); the
 * backpack panel is added next to it.
 */
#include "ed3e/mercenary_panel.hpp"

#include <string>

#include "DiabloUI/ui_flags.hpp"
#include "control/control.hpp"
#include "diablo.h"
#include "ed3e/mercenary.hpp"
#include "ed3e/mercenary_entity.hpp"
#include "ed3e/mercenary_inventory.hpp"
#include "engine/render/primitive_render.hpp"
#include "engine/render/text_render.hpp"
#include "engine/surface.hpp"
#include "inv.h"
#include "panels/charpanel.hpp"
#include "panels/quest_log.hpp"
#include "player.h"
#include "utils/language.h"

namespace devilution {

bool MercenaryStatsOpen = false;
bool MercenaryInventoryOpen = false;

void CloseMercenaryPanels()
{
	MercenaryStatsOpen = false;
	MercenaryInventoryOpen = false;
}

void ToggleMercenaryStatsPanel()
{
	if (!IsMercenaryAllowed() || !MercenaryStateData.hired)
		return;

	if (!MercenaryStatsOpen) {
		CloseCharPanel();
		QuestLogIsOpen = false;
		// ed-3e: the panel that is opened last is the one that is shown, so the other
		// mercenary panel has to give way.
		MercenaryInventoryOpen = false;
	}
	MercenaryStatsOpen = !MercenaryStatsOpen;
}

void ToggleMercenaryInventoryPanel()
{
	if (!IsMercenaryAllowed() || !MercenaryStateData.hired)
		return;

	if (!MercenaryInventoryOpen) {
		CloseCharPanel();
		QuestLogIsOpen = false;
		// ed-3e: the panel that is opened last is the one that is shown.
		MercenaryStatsOpen = false;
	}
	MercenaryInventoryOpen = !MercenaryInventoryOpen;
}

void DrawMercenaryInventoryPanel(const Surface &out)
{
	if (!MercenaryInventoryOpen || !MercenaryStateData.hired)
		return;

	// ed-3e: the same paper doll and backpack the player's inventory panel uses.
	DrawMercenaryEquipmentPanel(out);
}

void DrawMercenaryStatsPanel(const Surface &out)
{
	if (!MercenaryStatsOpen || !MercenaryStateData.hired)
		return;

	// ed-3e: the same sheet the player's character panel uses, minus the fields a
	// mercenary does not have (experience, next level, gold, points, mana).
	DrawMercenaryChr(out);
}

} // namespace devilution
