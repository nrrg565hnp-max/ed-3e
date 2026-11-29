/**
 * @file mercenary_entity.cpp
 *
 * ed-3e mercenary world entity. The mercenary is a standalone Player object
 * (not part of Players[]) so it can reuse the player sprites, animations and
 * item code without touching the network player slots.
 *
 * Movement deliberately goes through the same animation driven walk as a real
 * player: the walk animation is started, the game ticks advance it and the
 * position only changes when the animation reaches its last frame. The sprite
 * is interpolated by the renderer from the walk animation, so the mercenary
 * never slides or teleports while following.
 *
 * Engine helpers that depend on a real player slot (StartStand(),
 * FixPlayerLocation(), occupyTile(), ...) must not be used: they index
 * VisionList/light tables by Player::getId(), which is only valid for players
 * inside Players[].
 */
#include "ed3e/mercenary_entity.hpp"

#include <cstdlib>

#include "diablo.h"
#include "ed3e/mercenary.hpp"
#include "engine/animationinfo.h"
#include "engine/path.h"
#include "engine/random.hpp"
#include "levels/gendung.h"
#include "levels/tile_properties.hpp"
#include "monster.h"
#include "player.h"
#include "tables/playerdat.hpp"
#include "utils/fixed_point.hpp"

namespace devilution {

namespace {

Player MercenaryPlayer;
bool MercenarySpawned = false;

/** @brief Range in tiles in which the mercenary looks for enemies. */
constexpr int FindRange = 10;
/** @brief Walking further away than this makes the mercenary give up and appear next to the player. */
constexpr int TeleportDistance = 12;
/** @brief Game ticks without a possible step before giving up on pathing. */
constexpr int StuckTickLimit = 60;

int AttackCooldown = 0;
int StuckTicks = 0;
int8_t MercenaryPath[MaxPathLengthMonsters];

HeroClass ClassForMercenary(MercenaryClass cls)
{
	switch (cls) {
	case MercenaryClass::Warrior:
		return HeroClass::Warrior;
	case MercenaryClass::Rogue:
		return HeroClass::Rogue;
	case MercenaryClass::Sorcerer:
		return HeroClass::Sorcerer;
	}
	return HeroClass::Warrior;
}

Displacement DeltaForDirection(Direction dir)
{
	switch (dir) {
	case Direction::North: return { 0, -1 };
	case Direction::NorthEast: return { 1, -1 };
	case Direction::East: return { 1, 0 };
	case Direction::SouthEast: return { 1, 1 };
	case Direction::South: return { 0, 1 };
	case Direction::SouthWest: return { -1, 1 };
	case Direction::West: return { -1, 0 };
	case Direction::NorthWest: return { -1, -1 };
	}
	return { 0, 1 };
}

PLR_MODE WalkModeForDirection(Direction dir)
{
	switch (dir) {
	case Direction::North:
	case Direction::NorthEast:
	case Direction::NorthWest:
		return PM_WALK_NORTHWARDS;
	case Direction::East:
	case Direction::West:
		return PM_WALK_SIDEWAYS;
	default:
		return PM_WALK_SOUTHWARDS;
	}
}

Direction DirectionForWalkStep(int8_t step)
{
	switch (step) {
	case WALK_N: return Direction::North;
	case WALK_NE: return Direction::NorthEast;
	case WALK_E: return Direction::East;
	case WALK_SE: return Direction::SouthEast;
	case WALK_S: return Direction::South;
	case WALK_SW: return Direction::SouthWest;
	case WALK_W: return Direction::West;
	case WALK_NW: return Direction::NorthWest;
	default: return Direction::South;
	}
}

Direction DirectionToward(Point from, Point to)
{
	const Displacement delta = to - from;
	if (std::abs(delta.deltaX) >= std::abs(delta.deltaY))
		return delta.deltaX > 0 ? Direction::East : Direction::West;
	return delta.deltaY > 0 ? Direction::South : Direction::North;
}

bool MercenaryCanStandOn(Point position)
{
	if (position.x < 0 || position.y < 0 || position.x >= MAXDUNX || position.y >= MAXDUNY)
		return false;
	return PosOkPlayer(*MyPlayer, position);
}

/** @brief Puts the mercenary in the standing animation without touching player slot state. */
void Stand(Direction dir)
{
	Player &merc = MercenaryPlayer;
	merc._pdir = dir;
	merc._pmode = PM_STAND;
	merc.position.future = merc.position.tile;
	merc.position.temp = merc.position.tile;
	NewPlrAnim(merc, player_graphic::Stand, dir);
}

/** @brief Puts the mercenary on the first walkable tile next to the player. */
void PlaceNearPlayer()
{
	Player &merc = MercenaryPlayer;
	const Point base = MyPlayer->position.tile;

	static const Displacement Offsets[] = {
		{ 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 }, { 1, 1 }, { -1, -1 }, { 1, -1 }, { -1, 1 }
	};

	Point target = base;
	for (const Displacement &offset : Offsets) {
		const Point candidate = base + offset;
		if (MercenaryCanStandOn(candidate)) {
			target = candidate;
			break;
		}
	}

	merc.position.tile = target;
	merc.position.future = target;
	merc.position.old = target;
	merc.position.last = target;
	merc.position.temp = target;
	StuckTicks = 0;
	Stand(merc._pdir);
}

/** @brief Starts an animation driven walk step in the given direction. */
bool StartStep(Direction dir)
{
	Player &merc = MercenaryPlayer;
	const Point from = merc.position.tile;
	const Point to = from + DeltaForDirection(dir);
	if (!MercenaryCanStandOn(to))
		return false;

	merc._pdir = dir;
	merc.position.old = from;
	merc.position.future = to;
	merc.position.temp = to;
	merc._pmode = WalkModeForDirection(dir);
	// The walk animation drives the sprite offset; the tile only changes when the
	// animation reaches its last frame (see UpdateMercenaryEntity).
	NewPlrAnim(merc, player_graphic::Walk, dir);
	return true;
}

/** @brief Path finds from the mercenary to the destination and starts the first step. */
bool StartStepToward(Point destination)
{
	const int steps = FindPath(
	    CanStep,
	    [](Point position) { return MercenaryCanStandOn(position); },
	    MercenaryPlayer.position.tile,
	    destination,
	    MercenaryPath,
	    MaxPathLengthMonsters);
	if (steps == 0)
		return false;

	if (!StartStep(DirectionForWalkStep(MercenaryPath[0]))) {
		// The first step of the path should always be walkable; if it is not, try the
		// straight direction so the mercenary at least tries to move.
		return StartStep(DirectionToward(MercenaryPlayer.position.tile, destination));
	}
	return true;
}

/** @brief Gives up walking after a while and reappears next to the player. */
void HandleBlockedMovement(Point destination)
{
	const Point mercTile = MercenaryPlayer.position.tile;
	if (mercTile.WalkingDistance(MyPlayer->position.tile) > TeleportDistance
	    || mercTile.WalkingDistance(destination) > TeleportDistance) {
		PlaceNearPlayer();
		return;
	}

	StuckTicks++;
	if (StuckTicks >= StuckTickLimit) {
		StuckTicks = 0;
		PlaceNearPlayer();
	}
}

/** @brief Steps the mercenary off the tile it shares with the player. */
bool StepAside()
{
	Player &merc = MercenaryPlayer;
	const Point base = merc.position.tile;

	static const Direction Directions[] = {
		Direction::South, Direction::East, Direction::West, Direction::North,
		Direction::SouthEast, Direction::SouthWest, Direction::NorthEast, Direction::NorthWest
	};
	for (const Direction dir : Directions) {
		const Point candidate = base + DeltaForDirection(dir);
		if (MercenaryCanStandOn(candidate))
			return StartStep(dir);
	}
	return false;
}

/** @brief Nearest living monster within the search range, or nullptr. */
Monster *FindMercenaryTarget()
{
	const Point mercTile = MercenaryPlayer.position.tile;
	Monster *best = nullptr;
	int bestDistance = FindRange + 1;

	for (unsigned i = 0; i < ActiveMonsterCount; i++) {
		Monster &monster = Monsters[ActiveMonsters[i]];
		if (monster.isInvalid || monster.hitPoints <= 0)
			continue;
		const int distance = mercTile.WalkingDistance(monster.position.tile);
		if (distance < bestDistance) {
			bestDistance = distance;
			best = &monster;
		}
	}

	return best;
}

int AttackCooldownForClass(MercenaryClass cls)
{
	switch (cls) {
	case MercenaryClass::Sorcerer:
		return 100; // five seconds
	default:
		return 20; // one second
	}
}

int AttackRangeForClass(MercenaryClass cls)
{
	switch (cls) {
	case MercenaryClass::Warrior:
		return 1;
	case MercenaryClass::Rogue:
		return 7;
	case MercenaryClass::Sorcerer:
		return 7;
	}
	return 1;
}

int AttackDamageForClass(MercenaryClass cls)
{
	(void)cls;
	const MercenaryStats stats = ComputeMercenaryStats();
	if (stats.maxDamage <= stats.minDamage)
		return std::max(1, stats.minDamage);
	return stats.minDamage + GenerateRnd(stats.maxDamage - stats.minDamage + 1);
}

void MercenaryAttack(Monster &target, MercenaryClass cls)
{
	MercenaryPlayer._pdir = DirectionToward(MercenaryPlayer.position.tile, target.position.tile);
	ApplyMonsterDamage(DamageType::Physical, target, Fixed26_6::fromInt(AttackDamageForClass(cls)));
}

} // namespace

bool IsMercenarySpawned()
{
	return MercenarySpawned;
}

Player &GetMercenaryPlayer()
{
	return MercenaryPlayer;
}

Displacement GetMercenaryDrawOffset()
{
	return {};
}

void RemoveMercenaryEntity()
{
	MercenarySpawned = false;
	AttackCooldown = 0;
	StuckTicks = 0;
}

void UpdateMercenaryEntity()
{
	if (!MercenaryStateData.hired || MyPlayerIsDead) {
		MercenarySpawned = false;
		return;
	}

	Player &merc = MercenaryPlayer;
	const MercenaryClass cls = MercenaryStateData.activeClass;

	if (!MercenarySpawned) {
		merc = Player {};
		merc._pClass = ClassForMercenary(cls);
		merc.plractive = true;
		merc._pdir = Direction::South;
		merc._pmode = PM_STAND;
		merc.position.tile = MyPlayer->position.tile;
		merc.position.future = merc.position.tile;
		merc.position.old = merc.position.tile;
		merc.position.last = merc.position.tile;
		merc.position.temp = merc.position.tile;
		merc.setLevel(MyPlayer->plrlevel);
		InitPlayerGFX(merc);
		SetPlrAnims(merc);
		Stand(merc._pdir);
		PlaceNearPlayer();
		AttackCooldown = 0;
		StuckTicks = 0;
		MercenarySpawned = true;
		return;
	}

	// Follow the player across levels.
	if (merc.plrlevel != MyPlayer->plrlevel) {
		merc.setLevel(MyPlayer->plrlevel);
		PlaceNearPlayer();
		return;
	}

	// Finish the current step when the walk animation played through. The renderer
	// interpolates the sprite from the walk animation, the tile only changes here.
	if (merc.isWalking() && merc.AnimInfo.isLastFrame()) {
		merc.position.tile = merc.position.temp;
		merc.position.old = merc.position.tile;
		merc.position.future = merc.position.tile;
		Stand(merc._pdir);
	}

	if (AttackCooldown > 0)
		AttackCooldown--;

	if (!merc.isWalking()) {
		if (merc.position.tile == MyPlayer->position.tile) {
			// Never block the player: step aside when sharing a tile.
			if (!StepAside())
				PlaceNearPlayer();
		} else if (Monster *target = FindMercenaryTarget(); target != nullptr) {
			const int distance = merc.position.tile.WalkingDistance(target->position.tile);
			if (distance <= AttackRangeForClass(cls)) {
				merc._pdir = DirectionToward(merc.position.tile, target->position.tile);
				if (merc._pmode != PM_STAND)
					Stand(merc._pdir);
				if (AttackCooldown == 0) {
					MercenaryAttack(*target, cls);
					AttackCooldown = AttackCooldownForClass(cls);
				}
			} else if (!StartStepToward(target->position.tile)) {
				HandleBlockedMovement(target->position.tile);
			}
		} else {
			const int distance = merc.position.tile.WalkingDistance(MyPlayer->position.tile);
			if (distance > 2) {
				if (!StartStepToward(MyPlayer->position.tile))
					HandleBlockedMovement(MyPlayer->position.tile);
			} else {
				StuckTicks = 0;
				if (merc._pmode != PM_STAND)
					Stand(merc._pdir);
			}
		}
	}

	// Advance the animation exactly once per game tick, like the player update does.
	merc.AnimInfo.processAnimation();
	// Safety net: never hand an out of range frame to the renderer.
	if (merc.AnimInfo.numberOfFrames > 0
	    && (merc.AnimInfo.currentFrame < 0 || merc.AnimInfo.currentFrame >= merc.AnimInfo.numberOfFrames))
		merc.AnimInfo.currentFrame = 0;
}

} // namespace devilution
