/**
 * @file weapon_swap.cpp
 *
 * ed-3e second weapon set. The two hand slots of the inactive set are kept next to the equipped
 * ones in the player, and switching simply exchanges them: the whole engine (damage, armor,
 * graphics, animations) keeps reading InvBody, so every derived value follows the active set.
 */
#include "ed3e/weapon_swap.hpp"

#include <algorithm>
#include <cstdint>
#include <utility>

#include "cursor.h"
#include "effects.h"
#include "engine/render/clx_render.hpp"
#include "engine/render/primitive_render.hpp"
#include "engine/surface.hpp"
#include "game_mode.hpp"
#include "items.h"
#include "msg.h"
#include "player.h"

namespace devilution {

namespace {

/** @brief Panel position of the left slot of the inactive weapon set. */
constexpr Point AltHandLeft { 17, 14 };
/** @brief Panel position of the right slot of the inactive weapon set. */
constexpr Point AltHandRight { 247, 14 };
/** @brief Side length of one inactive hand slot (2x2 inventory cells). */
constexpr int AltHandSize = 56;
/** @brief Gold used by the rest of the ed-3e panels (palette entries 128-255 are global). */
constexpr uint8_t AltHandFrameColor = 192;
constexpr uint8_t AltHandFillColor = 0;

/**
 * @brief Draws an inventory item sprite scaled down into the given box.
 *
 * The inactive slots are smaller than a hand slot in the panel, so the sprite is sampled with
 * the largest integer reduction that makes it fit. Only the integer arithmetic keeps the
 * up-front cost trivial (it runs once per frame and item).
 */
void DrawScaledItem(const Surface &out, const Item &item, Point boxPosition, int boxSize)
{
	if (item.isEmpty())
		return;

	const ClxSprite sprite = GetInvItemSprite(item._iCurs + CURSOR_FIRSTITEM);
	const int spriteWidth = sprite.width();
	const int spriteHeight = sprite.height();
	if (spriteWidth <= 0 || spriteHeight <= 0)
		return;

	int scale = 1;
	while (scale < 4 && (spriteWidth / (scale + 1) > boxSize || spriteHeight / (scale + 1) > boxSize))
		scale++;

	OwnedSurface scratch(spriteWidth, spriteHeight);
	FillRect(scratch, 0, 0, spriteWidth, spriteHeight, 0);
	RenderClxSprite(scratch, sprite, { 0, 0 });

	const int width = std::min(spriteWidth / scale, boxSize);
	const int height = std::min(spriteHeight / scale, boxSize);
	const Point start { boxPosition.x + (boxSize - width) / 2, boxPosition.y + (boxSize - height) / 2 };
	for (int y = 0; y < height; y++) {
		for (int x = 0; x < width; x++) {
			const uint8_t pixel = scratch[Point { x * scale, y * scale }];
			if (pixel != 0)
				out[Point { start.x + x, start.y + y }] = pixel;
		}
	}
}

void DrawAltHandSlot(const Surface &out, Point panelPosition, Point slotPosition, const Item &item)
{
	const Point position { panelPosition.x + slotPosition.x, panelPosition.y + slotPosition.y };
	FillRect(out, position.x + 2, position.y + 2, AltHandSize - 4, AltHandSize - 4, AltHandFillColor);
	UnsafeDrawBorder2px(out, { position, { AltHandSize, AltHandSize } }, AltHandFrameColor);
	DrawScaledItem(out, item, { position.x + 3, position.y + 3 }, AltHandSize - 6);
}

} // namespace

void Ed3eSwapWeaponSet()
{
	if (MyPlayer == nullptr)
		return;

	Player &player = *MyPlayer;
	// Gold is never equipment; a save written by an early test build could still have it here.
	for (Item &item : player.altHands) {
		if (item._itype == ItemType::Gold)
			item.clear();
	}
	std::swap(player.InvBody[INVLOC_HAND_LEFT], player.altHands[0]);
	std::swap(player.InvBody[INVLOC_HAND_RIGHT], player.altHands[1]);

	// Everything derived (damage, armor class, resistances, weapon graphic and animations) is
	// computed from the equipped hands, so a single recalculation is all that is needed.
	CalcPlrInv(player, true);

	if (gbIsMultiplayer) {
		// The other players have to see the weapon the hero is now holding.
		NetSendCmdChItem(false, INVLOC_HAND_LEFT, true);
		NetSendCmdChItem(false, INVLOC_HAND_RIGHT, true);
	}

	const Item &soundItem = !player.InvBody[INVLOC_HAND_LEFT].isEmpty() ? player.InvBody[INVLOC_HAND_LEFT] : player.InvBody[INVLOC_HAND_RIGHT];
	if (!soundItem.isEmpty())
		PlaySFX(ItemInvSnds[ItemCAnimTbl[soundItem._iCurs]]);
}

void Ed3eDrawWeaponSets(const Surface &out, Point panelPosition)
{
	if (MyPlayer == nullptr)
		return;

	const Item &leftHand = MyPlayer->altHands[0];
	DrawAltHandSlot(out, panelPosition, AltHandLeft, leftHand);
	// A two-handed weapon fills both hands, exactly like the equipped set is drawn in the hand
	// slots, so it is shown in both standby slots.
	const bool twoHanded = !leftHand.isEmpty() && MyPlayer->GetItemLocation(leftHand) == ILOC_TWOHAND;
	DrawAltHandSlot(out, panelPosition, AltHandRight, twoHanded ? leftHand : MyPlayer->altHands[1]);
}

} // namespace devilution
