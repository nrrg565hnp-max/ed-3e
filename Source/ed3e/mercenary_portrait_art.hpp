#pragma once

#include <cstdint>
#include <span>

namespace devilution {

/** @brief Size in pixels of one mercenary portrait artwork (square). */
constexpr int MercenaryPortraitArtSize = 42;

/**
 * @brief The raw artwork of a mercenary class portrait.
 *
 * The data is plain 24 bit RGB, three bytes per pixel, row major. The game maps it onto
 * the palette it is currently using (see DrawMercenaryPortrait()), so the portraits look
 * like part of the rest of the interface instead of a picture pasted in from another game.
 *
 * @param classIndex MercenaryClass of the portrait.
 * @return The pixel data, or an empty span for an unknown class.
 */
std::span<const uint8_t> MercenaryPortraitArt(int classIndex);

} // namespace devilution
