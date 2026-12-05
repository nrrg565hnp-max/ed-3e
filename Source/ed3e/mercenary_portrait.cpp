/**
 * @file mercenary_portrait.cpp
 *
 * ed-3e mercenary portrait. The hired mercenary is shown in the top left corner of the
 * view - the same corner the multiplayer party portraits use - with its health bar right
 * above the frame, like the Diablo II hireling portrait.
 *
 * The artwork is the three class portraits from tools/art_src, mapped onto the palette the
 * game is currently using, so they blend in with the rest of the interface.
 *
 * Dropping a potion onto the portrait (or Shift + a belt hotkey) heals the mercenary.
 */
#include "ed3e/mercenary_portrait.hpp"
#include "ed3e/revive.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>
#include <span>

#include "control/control.hpp"
#include "cursor.h"
#include "diablo.h"
#include "diablo_msg.hpp"
#include "ed3e/elemental.hpp"
#include "ed3e/mercenary.hpp"
#include "ed3e/mercenary_entity.hpp"
#include "ed3e/mercenary_panel.hpp"
#include "ed3e/mercenary_portrait_art.hpp"
#include "engine/clx_sprite.hpp"
#include "engine/load_cel.hpp"
#include "engine/palette.h"
#include "engine/render/clx_render.hpp"
#include "engine/render/primitive_render.hpp"
#include "engine/surface.hpp"
#include "gmenu.h"
#include "inv.h"
#include "items.h"
#include "options.h"
#include "panels/quest_log.hpp"
#include "player.h"
#include "qol/stash.h"
#include "qol/visual_store.h"
#include "stores.h"
#include "utils/language.h"
#include "utils/log.hpp"
#include "utils/palette_kd_tree.hpp"
#include "utils/status_macros.hpp"
#include "utils/surface_to_clx.hpp"

namespace devilution {

namespace {

constexpr int FrameSpriteSize = 12;
constexpr Size FrameSections = { 4, 4 }; // x/y can't be less than 2
constexpr Size PortraitFrameSize = { FrameSections.width * FrameSpriteSize, FrameSections.height * FrameSpriteSize };
constexpr int FrameBorderSize = 3;
constexpr int HealthBarHeight = 7;
/**
 * @brief Top left corner of the portrait.
 *
 * ed-3e: moved down from the very corner, the quest message ("+1 water supply" and friends) is
 * printed there and was covered by the portrait.
 */
constexpr Point PortraitPosition { 8, 56 };

constexpr uint8_t FrameBackgroundColor = PAL16_BLUE + 14;
constexpr uint8_t HealthBarBackgroundColor = PAL16_GRAY + 10;
constexpr uint8_t HealthBarColor = PAL8_RED + 4;

/** @brief The frame the portrait is drawn in (data\textslid), eight 12x12 border sections. */
OptionalOwnedClxSpriteList PortraitFrame;
/** @brief Paletted class portraits, built on first use. */
std::array<std::optional<OwnedClxSpriteList>, NumMercenaryClasses> ClassPortraits;
/** @brief Palette generation the cached portraits were mapped onto. */
unsigned ClassPortraitsPaletteGeneration;
/** @brief Whether the cached portraits are valid for the current palette. */
bool ClassPortraitsPaletteValid;

Point PortraitFramePosition()
{
	return PortraitPosition + Displacement { 0, HealthBarHeight };
}

/** @brief Draws the border of the portrait frame, leaving its inner area to the portrait. */
void DrawPortraitFrame(const Surface &out, Point position)
{
	FillRect(out, position.x, position.y, PortraitFrameSize.width, PortraitFrameSize.height, FrameBackgroundColor);

	const Size adjustedFrame { FrameSections.width - 1, FrameSections.height - 1 };
	for (int x = 0; x <= adjustedFrame.width; x++) {
		for (int y = 0; y <= adjustedFrame.height; y++) {
			int spriteIndex = -1;
			if (x == 0 && y == 0) {
				spriteIndex = 0; // top left corner
			} else if (x == 0 && y == adjustedFrame.height) {
				spriteIndex = 1; // bottom left corner
			} else if (x == adjustedFrame.width && y == adjustedFrame.height) {
				spriteIndex = 2; // bottom right corner
			} else if (x == adjustedFrame.width && y == 0) {
				spriteIndex = 3; // top right corner
			} else if (y == 0) {
				spriteIndex = 4; // top border
			} else if (x == 0) {
				spriteIndex = 5; // left border
			} else if (y == adjustedFrame.height) {
				spriteIndex = 6; // bottom border
			} else if (x == adjustedFrame.width) {
				spriteIndex = 7; // right border
			}
			if (spriteIndex != -1) {
				RenderClxSprite(out, (*PortraitFrame)[spriteIndex],
				    position + Displacement { x * FrameSpriteSize, y * FrameSpriteSize });
			}
		}
	}
}

/** @brief Maps the raw portrait artwork onto the current palette and caches the sprite. */
void BuildClassPortrait(MercenaryClass cls)
{
	const std::span<const uint8_t> art = MercenaryPortraitArt(static_cast<int>(cls));
	constexpr size_t ExpectedSize = 3 * static_cast<size_t>(MercenaryPortraitArtSize) * MercenaryPortraitArtSize;
	if (art.size() != ExpectedSize)
		return;

	// Palette entry 0 is the transparent colour of the sprite format, so it must not be used:
	// any portrait pixel mapped onto it would turn into a hole showing the frame background.
	const PaletteKdTree paletteColors { logical_palette.data(), 0, 0 };
	OwnedSurface surface { MercenaryPortraitArtSize, MercenaryPortraitArtSize };
	for (int y = 0; y < MercenaryPortraitArtSize; y++) {
		for (int x = 0; x < MercenaryPortraitArtSize; x++) {
			const size_t offset = 3 * static_cast<size_t>(y * MercenaryPortraitArtSize + x);
			surface.SetPixel({ x, y }, paletteColors.findNearestNeighbor({ art[offset], art[offset + 1], art[offset + 2] }));
		}
	}
	ClassPortraits[static_cast<int>(cls)] = SurfaceToClx(surface);
}

std::optional<ClxSprite> GetClassPortrait(MercenaryClass cls)
{
	// ed-3e: the portrait is mapped onto the palette of the level it is shown in. Town, church,
	// catacombs, caves and hell all use different palettes, so the cached sprite has to be
	// rebuilt when the palette changes - otherwise it keeps the colours of the previous level
	// and looks washed out / speckled in the dungeon.
	const unsigned paletteGeneration = GetPaletteGeneration();
	if (!ClassPortraitsPaletteValid || paletteGeneration != ClassPortraitsPaletteGeneration) {
		for (std::optional<OwnedClxSpriteList> &portrait : ClassPortraits)
			portrait = std::nullopt;
		ClassPortraitsPaletteGeneration = paletteGeneration;
		ClassPortraitsPaletteValid = true;
	}

	std::optional<OwnedClxSpriteList> &portrait = ClassPortraits[static_cast<int>(cls)];
	if (!portrait.has_value())
		BuildClassPortrait(cls);
	if (!portrait.has_value())
		return std::nullopt;
	return (*portrait)[0];
}

} // namespace

bool IsMercenaryPortraitVisible()
{
	if (!IsMercenaryAllowed() || !MercenaryStateData.hired || !IsMercenarySpawned())
		return false;
	// The portrait shares the top left corner with the panels, the shop and the menus:
	// while those are open they own the screen.
	if (gmenu_is_active() || IsPlayerInStore() || IsStashOpen || IsVisualStoreOpen)
		return false;
	if (CharFlag || QuestLogIsOpen || MercenaryInventoryOpen || MercenaryStatsOpen)
		return false;
	return true;
}

Rectangle GetMercenaryPortraitRect()
{
	return { PortraitPosition, { PortraitFrameSize.width, PortraitFrameSize.height + HealthBarHeight } };
}

void DrawMercenaryPortrait(const Surface &out)
{
	// ed-3e: the companion portraits are drawn together with the mercenary one. Revive and
	// elemental share the slot, so at most one of them is visible.
	Ed3eDrawRevivePortrait(out);
	Ed3eDrawElementalPortrait(out);
	if (!IsMercenaryPortraitVisible() || !PortraitFrame.has_value())
		return;

	const Point framePosition = PortraitFramePosition();

	// Health bar above the portrait, empty part filled with the frame background.
	FillRect(out, PortraitPosition.x, PortraitPosition.y, PortraitFrameSize.width, HealthBarHeight, HealthBarBackgroundColor);
	const int maxHitPoints = std::max(1, ComputeMercenaryStats().maxHitPoints);
	const int healthBarWidth = std::max(0, std::min(PortraitFrameSize.width,
	    (MercenaryHitPoints() * PortraitFrameSize.width + maxHitPoints / 2) / maxHitPoints));
	if (healthBarWidth > 0)
		FillRect(out, PortraitPosition.x, PortraitPosition.y, healthBarWidth, HealthBarHeight, HealthBarColor);

	DrawPortraitFrame(out, framePosition);

	const std::optional<ClxSprite> portrait = GetClassPortrait(MercenaryStateData.activeClass);
	if (!portrait.has_value())
		return;
	// Only the inner area of the frame belongs to the picture.
	const Surface innerArea = out.subregion(
	    framePosition.x + FrameBorderSize,
	    framePosition.y + FrameBorderSize,
	    PortraitFrameSize.width - (FrameBorderSize * 2),
	    PortraitFrameSize.height - (FrameBorderSize * 2));
	RenderClxSprite(innerArea, *portrait, { 0, 0 });
}

bool FeedMercenaryPotionFromCursor()
{
	Player &player = *MyPlayer;
	const MercenaryPotionResult result = MercenaryDrinkPotion(player.HoldItem);
	if (result == MercenaryPotionResult::NotDrinkable)
		return false;
	if (result == MercenaryPotionResult::NoMana) {
		InitDiabloMsg(_("Your mercenary has no mana to restore."));
		return true;
	}
	if (result == MercenaryPotionResult::NotHurt) {
		InitDiabloMsg(_("Your mercenary is not hurt."));
		return true;
	}
	player.HoldItem.clear();
	NewCursor(CURSOR_HAND);
	return true;
}

bool FeedMercenaryPotionFromBelt(int beltSlot)
{
	if (beltSlot < 0 || beltSlot >= MaxBeltItems)
		return false;
	Player &player = *MyPlayer;
	const Item &potion = player.SpdList[beltSlot];
	if (IsAnyOf(potion._iMiscId, IMISC_MANA, IMISC_FULLMANA)) {
		InitDiabloMsg(_("Your mercenary has no mana to restore."));
		return true;
	}
	if (!MercenaryCanDrinkPotion(potion))
		return false;

	// Like a player using a belt potion: with auto refill the matching backpack potion is
	// the one that gets used up, so the belt keeps its count.
	int inventoryIndex = -1;
	if (*GetOptions().Gameplay.autoRefillBelt) {
		for (int index = 0; index < player._pNumInv; index++) {
			const Item &candidate = player.InvList[index];
			if (candidate._iMiscId == potion._iMiscId && candidate._iSpell == potion._iSpell) {
				inventoryIndex = index;
				break;
			}
		}
	}

	const MercenaryPotionResult result = MercenaryDrinkPotion(inventoryIndex >= 0 ? player.InvList[inventoryIndex] : potion);
	if (result == MercenaryPotionResult::NotDrinkable)
		return false;
	if (result == MercenaryPotionResult::NotHurt) {
		InitDiabloMsg(_("Your mercenary is not hurt."));
		return true;
	}

	if (inventoryIndex >= 0)
		player.RemoveInvItem(inventoryIndex);
	else
		player.RemoveSpdBarItem(beltSlot);
	return true;
}

std::expected<void, std::string> LoadMercenaryPortrait()
{
	ASSIGN_OR_RETURN(OwnedClxSpriteList frame, LoadCelWithStatus("data\\textslid", FrameSpriteSize));
	PortraitFrame = std::move(frame);
	return {};
}

void FreeMercenaryPortrait()
{
	PortraitFrame = std::nullopt;
	for (std::optional<OwnedClxSpriteList> &portrait : ClassPortraits)
		portrait = std::nullopt;
}

} // namespace devilution
