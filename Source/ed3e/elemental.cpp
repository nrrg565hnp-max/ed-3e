/**
 * @file elemental.cpp
 *
 * ed-3e elemental summon, see elemental.hpp.
 */
#include "ed3e/elemental.hpp"

#include <algorithm>
#include <cmath>

#include "engine/displacement.hpp"
#include "levels/dun_tile_data.hpp"
#include "levels/gendung.h"
#include "levels/tile_properties.hpp"
#include "monster.h"
#include "player.h"
#include "tables/monstdat.h"
#include "utils/log.hpp"

namespace devilution {
namespace {

/** @brief The monster type the elemental is built from (the unused Hellfire fireman graphics). */
constexpr _monster_id ElementalMonsterType = MT_INCIN;

/** Index of the elemental in the Monsters array, -1 when there is none. */
int ElementalIndex = -1;

/** Slot of the player that owns the elemental. */
int ElementalOwner = -1;

/** Level the elemental lives on, -1 when it does not exist. */
int ElementalLevel = -1;

/** @brief The 4 way direction from one tile toward another. */
Direction NeighbourDirectionToward(Point from, Point to)
{
	const Displacement delta = to - from;
	if (std::abs(delta.deltaX) >= std::abs(delta.deltaY))
		return delta.deltaX > 0 ? Direction::East : Direction::West;
	return delta.deltaY > 0 ? Direction::South : Direction::North;
}

/** @brief The owner of the elemental, or the local player when the slot no longer exists. */
const Player *ElementalOwnerPlayer()
{
	if (ElementalOwner >= 0 && static_cast<size_t>(ElementalOwner) < Players.size()) {
		const Player &player = Players[ElementalOwner];
		if (player.plractive)
			return &player;
	}
	return MyPlayer;
}

/** @brief Removes the current elemental without leaving a corpse behind. */
void RemoveElemental()
{
	Monster *monster = Ed3eGetElemental();
	ElementalIndex = -1;
	if (monster == nullptr)
		return;
	dMonster[monster->position.tile.x][monster->position.tile.y] = 0;
	MarkWalkabilityChanged();
	monster->isInvalid = true;
	M_UpdateRelations(*monster);
}

/** @brief True when a monster may be put on this tile. */
bool SummonTileIsFree(Point position)
{
	if (!InDungeonBounds(position))
		return false;
	if (dMonster[position.x][position.y] != 0 || dPlayer[position.x][position.y] != 0)
		return false;
	return !TileHasAny(position, TileProperties::Solid);
}

/** @brief Looks for a free tile around the anchor, closest first. */
bool FindSummonTile(Point anchor, Point &result)
{
	constexpr int SearchRadius = 3;
	for (int radius = 1; radius <= SearchRadius; radius++) {
		for (int dy = -radius; dy <= radius; dy++) {
			for (int dx = -radius; dx <= radius; dx++) {
				if (std::abs(dx) != radius && std::abs(dy) != radius)
					continue;
				const Point candidate = anchor + Displacement { dx, dy };
				if (SummonTileIsFree(candidate)) {
					result = candidate;
					return true;
				}
			}
		}
	}
	return false;
}

} // namespace

Monster *Ed3eGetElemental()
{
	if (ElementalIndex < 0 || ElementalIndex >= MaxMonsters)
		return nullptr;
	Monster &monster = Monsters[ElementalIndex];
	if (monster.isInvalid || monster.hasNoLife())
		return nullptr;
	return &monster;
}

bool Ed3eHasElemental()
{
	return Ed3eGetElemental() != nullptr;
}

void Ed3eClearElementalState()
{
	ElementalIndex = -1;
	ElementalOwner = -1;
	ElementalLevel = -1;
}

bool Ed3eSummonElemental(const Player &caster)
{
	// The town has no monster type table and no monster graphics, so nothing can be raised there.
	if (leveltype == DTYPE_TOWN)
		return false;

	Point spawn;
	if (!FindSummonTile(caster.position.tile, spawn))
		return false;

	// Only one elemental at a time: the previous one is removed first.
	RemoveElemental();

	if (LevelMonsterTypeCount >= MaxLvlMTypes)
		return false;
	const std::expected<size_t, std::string> typeIndex = AddMonsterType(ElementalMonsterType, PLACE_SPECIAL);
	if (!typeIndex.has_value()) {
		LogError("ed3e: cannot summon the elemental: {}", typeIndex.error());
		return false;
	}
	Monster *monster = AddMonster(spawn, Direction::South, *typeIndex, true);
	if (monster == nullptr)
		return false;

	// The golem flag turns it into a player minion: monsters attack it, the player and the
	// mercenary leave it alone, and it picks monsters as its own enemies.
	monster->flags |= MFLAG_GOLEM;
	ElementalIndex = static_cast<int>(monster->getId());
	ElementalOwner = static_cast<int>(caster.getId());
	ElementalLevel = caster.plrlevel;
	LogDebug("ed3e: elemental summoned at {}:{} (owner {})", spawn.x, spawn.y, ElementalOwner);
	return true;
}

void Ed3eOnElementalDied()
{
	ElementalIndex = -1;
	ElementalLevel = -1;
}

void Ed3eCheckElementalLevel()
{
	if (ElementalIndex < 0)
		return;
	const Player *owner = ElementalOwnerPlayer();
	if (owner == nullptr || owner->plrlevel == ElementalLevel)
		return;
	// Levels stay in memory when they are revisited, so the creature has to be removed or it
	// would still be standing there when the player comes back.
	RemoveElemental();
	ElementalLevel = -1;
}

void Ed3eTickElemental()
{
	Monster *monster = Ed3eGetElemental();
	if (monster == nullptr)
		return;
	const Player *owner = ElementalOwnerPlayer();
	if (owner == nullptr || !owner->isOnActiveLevel())
		return;

	// Never interrupt a fight, a hit reaction or a death.
	if (IsAnyOf(monster->mode, MonsterMode::Death, MonsterMode::MeleeAttack, MonsterMode::SpecialMeleeAttack,
	        MonsterMode::RangedAttack, MonsterMode::SpecialRangedAttack, MonsterMode::HitRecovery,
	        MonsterMode::Charge, MonsterMode::Petrified, MonsterMode::FadeIn, MonsterMode::FadeOut)
	    || monster->isWalking())
		return;

	// Same numbers the mercenary uses: walk while close enough, reappear once it is lost.
	constexpr int FollowDistance = 4;
	constexpr int TeleportDistance = 12;
	const int distanceToOwner = monster->position.tile.WalkingDistance(owner->position.tile);
	if (distanceToOwner <= FollowDistance)
		return;
	if (distanceToOwner > TeleportDistance) {
		Point target;
		if (FindSummonTile(owner->position.tile, target)) {
			M_ClearSquares(*monster);
			monster->position.tile = target;
			monster->position.old = target;
			monster->position.future = target;
			monster->position.last = target;
			monster->position.temp = target;
			monster->occupyTile(target, false);
			monster->mode = MonsterMode::Stand;
			monster->changeAnimationData(MonsterGraphic::Stand, monster->direction);
		}
		return;
	}

	// Step toward the owner, trying the neighbouring directions when the direct one is blocked.
	const Direction dir = NeighbourDirectionToward(monster->position.tile, owner->position.tile);
	if (Walk(*monster, dir))
		return;
	Direction next = Left(dir);
	for (int i = 0; i < 7; i++) {
		next = Right(next);
		if (Walk(*monster, next))
			return;
	}
}

} // namespace devilution
