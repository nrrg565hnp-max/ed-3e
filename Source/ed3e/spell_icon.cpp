/**
 * @file spell_icon.cpp
 *
 * ed-3e spell icon overrides. The hellfire Warp icon lives in an icon sheet this build cannot
 * read (the CEL files are PKWARE imploded inside encrypted archive blocks), so the one icon the
 * mod needs is drawn from its own artwork instead.
 *
 * The artwork is mapped onto the palette the game currently uses, the same way the mercenary
 * portraits are, so it fits the interface in the town, the cathedral, the caves and hell alike.
 */
#include "ed3e/spell_icon.hpp"

#include <cstddef>
#include <optional>
#include <span>

#include "ed3e/spell_icon_art.hpp"
#include "engine/palette.h"
#include "engine/render/clx_render.hpp"
#include "engine/surface.hpp"
#include "tables/spelldat.h"
#include "utils/palette_kd_tree.hpp"
#include "utils/surface_to_clx.hpp"

namespace devilution {
namespace {

/** @brief The spell whose icon is replaced, i.e. the former phasing slot. */
constexpr SpellID WarpSpellId = SpellID::Phasing;

std::optional<OwnedClxSpriteList> WarpIconSmall;
std::optional<OwnedClxSpriteList> WarpIconLarge;
unsigned WarpIconPaletteGeneration;
bool WarpIconPaletteValid;

/** @brief Maps the raw artwork onto the current palette and caches the sprite. */
void BuildWarpIcon(bool large, std::optional<OwnedClxSpriteList> &target)
{
	const int width = large ? WarpIconLargeSize : WarpIconSmallWidth;
	const int height = large ? WarpIconLargeSize : WarpIconSmallHeight;
	const std::span<const uint8_t> art = WarpIconArt(large);
	if (art.size() != static_cast<size_t>(3 * width * height))
		return;

	// Palette entry 0 is the transparent colour of the sprite format, so it must not be used.
	const PaletteKdTree paletteColors { logical_palette.data(), 0, 0 };
	OwnedSurface surface { width, height };
	for (int y = 0; y < height; y++) {
		for (int x = 0; x < width; x++) {
			const size_t offset = 3 * static_cast<size_t>(y * width + x);
			surface.SetPixel({ x, y }, paletteColors.findNearestNeighbor({ art[offset], art[offset + 1], art[offset + 2] }));
		}
	}
	target = SurfaceToClx(surface);
}

/** @brief The cached sprite of the wanted size, rebuilt when the palette changed. */
std::optional<ClxSprite> GetWarpIcon(bool large)
{
	const unsigned paletteGeneration = GetPaletteGeneration();
	if (!WarpIconPaletteValid || paletteGeneration != WarpIconPaletteGeneration) {
		WarpIconSmall = std::nullopt;
		WarpIconLarge = std::nullopt;
		WarpIconPaletteGeneration = paletteGeneration;
		WarpIconPaletteValid = true;
	}

	std::optional<OwnedClxSpriteList> &icon = large ? WarpIconLarge : WarpIconSmall;
	if (!icon.has_value())
		BuildWarpIcon(large, icon);
	if (!icon.has_value())
		return std::nullopt;
	return (*icon)[0];
}

} // namespace

bool Ed3eDrawSpellIconOverride(const Surface &out, Point position, SpellID spell, bool large)
{
	if (spell != WarpSpellId)
		return false;
	const std::optional<ClxSprite> icon = GetWarpIcon(large);
	if (!icon.has_value())
		return false;
	RenderClxSprite(out, *icon, position);
	return true;
}

} // namespace devilution
