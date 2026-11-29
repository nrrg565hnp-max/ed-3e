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
}

void ToggleMercenaryStatsPanel()
{
	if (!MercenaryStateData.hired)
		return;

	if (!MercenaryStatsOpen) {
		CloseInventory();
		CloseCharPanel();
		QuestLogIsOpen = false;
	}
	MercenaryStatsOpen = !MercenaryStatsOpen;
}

void DrawMercenaryStatsPanel(const Surface &out)
{
	if (!MercenaryStatsOpen || !MercenaryStateData.hired)
		return;

	const MercenaryProfile &profile = ActiveMercenaryProfile();
	const MercenaryStats stats = ComputeMercenaryStats();

	const int x = 8;
	const int y = 20;
	const int width = 290;
	const int height = 232;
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
	printLine(_("Level:"), StrCat(profile.level));
	printLine(_("Life:"), StrCat(profile.hitPoints, " / ", stats.maxHitPoints));
	printLine(_("To Hit:"), StrCat(stats.toHit));
	printLine(_("Armor:"), StrCat(stats.armor));
	printLine(_("Fire:"), StrCat(stats.fireResistance));
	printLine(_("Lightning:"), StrCat(stats.lightningResistance));
	printLine(_("Magic:"), StrCat(stats.magicResistance));
}

} // namespace devilution
