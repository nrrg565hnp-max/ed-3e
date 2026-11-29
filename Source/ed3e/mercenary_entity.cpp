/**
 * @file mercenary_entity.cpp
 *
 * ed-3e mercenary world entity. The mercenary is a standalone Player object
 * (not part of Players[]) so it can reuse the player sprites, animations and
 * item code without touching the network player slots.
 */
#include "ed3e/mercenary_entity.hpp"

#include <cstdlib>

#include "diablo.h"
#include "ed3e/mercenary.hpp"
#include "engine/random.hpp"
#include "levels/gendung.h"
#include "monster.h"
#include "player.h"
#include "tables/playerdat.hpp"
#include "utils/fixed_point.hpp"

namespace devilution {

namespace {

Player MercenaryPlayer;
bool MercenarySpawned = false;

/** @brief One tile per this many game ticks. */
constexpr int StepTicks = 8;
/** @brief Range in tiles in which the mercenary looks for enemies. */
constexpr int FindRange = 10;

struct MercenaryStep {
	bool active = false;
	Point from {};
	Point to {};
	Direction dir = Direction::South;
	int ticksLeft = 0;
};

MercenaryStep Step;
int AttackCooldown = 0;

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

int LevelOf(MercenaryClass cls)
{
	const int level = MercenaryStateData.profiles[static_cast<int>(cls)].level;
	return level > 0 ? level : 1;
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

Direction DirectionToward(Point from, Point to)
{
	const Displacement delta = to - from;
	if (std::abs(delta.deltaX) >= std::abs(delta.deltaY))
		return delta.deltaX > 0 ? Direction::East : Direction::West;
	return delta.deltaY > 0 ? Direction::South : Direction::North;
}

void AdvanceMercenaryAnimation()
{
	AnimationInfo &anim = MercenaryPlayer.AnimInfo;
	if (anim.numberOfFrames <= 0 || anim.ticksPerFrame <= 0)
		return;
	anim.tickCounterOfCurrentFrame++;
	if (anim.tickCounterOfCurrentFrame >= anim.ticksPerFrame) {
		anim.tickCounterOfCurrentFrame = 0;
		anim.currentFrame++;
		if (anim.currentFrame >= anim.numberOfFrames)
			anim.currentFrame = 0;
	}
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
		if (PosOkPlayer(*MyPlayer, candidate)) {
			target = candidate;
			break;
		}
	}

	merc.position.tile = target;
	merc.position.future = target;
	merc.position.old = target;
	merc.position.last = target;
	Step.active = false;
	merc._pmode = PM_STAND;
	NewPlrAnim(merc, player_graphic::Stand, merc._pdir);
}

void StartStep(Direction dir)
{
	Player &merc = MercenaryPlayer;
	const Point from = merc.position.tile;
	const Point to = from + DeltaForDirection(dir);
	if (!PosOkPlayer(*MyPlayer, to))
		return;

	Step.active = true;
	Step.from = from;
	Step.to = to;
	Step.dir = dir;
	Step.ticksLeft = StepTicks;

	merc._pdir = dir;
	merc._pmode = WalkModeForDirection(dir);
	// The engine interpolates the sprite from the future tile back to the old one.
	merc.position.old = from;
	merc.position.tile = to;
	merc.position.future = to;
	NewPlrAnim(merc, player_graphic::Walk, dir);
}

void FinishStep()
{
	Player &merc = MercenaryPlayer;
	Step.active = false;
	merc.position.old = Step.to;
	merc.position.tile = Step.to;
	merc.position.future = Step.to;
	merc._pmode = PM_STAND;
	NewPlrAnim(merc, player_graphic::Stand, merc._pdir);
}

/** @brief Steps the mercenary off the tile it shares with the player. */
void StepAside()
{
	Player &merc = MercenaryPlayer;
	const Point base = merc.position.tile;
	static const Displacement Offsets[] = {
		{ 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 }, { 1, 1 }, { -1, -1 }, { 1, -1 }, { -1, 1 }
	};
	for (const Displacement &offset : Offsets) {
		const Point candidate = base + offset;
		if (PosOkPlayer(*MyPlayer, candidate)) {
			Step.active = false;
			merc.position.tile = candidate;
			merc.position.future = candidate;
			merc.position.old = candidate;
			merc._pmode = PM_STAND;
			NewPlrAnim(merc, player_graphic::Stand, merc._pdir);
			return;
		}
	}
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
	Step.active = false;
	AttackCooldown = 0;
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
		merc.setLevel(MyPlayer->plrlevel);
		InitPlayerGFX(merc);
		SetPlrAnims(merc);
		NewPlrAnim(merc, player_graphic::Stand, merc._pdir);
		PlaceNearPlayer();
		AttackCooldown = 0;
		MercenarySpawned = true;
		return;
	}

	// Follow the player across levels.
	if (merc.plrlevel != MyPlayer->plrlevel) {
		merc.setLevel(MyPlayer->plrlevel);
		PlaceNearPlayer();
		return;
	}

	AdvanceMercenaryAnimation();
	if (AttackCooldown > 0)
		AttackCooldown--;

	if (Step.active) {
		if (--Step.ticksLeft <= 0)
			FinishStep();
		return;
	}

	// Never block the player: step aside when sharing a tile.
	if (merc.position.tile == MyPlayer->position.tile) {
		StepAside();
		return;
	}

	Monster *target = FindMercenaryTarget();
	if (target != nullptr) {
		const int distance = merc.position.tile.WalkingDistance(target->position.tile);
		if (distance <= AttackRangeForClass(cls)) {
			merc._pdir = DirectionToward(merc.position.tile, target->position.tile);
			if (merc._pmode != PM_STAND) {
				merc._pmode = PM_STAND;
				NewPlrAnim(merc, player_graphic::Stand, merc._pdir);
			}
			if (AttackCooldown == 0) {
				MercenaryAttack(*target, cls);
				AttackCooldown = AttackCooldownForClass(cls);
			}
			return;
		}
		StartStep(DirectionToward(merc.position.tile, target->position.tile));
		return;
	}

	// No enemies: stay near the player.
	if (merc.position.tile.WalkingDistance(MyPlayer->position.tile) > 2) {
		StartStep(DirectionToward(merc.position.tile, MyPlayer->position.tile));
	} else if (merc._pmode != PM_STAND) {
		merc._pmode = PM_STAND;
		NewPlrAnim(merc, player_graphic::Stand, merc._pdir);
	}
}

} // namespace devilution
