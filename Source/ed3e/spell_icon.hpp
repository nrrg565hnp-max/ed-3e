#pragma once

#include "engine/point.hpp"

namespace devilution {

struct Surface;
enum class SpellID : int8_t;

/**
 * @brief Draws the ed-3e warp icon over the stock spell icon.
 *
 * The hellfire icon sheet cannot be read from the shipped archives, so the warp spell carries
 * its own artwork. Everything that draws a spell icon goes through the two draw functions in
 * panels/spell_icons.cpp, which call this first; when it returns true the stock icon is skipped.
 *
 * @param out Target surface.
 * @param position Top left corner of the icon.
 * @param spell Spell whose icon is wanted.
 * @param large True for the 56x56 spell book icon, false for the 37x38 one.
 * @return True when the icon was drawn by this function.
 */
bool Ed3eDrawSpellIconOverride(const Surface &out, Point position, SpellID spell, bool large);

} // namespace devilution
