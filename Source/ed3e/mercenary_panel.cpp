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
#include "engine/render/primitive_render.hpp"
#include "engine/render/text_render.hpp"
#include "engine/surface.hpp"
#include "inv.h"
#include "panels/charpanel.hpp"
#include "panels/quest_log.hpp"
#include "player.h"
#include "utils/format.hpp"
#include "utils/str_cat.hpp"
#include "utils/language.h"

namespace devilution {

bool MercenaryStatsOpen = false;
bool MercenaryInventoryOpen = false;

namespace {

std::string_view MercenaryClassName(MercenaryClass cls)
{
	switch (cls) {
	case MercenaryClass::Warrior: return _("Warrior");
	case MercenaryClass::Rogue: return _("Rogue");
	case MercenaryClass::Sorcerer: return _("Sorcerer");
	}
	return _("Warrior");
}

} // namespace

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
		CloseInventory();
		CloseCharPanel();
		QuestLogIsOpen = false;
	}
	MercenaryStatsOpen = !MercenaryStatsOpen;
}

void ToggleMercenaryInventoryPanel()
{
	if (!IsMercenaryAllowed() || !MercenaryStateData.hired)
		return;

	if (!MercenaryInventoryOpen) {
		CloseInventory();
		CloseCharPanel();
		QuestLogIsOpen = false;
	}
	MercenaryInventoryOpen = !MercenaryInventoryOpen;
	MercenaryStatsOpen = false;
}

namespace {

std::string_view ItemLabel(const Item &item)
{
	if (item.IDidx == IDI_NONE)
		return _("-");
	return item._iIdentified ? std::string_view(item._iIName) : std::string_view(item._iName);
}

} // namespace

void DrawMercenaryInventoryPanel(const Surface &out)
{
	if (!MercenaryInventoryOpen || !MercenaryStateData.hired)
		return;

	const MercenaryProfile &profile = ActiveMercenaryProfile();

	const int x = 8;
	const int y = 20;
	const int width = 300;
	const int height = 300;
	FillRect(out, x, y, width, height, 0);

	const TextRenderOptions labelOptions {
		.flags = UiFlags::FontSize24 | UiFlags::ColorUiGold,
	};
	const TextRenderOptions valueOptions {
		.flags = UiFlags::FontSize24 | UiFlags::ColorWhite,
	};

	int line = y + 8;
	const auto printLine = [&](std::string_view label, std::string_view value) {
		DrawString(out, label, { x + 12, line }, labelOptions);
		DrawString(out, value, { x + 130, line }, valueOptions);
		line += 24;
	};

	printLine(_("Mercenaries"), MercenaryClassName(MercenaryStateData.activeClass));
	printLine(_("Helm:"), ItemLabel(profile.equipment[INVLOC_HEAD]));
	printLine(_("Armor:"), ItemLabel(profile.equipment[INVLOC_CHEST]));
	printLine(_("Amulet:"), ItemLabel(profile.equipment[INVLOC_AMULET]));
	printLine(_("Ring:"), ItemLabel(profile.equipment[INVLOC_RING_LEFT]));
	printLine(_("Ring:"), ItemLabel(profile.equipment[INVLOC_RING_RIGHT]));
	printLine(_("Weapon:"), ItemLabel(profile.equipment[INVLOC_HAND_LEFT]));
	printLine(_("Shield:"), ItemLabel(profile.equipment[INVLOC_HAND_RIGHT]));

	int items = 0;
	for (const Item &item : profile.inventory) {
		if (item.IDidx == IDI_NONE)
			continue;
		if (items >= 3)
			break;
		printLine(_("Belt:"), ItemLabel(item));
		items++;
	}
}

void DrawMercenaryStatsPanel(const Surface &out)
{
	if (!MercenaryStatsOpen || !MercenaryStateData.hired)
		return;

	const MercenaryProfile &profile = ActiveMercenaryProfile();
	const MercenaryStats stats = ComputeMercenaryStats();
	const MercenaryAttributes base = GetActiveMercenaryAttributes();

	const int x = 8;
	const int y = 20;
	const int width = 290;
	const int height = 352;
	FillRect(out, x, y, width, height, 0);

	const TextRenderOptions labelOptions {
		.flags = UiFlags::FontSize24 | UiFlags::ColorUiGold,
	};
	const TextRenderOptions valueOptions {
		.flags = UiFlags::FontSize24 | UiFlags::ColorWhite,
	};

	int line = y + 8;
	const auto printLine = [&](std::string_view label, std::string_view value) {
		DrawString(out, label, { x + 12, line }, labelOptions);
		if (!value.empty())
			DrawString(out, value, { x + 150, line }, valueOptions);
		line += 26;
	};

	printLine(_("Mercenaries"), MercenaryClassName(MercenaryStateData.activeClass));
	printLine(_("Level:"), StrCat(MercenaryLevel()));
	printLine(_("Life:"), StrCat(profile.hitPoints, " / ", stats.maxHitPoints));
	// ed-3e: the mercenary uses the starting attributes of its class; the level ups
	// increase the derived values (life, damage, to hit) instead.
	printLine(_("Strength"), StrCat(base.strength));
	printLine(_("Magic"), StrCat(base.magic));
	printLine(_("Dexterity"), StrCat(base.dexterity));
	printLine(_("Vitality"), StrCat(base.vitality));
	printLine(_("Damage"), StrCat(stats.minDamage, " - ", stats.maxDamage));
	printLine(_("To Hit:"), StrCat(stats.toHit));
	printLine(_("Armor:"), StrCat(stats.armor));
	printLine(_("Fire:"), StrCat(stats.fireResistance));
	printLine(_("Lightning:"), StrCat(stats.lightningResistance));
	printLine(_("Magic:"), StrCat(stats.magicResistance));
}

} // namespace devilution
