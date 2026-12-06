/**
 * @file hf_icons.hpp
 *
 * ed-3e: the spell icon sheets from the player's own hellfire.mpq.
 *
 * The two sheets (`data\spelicon.cel`, `data\spelli2.cel`) were only ever shipped with the
 * Hellfire expansion, and ed-3e does not redistribute Blizzard artwork. The mod never enables
 * Hellfire: it opens that archive on its own, reads only these two files, and never registers the
 * archive with the game's asset loader, so no Hellfire monster, item, class or spell data can leak
 * into the game.
 */
#pragma once

#include <cstdint>
#include <optional>

#include "engine/clx_sprite.hpp"

namespace devilution {

/** @brief True when the game folder holds a hellfire.mpq with both spell icon sheets. */
bool Ed3eHellfireIconsAvailable();

/**
 * @brief Loads one spell icon sheet out of the player's own hellfire.mpq.
 * @param name Archive path, e.g. `data\spelicon.cel`.
 * @param width Frame width the sheet is expanded to (56 for the large icons, 37 for the small).
 * @return The loaded sheet, or nullopt when hellfire.mpq (or the file) is missing.
 */
std::optional<OwnedClxSpriteList> Ed3eLoadHellfireIconSheet(const char *name, uint16_t width);

} // namespace devilution
