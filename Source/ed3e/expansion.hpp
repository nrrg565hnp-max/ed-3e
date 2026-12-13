/**
 * @file expansion.hpp
 *
 * ed-3e: expansion and classic (non-expansion) heroes.
 *
 * The mod's extra systems - the mercenary, the gems, the runes, the sockets and the cow level -
 * are the expansion content. A classic hero gets none of them: no mercenary to hire, no gem or rune
 * drops, no sockets on dropped or sold items, and no way into the cow level. Everything else stays
 * the same, including the difficulties, the titles and the character growth.
 *
 * Creating an expansion hero needs the player's own Diablo II archives (`d2data.mpq` and
 * `d2exp.mpq`); playing one needs them as well. The saves are never lost when the archives are
 * removed, they just cannot be opened until the player puts the two files back.
 *
 * Every save written before the split existed reads as an expansion hero. That is not decided by a
 * save version but by the marker itself: `PlayerPack::reserved3[2]` holds *one for classic*, so the
 * zero of an old save means expansion (see PackPlayer).
 */
#pragma once

namespace devilution {

/** @brief ed-3e: fire, lightning and magic resistance nightmare takes away from everything. */
constexpr int Ed3eNightmareResistPenalty = 20;
/** @brief ed-3e: fire, lightning and magic resistance hell takes away from everything. */
constexpr int Ed3eHellResistPenalty = 50;

/** @brief True when both Diablo II archives are present (they are what the expansion needs). */
bool Ed3eExpansionArtAvailable();

/**
 * @brief True when the hero of the running game is an expansion hero.
 *
 * False outside a game (there is no hero yet), which is what the menus want: they work with the
 * hero record (`_uiheroinfo::expansion`) instead.
 */
bool Ed3eHeroIsExpansion();

/**
 * @brief ed-3e: resistance points the current difficulty takes away from every hero and mercenary.
 *
 * Nightmare takes Ed3eNightmareResistPenalty (20), hell takes Ed3eHellResistPenalty (50) from fire,
 * lightning and magic resistance, normal takes nothing. Classic heroes are exempt: the penalty is
 * expansion content, like the mercenary, the gems and the cow level.
 *
 * The penalty can push a resistance below zero. That is intended: a negative resistance makes the
 * element hit harder by the same percentage instead of gentler (see PlayerMHit).
 */
int Ed3eDifficultyResistPenalty();

} // namespace devilution
