/**
 * @file revive.cpp
 *
 * ed-3e revive implementation, see revive.hpp.
 */
#include "ed3e/revive.hpp"

#include <algorithm>

#include "engine/palette.h"
#include "engine/render/clx_render.hpp"
#include "engine/render/primitive_render.hpp"
#include "levels/dun_tile_data.hpp"
#include "monster.h"
#include "player.h"
#include "tables/monstdat.h"
#include "utils/language.h"
#include "utils/log.hpp"

namespace devilution {
namespace {

/** Monster type (plus one) of the corpse on a tile, 0 when the tile has no known corpse. */
int8_t CorpseMonsterType[MAXDUNX][MAXDUNY];

/** Index of the currently revived monster in the Monsters array, -1 when there is none. */
int RevivedMonsterIndex = -1;

/** @brief The 4 way direction from one tile toward another. */
Direction NeighbourDirectionToward(Point from, Point to)
{
	const Displacement delta = to - from;
	if (std::abs(delta.deltaX) >= std::abs(delta.deltaY))
		return delta.deltaX > 0 ? Direction::East : Direction::West;
	return delta.deltaY > 0 ? Direction::South : Direction::North;
}

constexpr int PortraitSize = 32;
constexpr int HealthBarHeight = 4;
constexpr int PortraitGap = 2;

Point RevivePortraitPosition()
{
	// Directly under the mercenary portrait (top left corner of the view).
	return { 8, 8 + (32 + HealthBarHeight + PortraitGap) + 30 };
}

} // namespace

void Ed3eNoteMonsterCorpse(const Monster &monster)
{
	// Only ordinary monsters can be revived, so only their corpses are remembered.
	if (monster.isUnique())
		return;
	const Point tile = monster.position.tile;
	CorpseMonsterType[tile.x][tile.y] = static_cast<int8_t>(monster.type().type + 1);
}

void Ed3eClearReviveState()
{
	std::fill(&CorpseMonsterType[0][0], &CorpseMonsterType[0][0] + sizeof(CorpseMonsterType), 0);
	RevivedMonsterIndex = -1;
}

Monster *Ed3eGetRevivedMonster()
{
	if (RevivedMonsterIndex < 0 || RevivedMonsterIndex >= MaxMonsters)
		return nullptr;
	Monster &monster = Monsters[RevivedMonsterIndex];
	if (monster.isInvalid || monster.hasNoLife())
		return nullptr;
	return &monster;
}

bool Ed3eHasRevivedMonster()
{
	return Ed3eGetRevivedMonster() != nullptr;
}

namespace {

/** @brief Removes the current revived monster without leaving a corpse behind. */
void RemoveRevivedMonster()
{
	Monster *monster = Ed3eGetRevivedMonster();
	RevivedMonsterIndex = -1;
	if (monster == nullptr)
		return;
	// Same as the death cleanup, but the corpse is deliberately not added: a replaced revive is
	// gone for good and must not be raisable again.
	dMonster[monster->position.tile.x][monster->position.tile.y] = 0;
	MarkWalkabilityChanged();
	monster->isInvalid = true;
	M_UpdateRelations(*monster);
}

} // namespace

namespace {

/** @brief Looks for a revivable corpse around the clicked tile (the corpse sprite is tall). */
bool FindRevivableCorpse(Point &tile)
{
	constexpr int SearchRadius = 2;
	Point best = tile;
	bool found = false;
	int bestDistance = SearchRadius * 3 + 1;
	for (int dy = -SearchRadius; dy <= SearchRadius; dy++) {
		for (int dx = -SearchRadius; dx <= SearchRadius; dx++) {
			const Point candidate = tile + Displacement { dx, dy };
			if (!InDungeonBounds(candidate))
				continue;
			if (dCorpse[candidate.x][candidate.y] == 0)
				continue;
			if (CorpseMonsterType[candidate.x][candidate.y] == 0)
				continue;
			const int distance = std::abs(dx) + std::abs(dy);
			if (distance < bestDistance) {
				bestDistance = distance;
				best = candidate;
				found = true;
			}
		}
	}
	tile = best;
	return found;
}

} // namespace

bool Ed3eReviveCorpseAt(Point tile)
{
	if (!InDungeonBounds(tile))
		return false;
	if (!FindRevivableCorpse(tile))
		return false;
	const int8_t storedType = CorpseMonsterType[tile.x][tile.y];
	if (storedType == 0)
		return false;
	const auto monsterType = static_cast<_monster_id>(storedType - 1);

	// Only one revive at a time: the previous one is removed first.
	RemoveRevivedMonster();

	const std::expected<size_t, std::string> typeIndex = AddMonsterType(monsterType, PLACE_SPECIAL);
	if (!typeIndex.has_value())
		return false;
	Monster *monster = AddMonster(tile, Direction::South, *typeIndex, true);
	if (monster == nullptr)
		return false;

	// The golem flag is what turns a monster into a player minion: it fights other monsters,
	// cannot be targeted by the player or the mercenary, and drops no loot.
	monster->flags |= MFLAG_GOLEM;
	RevivedMonsterIndex = static_cast<int>(monster->getId());

	// The corpse is used up.
	dCorpse[tile.x][tile.y] = 0;
	CorpseMonsterType[tile.x][tile.y] = 0;
	LogInfo(StrCat("ed3e: revived monster type ", static_cast<int>(monsterType), " at ", tile.x, ",", tile.y));
	return true;
}

void Ed3eTickRevivedMonster()
{
	Monster *monster = Ed3eGetRevivedMonster();
	if (monster == nullptr || MyPlayer == nullptr || !MyPlayer->isOnActiveLevel())
		return;
	// Never interrupt a fight, a hit reaction or a death; idle/standing/delayed modes are fine.
	if (IsAnyOf(monster->mode, MonsterMode::Death, MonsterMode::MeleeAttack, MonsterMode::SpecialMeleeAttack,
	        MonsterMode::RangedAttack, MonsterMode::SpecialRangedAttack, MonsterMode::HitRecovery,
	        MonsterMode::Charge, MonsterMode::Petrified, MonsterMode::FadeIn, MonsterMode::FadeOut)
	    || monster->isWalking())
		return;

	constexpr int FollowDistance = 3;
	if (monster->position.tile.WalkingDistance(MyPlayer->position.tile) <= FollowDistance)
		return; // close enough: its own AI roams and picks fights

	// Step toward the player, trying the neighbouring directions when the direct one is blocked.
	const Direction dir = NeighbourDirectionToward(monster->position.tile, MyPlayer->position.tile);
	if (Walk(*monster, dir))
		return;
	Direction next = Left(dir);
	for (int i = 0; i < 7; i++) {
		next = Right(next);
		if (Walk(*monster, next))
			return;
	}
}

void Ed3eDrawRevivePortrait(const Surface &out)
{
	const Monster *monster = Ed3eGetRevivedMonster();
	if (monster == nullptr)
		return;

	const Point position = RevivePortraitPosition();
	// Frame background.
	FillRect(out, position.x, position.y, PortraitSize, HealthBarHeight, PAL8_BLUE + 3);
	const int maxHitPoints = std::max(1, monster->maxHitPoints.whole());
	const int hitPoints = std::max(0, monster->hitPoints.whole());
	const int barWidth = std::max(0, std::min(PortraitSize, (hitPoints * PortraitSize + maxHitPoints / 2) / maxHitPoints));
	if (barWidth > 0)
		FillRect(out, position.x, position.y, barWidth, HealthBarHeight, PAL8_RED + 4);

	const Point picturePosition { position.x, position.y + HealthBarHeight };
	FillRect(out, picturePosition.x, picturePosition.y, PortraitSize, PortraitSize, 0);

	// The monster's own stand frame as its picture (the design asks for a uniform skeleton
	// portrait; the skeleton stand frame is used for every revive).
	const CMonster &monsterTypeData = LevelMonsterTypes[monster->levelType];
	const AnimStruct &standAnim = monsterTypeData.anims[static_cast<size_t>(MonsterGraphic::Stand)];
	if (standAnim.sprites.has_value()) {
		const ClxSprite frame = standAnim.sprites->isSheet() ? standAnim.sprites->sheet()[0][0] : standAnim.sprites->list()[0];
		const Point pictureCenter {
			picturePosition.x + (PortraitSize - static_cast<int>(frame.width())) / 2,
			picturePosition.y + (PortraitSize - static_cast<int>(frame.height())) / 2,
		};
		RenderClxSprite(out, frame, pictureCenter);
	}
}

} // namespace devilution
