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
#include <cstring>

#include "diablo.h"
#include "ed3e/mercenary.hpp"
#include "ed3e/mercenary_inventory.hpp"
#include "ed3e/mercenary_panel.hpp"
#include "effects.h"
#include "engine/animationinfo.h"
#include "engine/path.h"
#include "engine/random.hpp"
#include "engine/sound.h"
#include "levels/dun_tile_data.hpp"
#include "levels/gendung.h"
#include "levels/tile_properties.hpp"
#include "missiles.h"
#include "monster.h"
#include "multi.h"
#include "player.h"
#include "tables/playerdat.hpp"
#include "tables/spelldat.h"
#include "utils/fixed_point.hpp"
#include "utils/log.hpp"

namespace devilution {

namespace {

Player MercenaryPlayer;
bool MercenarySpawned = false;

/** @brief Range in tiles in which the mercenary looks for enemies. */
constexpr int FindRange = 10;
/**
 * @brief Range in tiles a mercenary with a ranged weapon (bow, spell) attacks from.
 *
 * A class only fights at range while it actually holds a ranged weapon, see AttackRangeForClass().
 */
constexpr int RangedAttackRange = 7;
/** @brief Walking further away than this makes the mercenary give up and appear next to the player. */
constexpr int TeleportDistance = 12;
/** @brief Game ticks without a possible step before giving up on pathing. */
constexpr int StuckTickLimit = 60;

int StuckTicks = 0;
int PathCooldown = 0;
/** @brief Game ticks the mercenary keeps playing the "got hit" animation. */
int HitRecoveryTicks = 0;
/** @brief Monster the running attack animation is aimed at (-1 when none). */
int AttackTargetIndex = -1;
/** @brief Projectile the running cast animation will fire (MissileID::Null when not casting). */
MissileID PendingSpell = MissileID::Null;
/** @brief Bolts a charged bolt cast fires at once. */
constexpr int ChargedBoltProjectiles = 3;
/**
 * @brief Game ticks the sorcerer waits after a cast before starting the next one.
 *
 * The cast animation is 12 ticks long, so this halves its attack rate (12 cast + 12
 * recovery). Without the recovery a sorcerer mercenary fired about 1.7 spells per second,
 * which made the warrior and rogue look pointless.
 */
constexpr int SorcererCastRecoveryTicks = 12;
int CastRecoveryTicks = 0;

/**
 * @brief The recent tiles the followed player walked through (ring buffer).
 *
 * ed-3e: the mercenary follows the tile the player just left instead of the player's own
 * tile. Walking towards the player's tile ends every step right next to the player, and
 * the next step would have to enter the player's tile, which is not allowed - so the
 * mercenary stopped after every single step, which looked like stuttering.
 */
constexpr int FollowTrailLength = 8;
Point FollowTrail[FollowTrailLength];
int FollowTrailNewest = -1;
int FollowTrailCount = 0;

/** @brief Starts a fresh trail at the player's current tile. */
void ResetFollowTrail()
{
	FollowTrailNewest = 0;
	FollowTrailCount = 1;
	FollowTrail[0] = MyPlayer->position.tile;
}

/** @brief Remembers the tile the player just walked onto. */
void PushFollowTrail(Point tile)
{
	if (FollowTrailNewest >= 0 && FollowTrail[FollowTrailNewest] == tile)
		return;
	FollowTrailNewest = (FollowTrailNewest + 1) % FollowTrailLength;
	FollowTrail[FollowTrailNewest] = tile;
	FollowTrailCount = std::min(FollowTrailCount + 1, FollowTrailLength);
}

/** @brief Tile to walk to so the mercenary keeps moving behind a walking player. */
Point FollowTarget()
{
	if (FollowTrailCount < 2)
		return MyPlayer->position.tile;
	// The tile the player has already left: free, and still next to the player.
	return FollowTrail[(FollowTrailNewest + FollowTrailLength - 1) % FollowTrailLength];
}

int8_t MercenaryPath[MaxPathLengthMonsters];

/** @brief Path to the current destination, consumed one tile at a time. */
struct MercenaryPathCache {
	int8_t steps[MaxPathLengthMonsters] = {};
	int length = 0;
	int next = 0;
	Point goal {};
};
MercenaryPathCache PathCache;

void ResetPathCache()
{
	PathCache.length = 0;
	PathCache.next = 0;
}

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

/**
 * @brief Direction of a path step returned by FindPath().
 *
 * The step codes are the tags documented in engine/path.h (GetPathDirection):
 *      dx -1 0 1
 *      +-------
 * dy -1| 5 1 6
 *     0| 2 0 3
 *     1| 8 4 7
 * They are deliberately not the WALK_* player path values.
 */
Direction DirectionForWalkStep(int8_t step)
{
	switch (step) {
	case 1: return Direction::North;
	case 2: return Direction::West;
	case 3: return Direction::East;
	case 4: return Direction::South;
	case 5: return Direction::NorthWest;
	case 6: return Direction::NorthEast;
	case 7: return Direction::SouthEast;
	case 8: return Direction::SouthWest;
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
	ResetPathCache();
	Stand(merc._pdir);
	ResetFollowTrail();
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
	// The skipped frames mirror the player's run mode (see StartWalkAnimation()), so the
	// mercenary runs when the player runs and walks when the player walks.
	const int8_t skippedFrames = gbRunMode ? 2 : -2;
	NewPlrAnim(merc, player_graphic::Walk, dir, AnimationDistributionFlags::ProcessAnimationPending, skippedFrames);
	return true;
}

/**
 * @brief Starts the next walk step toward the destination.
 *
 * The path is cached and consumed one tile at a time; path finding only runs when the
 * cache is empty or the destination moved away. Running A* on every game tick made the
 * whole game logic hitch, which showed up as stuttering movement.
 */
bool StartStepToward(Point destination)
{
	if (PathCache.next < PathCache.length && PathCache.goal.WalkingDistance(destination) <= 3) {
		if (StartStep(DirectionForWalkStep(PathCache.steps[PathCache.next]))) {
			PathCache.next++;
			return true;
		}
		ResetPathCache();
	}

	if (PathCooldown > 0) {
		PathCooldown--;
		return false;
	}

	const int steps = FindPath(
	    CanStep,
	    [](Point position) { return MercenaryCanStandOn(position); },
	    MercenaryPlayer.position.tile,
	    destination,
	    MercenaryPath,
	    MaxPathLengthMonsters);
	if (steps == 0) {
		// Do not retry path finding on every game tick while the way is blocked.
		PathCooldown = 10;
		ResetPathCache();
		return false;
	}

	const Direction firstDir = DirectionForWalkStep(MercenaryPath[0]);
	if (MercenaryPlayer.position.tile + DeltaForDirection(firstDir) == MyPlayer->position.tile) {
		// The player stands on the next tile; there is nowhere left to walk to.
		ResetPathCache();
		return false;
	}

	PathCache.length = steps;
	PathCache.next = 0;
	PathCache.goal = destination;
	std::memcpy(PathCache.steps, MercenaryPath, static_cast<size_t>(steps));
	if (!StartStep(DirectionForWalkStep(PathCache.steps[0]))) {
		ResetPathCache();
		// The path finding and the walkability check disagree (the first step is not a
		// tile the mercenary may stand on). Fall back to the neighbouring tile that gets
		// closest to the destination instead of standing around.
		const Point from = MercenaryPlayer.position.tile;
		const int baseDistance = from.WalkingDistance(destination);
		int bestDistance = baseDistance;
		Direction bestDir = Direction::South;
		bool found = false;
		for (const Direction dir : { Direction::North, Direction::South, Direction::East, Direction::West,
		         Direction::NorthEast, Direction::NorthWest, Direction::SouthEast, Direction::SouthWest }) {
			const Point candidate = from + DeltaForDirection(dir);
			if (!MercenaryCanStandOn(candidate))
				continue;
			const int distance = candidate.WalkingDistance(destination);
			if (!found || distance < bestDistance) {
				bestDir = dir;
				bestDistance = distance;
				found = true;
			}
		}
		if (!found || bestDistance >= baseDistance) {
			PathCooldown = 10;
			return false;
		}
		return StartStep(bestDir);
	}
	PathCache.next = 1;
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

/**
 * @brief Nearest monster the mercenary should engage, or nullptr.
 *
 * ed-3e: the mercenary only engages what the player can actually see, i.e. monsters
 * inside the player's light radius. Picking targets from a fixed 10 tile radius made it
 * run off at things the player never saw.
 *
 * Being inside the radius is not enough on its own: the radius is a plain grid distance
 * and knows nothing about walls, so it also covers the room behind a wall or the area
 * around a corner. The vision flags (IsTileLit) are what the engine itself uses to decide
 * whether the player can see a tile - they are built from the player's light and stop at
 * walls - so the mercenary uses the same test as the cursor and monster tracking.
 */
Monster *FindMercenaryTarget()
{
	const Point mercTile = MercenaryPlayer.position.tile;
	const Point playerTile = MyPlayer->position.tile;
	const int range = std::clamp<int>(MyPlayer->_pLightRad, 4, FindRange);
	Monster *best = nullptr;
	int bestDistance = range + 1;

	for (unsigned i = 0; i < ActiveMonsterCount; i++) {
		Monster &monster = Monsters[ActiveMonsters[i]];
		if (monster.isInvalid || monster.hitPoints <= 0)
			continue;
		// ed-3e: revived monsters fight for the player, so the mercenary is on their side.
		if (monster.isPlayerMinion())
			continue;
		if ((monster.flags & MFLAG_HIDDEN) != 0)
			continue; // faded out, the player can not target it either
		if (!monster.isPossibleToHit())
			continue; // statues, monsters in a cutscene, ... can not be damaged
		if (!IsTileLit(monster.position.tile))
			continue; // out of sight, e.g. behind a wall
		if (playerTile.WalkingDistance(monster.position.tile) > range)
			continue;
		const int distance = mercTile.WalkingDistance(monster.position.tile);
		if (distance < bestDistance) {
			bestDistance = distance;
			best = &monster;
		}
	}

	return best;
}


/** @brief True when the mercenary holds a bow, i.e. the rogue's ranged weapon. */
bool MercenaryHoldsBow()
{
	const Player &merc = MercenaryPlayer;
	for (const int slot : { INVLOC_HAND_LEFT, INVLOC_HAND_RIGHT }) {
		const Item &item = merc.InvBody[slot];
		if (!item.isEmpty() && item._itype == ItemType::Bow)
			return true;
	}
	return false;
}

/**
 * @brief How far away from a monster the mercenary starts its attack.
 *
 * ed-3e: a class fights at range only while it holds a ranged weapon. The rogue shoots with a
 * bow and falls back to melee - like the warrior - when she has no weapon at all.
 */
int AttackRangeForClass(MercenaryClass cls)
{
	switch (cls) {
	case MercenaryClass::Warrior:
		return 1;
	case MercenaryClass::Rogue:
		return MercenaryHoldsBow() ? RangedAttackRange : 1;
	case MercenaryClass::Sorcerer:
		return RangedAttackRange;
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

bool IsAttacking()
{
	return MercenaryPlayer._pmode == PM_ATTACK || MercenaryPlayer._pmode == PM_RATTACK
	    || MercenaryPlayer._pmode == PM_SPELL;
}

void MercenaryAttack(Monster &target, MercenaryClass cls);
/** @brief Fires the spell of a running cast animation at the target. */
void CastMercenarySpell(Monster &target);
/** @brief Releases the arrow of a running shooting animation toward the given tile. */
void ShootMercenaryArrow(Point destination);

/**
 * @brief Starts the attack animation towards the target.
 *
 * The mercenary attacks like a player: the swing animation drives the attack, the
 * damage is applied on its action frame (DoAttack() does the same for the player) and
 * the tile change/stand is done when the animation ends. There is no invisible instant
 * hit on a timer.
 *
 * ed-3e: the sorcerer has no melee attack. It casts one of its two attack spells, picked
 * at random for every attack, with the same cast animation and action frame a player
 * uses. Casting costs no mana - the mercenary has none. The rogue shoots an arrow while
 * she holds a bow (like a player's ranged attack) and otherwise fights in melee.
 */
void StartAttackAnimation(Monster &target, MercenaryClass cls)
{
	Player &merc = MercenaryPlayer;
	const Direction dir = DirectionToward(merc.position.tile, target.position.tile);
	merc._pdir = dir;
	merc.position.future = merc.position.tile;
	merc.position.temp = merc.position.tile;
	if (cls == MercenaryClass::Sorcerer) {
		// 50 / 50 between the two attack spells.
		PendingSpell = GenerateRnd(2) == 0 ? MissileID::Firebolt : MissileID::ChargedBolt;
		merc.executedSpell.spellId = PendingSpell == MissileID::Firebolt ? SpellID::Firebolt : SpellID::ChargedBolt;
		NewPlrAnim(merc, GetPlayerGraphicForSpell(merc.executedSpell.spellId), dir,
		    AnimationDistributionFlags::ProcessAnimationPending, 0, merc._pSFNum);
		merc._pmode = PM_SPELL;
		PlaySfxLoc(GetSpellData(merc.executedSpell.spellId).sSFX, merc.position.tile);
	} else if (cls == MercenaryClass::Rogue && MercenaryHoldsBow()) {
		// The arrow is released on the action frame, the aim is stored in position.temp exactly
		// like a player's ranged attack does (see StartRangeAttack()).
		merc.position.temp = target.position.tile;
		NewPlrAnim(merc, player_graphic::Attack, dir, AnimationDistributionFlags::ProcessAnimationPending, 0, merc._pAFNum);
		merc._pmode = PM_RATTACK;
	} else {
		NewPlrAnim(merc, player_graphic::Attack, dir, AnimationDistributionFlags::ProcessAnimationPending, 0, merc._pAFNum);
		merc._pmode = PM_ATTACK;
	}
	AttackTargetIndex = static_cast<int>(target.getId());
}

/** @brief Releases the arrow of a running shooting animation toward the given tile. */
void ShootMercenaryArrow(Point destination)
{
	const Player &merc = MercenaryPlayer;
	const Direction dir = DirectionToward(merc.position.tile, destination);
	// ed-3e: this is the arrow a player with a bow fires. Damage and to-hit values are the
	// mercenary's own (see MissileDamageSource()) while the hit is credited to the player.
	Missile *missile = AddMissile(
	    merc.position.tile, destination, dir, MissileID::Arrow, TARGET_MONSTERS, MyPlayer->getId(), 0, 0);
	if (missile != nullptr)
		missile->_miMercenary = true;
	PlaySfxLoc(SfxID::ShootBow, merc.position.tile);
}

/** @brief Advances the attack animation and lands the blow on its action frame. */
void TickAttack(MercenaryClass cls)
{
	Player &merc = MercenaryPlayer;
	if (merc._pmode == PM_SPELL) {
		// The player's DoSpell() releases the spell on the cast animation's action frame.
		if (merc.AnimInfo.currentFrame == merc._pSFNum && AttackTargetIndex >= 0) {
			const int index = AttackTargetIndex;
			AttackTargetIndex = -1;
			Monster &target = Monsters[static_cast<size_t>(index)];
			if (!target.isInvalid && target.hitPoints > 0)
				CastMercenarySpell(target);
		}
		if (merc.AnimInfo.isLastFrame()) {
			Stand(merc._pdir);
			// ed-3e: the sorcerer casts at half the animation rate (see SorcererCastRecoveryTicks).
			CastRecoveryTicks = SorcererCastRecoveryTicks;
		}
		return;
	}

	if (merc._pmode == PM_RATTACK) {
		// The arrow flies to the aimed tile and hits whatever it collides with, so the target is
		// not checked again here (a player's arrow behaves the same way).
		if (merc.AnimInfo.currentFrame == merc._pAFNum - 1 && AttackTargetIndex >= 0) {
			AttackTargetIndex = -1;
			ShootMercenaryArrow(merc.position.temp);
		}
		if (merc.AnimInfo.isLastFrame())
			Stand(merc._pdir);
		return;
	}

	if (merc.AnimInfo.currentFrame == merc._pAFNum - 2)
		PlaySfxLoc(SfxID::Swing, merc.position.tile);

	if (merc.AnimInfo.currentFrame == merc._pAFNum - 1 && AttackTargetIndex >= 0) {
		const int index = AttackTargetIndex;
		AttackTargetIndex = -1;
		Monster &target = Monsters[static_cast<size_t>(index)];
		if (!target.isInvalid && target.hitPoints > 0
		    && merc.position.tile.WalkingDistance(target.position.tile) <= AttackRangeForClass(cls)) {
			MercenaryAttack(target, cls);
		}
	}

	if (merc.AnimInfo.isLastFrame())
		Stand(merc._pdir);
}

void CastMercenarySpell(Monster &target)
{
	if (PendingSpell == MissileID::Null)
		return;
	if (!target.isPossibleToHit())
		return;

	const Player &merc = MercenaryPlayer;
	const Point destination = target.position.tile;
	const Direction dir = DirectionToward(merc.position.tile, destination);
	const int damage = AttackDamageForClass(MercenaryClass::Sorcerer);
	// The mercenary has no player slot, so its missiles belong to the player: that is
	// what CheckMissileCol() credits the kill to (Monster::whoHit is a player bitmask).
	// Never pass MercenaryPlayer here, its getId() is not a valid player index.
	Player &owner = *MyPlayer;
	if (PendingSpell == MissileID::Firebolt) {
		AddMissile(merc.position.tile, destination, dir, MissileID::Firebolt, TARGET_MONSTERS, owner, damage, 0);
		return;
	}
	// Charged bolt throws a small fan of bolts, so every bolt carries a part of the damage.
	const int boltDamage = std::max(1, damage / 2);
	for (int bolt = 0; bolt < ChargedBoltProjectiles; bolt++)
		AddMissile(merc.position.tile, destination, dir, MissileID::ChargedBolt, TARGET_MONSTERS, owner, boltDamage, 0);
}

void MercenaryAttack(Monster &target, MercenaryClass cls)
{
	if (!target.isPossibleToHit())
		return;
	if (target.tryLiftGargoyle())
		return;
	MercenaryPlayer._pdir = DirectionToward(MercenaryPlayer.position.tile, target.position.tile);
	const Fixed26_6 damage = Fixed26_6::fromInt(AttackDamageForClass(cls));
	// The mercenary has no player slot, so its kills belong to the player: M_StartKill()
	// tags the killer and MonsterDeath() splits the experience with Monster::whoHit,
	// which is a bitmask indexed by Player::getId(). Never pass MercenaryPlayer here.
	Player &owner = *MyPlayer;
	ApplyMonsterDamage(DamageType::Physical, target, damage);

	// ed-3e: the mercenary steals life from its target like a player does. The engine only does
	// that inside PlrHitMonst(), which never runs for the mercenary, so a skull in a socketed
	// weapon had no effect at all.
	int64_t stolen = 0;
	if (HasAnyOf(MercenaryPlayer._pIFlags, ItemSpecialEffect::StealLife3 | ItemSpecialEffect::StealLife5)) {
		stolen = HasAnyOf(MercenaryPlayer._pIFlags, ItemSpecialEffect::StealLife5) ? 5 * damage.raw() / 100 : 3 * damage.raw() / 100;
	} else if (HasAnyOf(MercenaryPlayer._pIFlags, ItemSpecialEffect::RandomStealLife)) {
		stolen = GenerateRnd(damage.raw() / 8);
	}
	if (stolen > 0) {
		MercenaryPlayer._pHitPoints = std::min(MercenaryPlayer._pHitPoints + Fixed26_6::fromRaw(static_cast<int32_t>(stolen)), MercenaryPlayer._pMaxHP);
		MercenaryPlayer._pHPBase = std::min(MercenaryPlayer._pHPBase + Fixed26_6::fromRaw(static_cast<int32_t>(stolen)), MercenaryPlayer._pMaxHPBase);
	}
	// ApplyMonsterDamage() only lowers the hit points. The caller has to run the hit
	// reaction or the death sequence itself, exactly like PlrHitMonst() does. Skipping
	// this left the monster with no life but still in its normal mode: the engine then
	// refuses to target it (hasNoLife()), while its AI keeps chasing and hitting the
	// player - the unkillable zombie monster.
	if (target.hasNoLife())
		M_StartKill(target, owner);
	else
		M_StartHit(target, owner, damage.raw());
}

} // namespace

bool IsMercenarySpawned()
{
	return MercenarySpawned;
}

bool IsMercenaryAllowed()
{
	// ed-3e: multiplayer games have no mercenary at all (like Diablo III).
	return !gbIsMultiplayer;
}

bool IsMercenaryFighting()
{
	if (!IsMercenaryAllowed() || !MercenaryStateData.hired || !MercenarySpawned)
		return false;
	return true;
}

Player &GetMercenaryPlayer()
{
	return MercenaryPlayer;
}

void StartMercenaryGotHit(Point attacker)
{
	if (!MercenarySpawned)
		return;

	Player &merc = MercenaryPlayer;
	const Direction dir = DirectionToward(merc.position.tile, attacker);
	merc._pdir = dir;
	merc._pmode = PM_GOTHIT;
	merc.position.future = merc.position.tile;
	merc.position.temp = merc.position.tile;
	NewPlrAnim(merc, player_graphic::Hit, dir);
	// Hold the animation for a moment instead of walking on in the same tick.
	HitRecoveryTicks = 6;
	AttackTargetIndex = -1;
}

bool IsMercenaryAt(Point position)
{
	if (!IsMercenaryFighting())
		return false;
	const Player &merc = MercenaryPlayer;
	return merc.position.tile == position || merc.position.future == position;
}

Displacement GetMercenaryDrawOffset()
{
	return {};
}

void ResetMercenarySession()
{
	CloseMercenaryPanels();
	RemoveMercenaryEntity();
	// ed-3e: a multiplayer game has no mercenary, but the mercenary of the single
	// player save must survive it - never dismiss it just because the player joined
	// a game online.
	if (IsMercenaryAllowed())
		ResetMercenaryState();
}

void RemoveMercenaryEntity()
{
	MercenarySpawned = false;
	StuckTicks = 0;
	HitRecoveryTicks = 0;
	AttackTargetIndex = -1;
	PendingSpell = MissileID::Null;
	CastRecoveryTicks = 0;
	FollowTrailNewest = -1;
	FollowTrailCount = 0;
}

void RefreshMercenaryAnimation()
{
	if (!MercenarySpawned)
		return;
	Player &merc = MercenaryPlayer;
	InitPlayerGFX(merc);
	SetPlrAnims(merc);
	Stand(merc._pdir);
}

void UpdateMercenaryEntity()
{
	// ed-3e: multiplayer games have no mercenary at all (like Diablo III).
	if (!IsMercenaryAllowed() || !MercenaryStateData.hired || MyPlayerIsDead) {
		MercenarySpawned = false;
		return;
	}

	// ed-3e: the mercenary levels with the player, so keep its level and hit points
	// up to date before it acts this tick.
	SyncMercenaryLevel();
	PushFollowTrail(MyPlayer->position.tile);

	Player &merc = MercenaryPlayer;
	const MercenaryClass cls = MercenaryStateData.activeClass;

	if (!MercenarySpawned || merc._pClass != ClassForMercenary(cls)) {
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
		// ed-3e: bring back the equipment and backpack of this class (a fresh mercenary of
		// the same class is the same person, so its gear is kept across deaths).
		PullMercenaryInventory();
		// The gear decides the weapon graphic and the attack values, so it is calculated before
		// the sprites are loaded.
		RefreshMercenaryStats();
		InitPlayerGFX(merc);
		SetPlrAnims(merc);
		Stand(merc._pdir);
		PlaceNearPlayer();
		StuckTicks = 0;
		MercenarySpawned = true;
		return;
	}

	// Follow the player across levels.
	if (merc.plrlevel != MyPlayer->plrlevel) {
		merc.setLevel(MyPlayer->plrlevel);
		// The walk/idle frame counts differ between town and dungeon (SetPlrAnims picks
		// them by level type), so they have to be refreshed - otherwise the mercenary
		// keeps the town walk animation and moves at a different speed than the player.
		SetPlrAnims(merc);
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


	// ed-3e: tick down the sorcerer's post cast recovery (see SorcererCastRecoveryTicks).
	if (CastRecoveryTicks > 0)
		CastRecoveryTicks--;

	if (HitRecoveryTicks > 0) {
		// ed-3e: a monster just hit the mercenary, let the "got hit" animation play out
		// before it walks on again.
		HitRecoveryTicks--;
		if (HitRecoveryTicks == 0)
			Stand(merc._pdir);
	} else if (IsAttacking()) {
		TickAttack(cls);
	} else if (!merc.isWalking()) {
		if (merc.position.tile == MyPlayer->position.tile) {
			// Never block the player: step aside when sharing a tile.
			if (!StepAside())
				PlaceNearPlayer();
		} else {
			Monster *target = FindMercenaryTarget();
			if (target != nullptr) {
				const int distance = merc.position.tile.WalkingDistance(target->position.tile);
				if (distance <= AttackRangeForClass(cls)) {
					if (CastRecoveryTicks > 0) {
						// ed-3e: still recovering from the last spell, wait facing the target.
						if (merc._pmode != PM_STAND)
							Stand(merc._pdir);
					} else {
						StartAttackAnimation(*target, cls);
					}
				} else if (!StartStepToward(target->position.tile)) {
					HandleBlockedMovement(target->position.tile);
				}
			} else {
				const Point followTarget = FollowTarget();
				if (merc.position.tile == followTarget) {
					// Standing on the trail tile: the player stopped, so stop as well.
					StuckTicks = 0;
					if (merc._pmode != PM_STAND)
						Stand(merc._pdir);
				} else if (followTarget == MyPlayer->position.tile) {
					// No trail yet (the player has not walked anywhere since the mercenary
					// spawned). Stay next to the player - walking onto its tile is not
					// possible and must not count as being stuck.
					const Displacement delta = MyPlayer->position.tile - merc.position.tile;
					const bool adjacent = std::abs(delta.deltaX) <= 1 && std::abs(delta.deltaY) <= 1;
					if (adjacent) {
						StuckTicks = 0;
						if (merc._pmode != PM_STAND)
							Stand(merc._pdir);
					} else if (!StartStepToward(MyPlayer->position.tile)) {
						HandleBlockedMovement(MyPlayer->position.tile);
					}
				} else if (!StartStepToward(followTarget)) {
					// The trail tile may be unreachable, fall back to the player's own tile.
					if (!StartStepToward(MyPlayer->position.tile))
						HandleBlockedMovement(MyPlayer->position.tile);
				}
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
