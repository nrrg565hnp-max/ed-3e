/**
 * @file gold_ui.cpp
 *
 * ed-3e gold display: the amount in a small field along the bottom edge of the inventory panel.
 * Clicking it opens the same amount dialog the stash uses, for moving gold into the stash.
 */
#include "ed3e/gold_ui.hpp"

#include <string>

#include "control/control.hpp"
#include "cursor.h"
#include "engine/palette.h"
#include "engine/render/clx_render.hpp"
#include "engine/render/primitive_render.hpp"
#include "engine/render/text_render.hpp"
#include "engine/surface.hpp"
#include "inv.h"
#include "panels/ui_panels.hpp"
#include "player.h"
#include "qol/stash.h"
#include "tables/itemdat.h"
#include "utils/format_int.hpp"

namespace devilution {

namespace {

/** @brief Height of the field; the inventory panel has a free strip of this size at its bottom. */
constexpr int FieldHeight = 13;
/** @brief Distance between the field and the panel's right/bottom edges. */
constexpr int FieldMargin = 8;
constexpr int FieldWidth = 152;
/** @brief Size of the gold icon drawn inside the field. */
constexpr int IconWidth = 16;
/** @brief Where the field sits inside the inventory panel (panel relative). */
constexpr Point FieldOffset { FieldMargin, 352 - FieldHeight - 1 };

constexpr uint8_t FieldBackgroundColor = PAL16_GRAY + 10;
constexpr uint8_t FieldBorderColor = PAL8_YELLOW + 2;

} // namespace

Rectangle GetInventoryGoldFieldRect()
{
	return { GetPanelPosition(UiPanels::Inventory, FieldOffset), { FieldWidth, FieldHeight } };
}

void DrawInventoryGoldField(const Surface &out)
{
	const Rectangle field = GetInventoryGoldFieldRect();

	FillRect(out, field.position.x, field.position.y, FieldWidth, FieldHeight, FieldBackgroundColor);
	DrawHorizontalLine(out, field.position, FieldWidth, FieldBorderColor);
	DrawHorizontalLine(out, field.position + Displacement { 0, FieldHeight - 1 }, FieldWidth, FieldBorderColor);
	DrawVerticalLine(out, field.position, FieldHeight, FieldBorderColor);
	DrawVerticalLine(out, field.position + Displacement { FieldWidth - 1, 0 }, FieldHeight, FieldBorderColor);

	// The gold pile sprite the game uses as its gold icon, clipped to the height of the field.
	const ClxSprite icon = GetInvItemSprite(ICURS_GOLD_SMALL + CURSOR_FIRSTITEM);
	const Surface iconArea = out.subregion(field.position.x + 2, field.position.y + 1, IconWidth, FieldHeight - 2);
	RenderClxSprite(iconArea, icon, { 0, -static_cast<int>(icon.height() - (FieldHeight - 2)) / 2 });

	const std::string amount = FormatInteger(InspectPlayer->_pGold);
	DrawString(out, amount, { field.position + Displacement { IconWidth + 4, 0 }, { FieldWidth - IconWidth - 10, FieldHeight } },
	    { .flags = UiFlags::AlignRight | UiFlags::VerticalCenter | UiFlags::ColorWhite });
}

bool CheckInventoryGoldFieldClick(Point mousePosition)
{
	if (!GetInventoryGoldFieldRect().contains(mousePosition))
		return false;

	// ed-3e: depositing only makes sense while the stash is open - the gold goes into it and the
	// amount dialog is drawn over the stash panel. Without it the click is simply swallowed.
	if (!IsStashOpen)
		return true;

	StartGoldDeposit();
	return true;
}

} // namespace devilution
