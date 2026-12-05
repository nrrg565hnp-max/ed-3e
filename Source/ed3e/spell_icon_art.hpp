#pragma once

#include <cstdint>
#include <span>

namespace devilution {

/** @brief Size in pixels of the small warp spell icon. */
constexpr int WarpIconSmallWidth = 37;
constexpr int WarpIconSmallHeight = 38;
/** @brief Size in pixels of the large warp spell icon. */
constexpr int WarpIconLargeSize = 56;

/**
 * @brief The raw artwork of the warp spell icon.
 *
 * Plain 24 bit RGB, three bytes per pixel, row major. The game maps it onto the palette it
 * is currently using, so the icon matches the rest of the interface in every level.
 *
 * @param large True for the 56x56 icon of the spell book, false for the 37x38 icon of the
 * spell list and the skill bar.
 */
std::span<const uint8_t> WarpIconArt(bool large);

} // namespace devilution
