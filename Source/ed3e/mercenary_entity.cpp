/**
 * @file mercenary_entity.cpp
 *
 * ed-3e mercenary world entity. The mercenary is a standalone Player object
 * (not part of Players[]) so it can reuse the player sprites, animations and
 * item code without touching the network player slots.
 */
#include "ed3e/mercenary_entity.hpp"

#include "diablo.h"
#include "ed3e/mercenary.hpp"
#include "levels/gendung.h"
#include "player.h"
#include "tables/playerdat.hpp"

namespace devilution {

namespace {

Player MercenaryPlayer;
bool MercenarySpawned = false;

/** @brief One tile per this many game ticks. */
constexpr int StepTicks = 8;

struct MercenaryStep {
	bool active = false;
	Point from {};
	Point to {};
	Direction dir = Direction::South;
	int ticksLeft = 0;
};

MercenaryStep Step;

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

/** @brief Direction that reduces the distance to the player most (axis based). */
Direction DirectionTowardPlayer()
{
	const Displacement delta = MyPlayer->position.tile - MercenaryPlayer.position.tile;
	if (std::abs(delta.deltaX) >= std::abs(delta.deltaY))
		return delta.deltaX > 0 ? Direction::East : Direction::West;
	return delta.deltaY > 0 ? Direction::South : Direction::North;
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
}

void UpdateMercenaryEntity()
{
	if (!MercenaryStateData.hired || MyPlayerIsDead) {
		MercenarySpawned = false;
		return;
	}

	Player &merc = MercenaryPlayer;

	if (!MercenarySpawned) {
		merc = Player {};
		merc._pClass = ClassForMercenary(MercenaryStateData.activeClass);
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

	const int distance = merc.position.tile.WalkingDistance(MyPlayer->position.tile);
	if (distance > 2) {
		StartStep(DirectionTowardPlayer());
	} else if (merc._pmode != PM_STAND) {
		merc._pmode = PM_STAND;
		NewPlrAnim(merc, player_graphic::Stand, merc._pdir);
	}
}

} // namespace devilution
