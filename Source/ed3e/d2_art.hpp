/**
 * @file d2_art.hpp
 *
 * ed-3e: optional Diablo II artwork for the gems and runes.
 *
 * When the player has both `d2data.mpq` and `d2exp.mpq` next to the game, the inventory icons of the
 * 25 gems and 12 runes are read straight out of those archives and converted at runtime (DC6 ->
 * Diablo 1 palette -> CLX). Nothing of Blizzard's art ships with ed-3e itself: without the two
 * archives the mod keeps using its own `data/inv/objcurs2.cel` sprites.
 */
#pragma once

#include <optional>

#include "engine/clx_sprite.hpp"

namespace devilution {

/** @brief True when both Diablo II archives are present and hold the item artwork. */
bool Ed3eD2ItemArtAvailable();

/**
 * @brief True when both Diablo II archive files exist next to the game.
 *
 * Unlike Ed3eD2ItemArtAvailable() this does not open them: it is the cheap check the hero
 * selection uses to decide whether an expansion hero can be created or played.
 */
bool Ed3eD2ArchivesPresent();

/**
 * @brief The sprite for a gem/rune cursor graphic, when the Diablo II art is available.
 *
 * Frame order of the built sheet: the 25 gems (five qualities, each ruby/topaz/amethyst/diamond/skull)
 * followed by the 12 runes in table order.
 */
std::optional<ClxSprite> Ed3eD2ItemSprite(int cursId);

/** @brief Number of sprites in the built sheet (0 when the Diablo II art is not used). */
int Ed3eD2ItemSpriteCount();

} // namespace devilution
