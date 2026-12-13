/**
 * @file gemdrop.cpp
 *
 * ed-3e gem drops, see gemdrop.hpp for the design table.
 */
#include "ed3e/gemdrop.hpp"
#include "ed3e/expansion.hpp"
#include "ed3e/progress.hpp"

#include <algorithm>
#include <cstdint>

#include "diablo.h"
#include "engine/random.hpp"
#include "items.h"
#include "levels/gendung_defs.hpp"
#include "tables/itemdat.h"

namespace devilution {
namespace {

/** Chance table is in ten-thousandths of a kill. */
constexpr int BasisPointsPerPercent = 100;

/** The tier weights are in permille, one row per difficulty (normal, nightmare, hell). */
constexpr int TierWeights[3][5] = {
	// chipped, cracked, normal, flawless, perfect
	{ 800, 180, 20, 0, 0 },
	{ 300, 450, 200, 50, 0 },
	{ 50, 200, 400, 300, 50 },
};

constexpr int GemTierCount = 5;
constexpr int GemKindCount = 5;

int DifficultyIndex(_difficulty difficulty)
{
	switch (difficulty) {
	case DIFF_NIGHTMARE:
		return 1;
	case DIFF_HELL:
		return 2;
	default:
		return 0;
	}
}

/**
 * @brief How far the monster is into the level range of its difficulty, 0..1000.
 *
 * The design table gives a range per difficulty, so the low end applies to the monsters at the
 * start of that difficulty and the high end to the deepest ones.
 */
int ProgressInDifficulty(const Monster &monster, _difficulty difficulty)
{
	constexpr int RangeStart = 1;
	constexpr int RangeEnd = 24;
	const int level = static_cast<int>(monster.level(difficulty));
	const int clamped = std::clamp(level, RangeStart, RangeEnd);
	return (clamped - RangeStart) * 1000 / (RangeEnd - RangeStart);
}

} // namespace

int Ed3eGemDropChanceBasisPoints(const Monster &monster, _difficulty difficulty)
{
	// ed-3e: the cow level is the gem farm of this build, so its monsters use fixed chances (the
	// low end of the elite range) instead of the range that grows with the monster level.
	const char *cowPath = monster.data().spritePath();
	if (cowPath != nullptr && cowPath[0] == 'c' && cowPath[1] == 'o' && cowPath[2] == 'w') {
		switch (DifficultyIndex(difficulty)) {
		case 1:
			return 500; // nightmare: 5%
		case 2:
			return 750; // hell: 7.5%
		default:
			return 250; // normal: 2.5%
		}
	}

	const bool boss = monster.isUnique() || monster.type().type == MT_DIABLO;

	int low;
	int high;
	switch (DifficultyIndex(difficulty)) {
	case 1:
		low = boss ? 500 : 50;
		high = boss ? 750 : 100;
		break;
	case 2:
		low = boss ? 750 : 100;
		high = boss ? 1000 : 150;
		break;
	default:
		low = boss ? 250 : 25;
		high = boss ? 500 : 50;
		break;
	}

	return low + (high - low) * ProgressInDifficulty(monster, difficulty) / 1000;
}

_item_indexes Ed3eRollGemItem(_difficulty difficulty)
{
	const int *weights = TierWeights[DifficultyIndex(difficulty)];
	int total = 0;
	for (int i = 0; i < GemTierCount; i++)
		total += weights[i];

	int roll = GenerateRnd(total);
	int tier = 0;
	for (; tier < GemTierCount - 1; tier++) {
		if (roll < weights[tier])
			break;
		roll -= weights[tier];
	}

	// Every colour shares the rest equally: ruby, topaz, amethyst, diamond, skull.
	const int kind = GenerateRnd(GemKindCount);
	const int gemIndex = tier * GemKindCount + kind;
	return static_cast<_item_indexes>(static_cast<int>(IDI_GEM_CHIPPED_RUBY) + gemIndex);
}

void Ed3eTryDropGem(Monster &monster, Point position, bool sendmsg)
{
	// ed-3e: gems are expansion content, a classic hero never sees one.
	if (!Ed3eHeroIsExpansion())
		return;
	if (monster.isPlayerMinion())
		return;
	// Respect monsters that are meant to drop nothing at all.
	if ((monster.data().treasure & T_NODROP) != 0)
		return;

	// ed-3e: every client has to roll with the host's difficulty, otherwise the two sides consume
	// the same random values but compare them against different tables and spawn different gems.
	const _difficulty difficulty = gbIsMultiplayer
	    ? sgGameInitInfo.nDifficulty
	    : static_cast<_difficulty>(Ed3eActiveDifficulty);
	const int chance = Ed3eGemDropChanceBasisPoints(monster, difficulty);
	if (chance <= 0)
		return;
	if (GenerateRnd(BasisPointsPerPercent * 100) >= chance)
		return;

	SpawnQuestItem(Ed3eRollGemItem(difficulty), position, 0, SelectionRegion::None, sendmsg);
}

} // namespace devilution
