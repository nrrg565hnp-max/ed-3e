/**
 * @file revive.cpp
 *
 * ed-3e revive implementation, see revive.hpp.
 */
#include "ed3e/revive.hpp"

#include <algorithm>

#include "ed3e/elemental.hpp"
#include "engine/palette.h"
#include "engine/render/clx_render.hpp"
#include "engine/render/primitive_render.hpp"
#include "levels/dun_tile_data.hpp"
#include "levels/gendung.h"
#include "gmenu.h"
#include "minitext.h"
#include "levels/tile_properties.hpp"
#include "missiles.h"
#include "monster.h"
#include "player.h"
#include "tables/monstdat.h"
#include "utils/language.h"
#include "utils/log.hpp"

namespace devilution {
namespace {

/** Monster type (plus one) of the corpse on a tile, 0 when the tile has no known corpse. */
int16_t CorpseMonsterType[MAXDUNX][MAXDUNY];

/** Index of the currently revived monster in the Monsters array, -1 when there is none. */
int RevivedMonsterIndex = -1;

/** Monster type the revive was raised from, so it can be brought back on a new level. */
_monster_id RevivedType = static_cast<_monster_id>(0);
/** True while a revive is owed to the player (raised, not dead). */
bool ReviveOwed = false;
/** Hit points the revive had when it last existed, restored when it is re-spawned. */
int RevivedHitPoints = 0;
/** Level the revive currently lives on. */
int RevivedLevel = -1;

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
	// The picture is the monster's own stand frame, drawn centred on the 32x32 box, and a monster
	// frame is much taller than the box (the cow's is 118 pixels). The box therefore has to sit far
	// enough below the mercenary portrait - that one is at (8, 56) with a 7 pixel bar and a 48
	// pixel frame, so it ends at 111 - for the picture not to reach up into it. At 168 the cow's
	// picture starts at 129, which keeps a clear gap under the mercenary portrait.
	constexpr int CompanionPortraitTop = 168;
	return { 8, CompanionPortraitTop };
}

} // namespace

void Ed3eNoteMonsterCorpse(const Monster &monster)
{
	// Only ordinary monsters can be revived, so only their corpses are remembered.
	if (monster.isUnique())
		return;
	const Point tile = monster.position.tile;
	CorpseMonsterType[tile.x][tile.y] = static_cast<int16_t>(monster.type().type + 1);
}

void Ed3eClearReviveState()
{
	std::fill(&CorpseMonsterType[0][0], &CorpseMonsterType[0][0] + MAXDUNX * MAXDUNY, 0);
	RevivedMonsterIndex = -1;
	ReviveOwed = false;
	RevivedHitPoints = 0;
	RevivedLevel = -1;
}

bool Ed3eIsTrackedRevived(const Monster &monster)
{
	return RevivedMonsterIndex >= 0 && monster.getId() == static_cast<uint16_t>(RevivedMonsterIndex);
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
/**
 * @brief Retires the revived monster.
 *
 * The same treatment as the elemental: a real death goes through the engine's own clean up,
 * because marking a minion invalid leaves it alive in the reserved golem slots (which
 * DeleteMonsterList parks in the holding cell and clears the flag of).
 */
void RetireRevivedMonster(Monster &monster)
{
	if (monster.isInvalid || monster.hitPoints <= 0)
		return;
	LogInfo("ed3e: retiring revive at index {} position {}:{}",
	    monster.getId(), monster.position.tile.x, monster.position.tile.y);
	monster.ai = MonsterAIID::Golem;
	monster.flags |= MFLAG_GOLEM;
	StartMonsterDeath(monster, *MyPlayer, false);
}

void RemoveRevivedMonster(bool immediate = false)
{
	Monster *monster = Ed3eGetRevivedMonster();
	if (monster == nullptr) {
		RevivedMonsterIndex = -1;
		return;
	}
	if (!immediate) {
		RetireRevivedMonster(*monster);
		RevivedMonsterIndex = -1;
		return;
	}
	RevivedMonsterIndex = -1;
	// Same as the death cleanup, but the corpse is deliberately not added: a replaced revive is
	// gone for good and must not be raisable again.
	dMonster[monster->position.tile.x][monster->position.tile.y] = 0;
	MarkWalkabilityChanged();
	monster->isInvalid = true;
	monster->animInfo.sprites = std::nullopt;
	monster->ai = MonsterAIID::Golem;
	monster->position.tile = GolemHoldingCell;
	monster->position.old = GolemHoldingCell;
	monster->position.future = GolemHoldingCell;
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
	// The town has no monster type table or monster graphics, so a revive there renders as
	// whatever sprite happens to be at that index (the blacksmith, for example).
	if (leveltype == DTYPE_TOWN)
		return false;
	if (!FindRevivableCorpse(tile))
		return false;
	const int16_t storedType = CorpseMonsterType[tile.x][tile.y];
	if (storedType == 0)
		return false;
	const auto monsterType = static_cast<_monster_id>(storedType - 1);
	// A runtime added monster id can exceed what the table knows about (an old corpse array
	// stored only 8 bits), and an id outside the table would hand a garbage path to the sound
	// loader.
	if (monsterType < 0 || static_cast<size_t>(monsterType) >= MonstersData.size()) {
		LogError(StrCat("ed3e: refusing to revive unknown monster type ", static_cast<int>(monsterType)));
		CorpseMonsterType[tile.x][tile.y] = 0;
		return false;
	}

	// Only one companion at a time: the elemental and the golem are removed as well.
	Ed3eClearOtherMinions();
	RemoveRevivedMonster();

	const std::expected<size_t, std::string> typeIndex = AddMonsterType(monsterType, PLACE_SPECIAL);
	if (!typeIndex.has_value())
		return false;
	// Monster graphics are loaded once per level, for the types the level was generated with.
	// A type added at runtime has none yet, so it has to be loaded here or the animation data
	// would be empty (which crashed the game when the creature was drawn).
	CMonster &levelType = LevelMonsterTypes[*typeIndex];
	if (levelType.animData == nullptr) {
		const std::expected<void, std::string> gfxResult = InitMonsterGFX(levelType);
		if (!gfxResult.has_value()) {
			LogError("ed3e: cannot load the monster graphics: {}", gfxResult.error());
			return false;
		}
	}

	Monster *monster = AddMonster(tile, Direction::South, *typeIndex, true);
	if (monster == nullptr)
		return false;

	// ed-3e: Monster::toHit() reads golemToHit for every player minion and only the vanilla golem
	// ever set it, so a revived monster rolled against zero and could never hit. The raise is paid
	// for by the Resurrect spell, so that spell level scales the to hit like the golem's.
	monster->golemToHit = static_cast<uint16_t>(5 * (MyPlayer->GetSpellLevel(SpellID::Resurrect) + 8) + 2 * MyPlayer->getCharacterLevel());
	// ed-3e: MonsterAttackMonster() credits a minion's melee kills to Players[goalVar3].
	monster->goalVar3 = static_cast<int8_t>(MyPlayer->getId());

	// The golem flag is what turns a monster into a player minion: it fights other monsters,
	// cannot be targeted by the player or the mercenary, and drops no loot.
	monster->flags |= MFLAG_GOLEM | MFLAG_ED3E_SUMMON;
	RevivedMonsterIndex = static_cast<int>(monster->getId());
	RevivedType = monsterType;
	ReviveOwed = true;
	RevivedHitPoints = monster->maxHitPoints.whole();
	RevivedLevel = MyPlayer->plrlevel;

	// The corpse is used up.
	dCorpse[tile.x][tile.y] = 0;
	CorpseMonsterType[tile.x][tile.y] = 0;
	LogInfo(StrCat("ed3e: revived monster type ", static_cast<int>(monsterType), " at ", tile.x, ",", tile.y));
	return true;
}

/** @brief Puts the revive on a free tile next to the player, like PlaceNearPlayer() does for the mercenary. */
bool PlaceReviveNearPlayer(Monster &monster)
{
	static const Displacement Offsets[] = {
		{ 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 }, { 1, 1 }, { -1, -1 }, { 1, -1 }, { -1, 1 }
	};
	const Point base = MyPlayer->position.tile;
	Point target = base;
	bool found = false;
	for (const Displacement &offset : Offsets) {
		const Point candidate = base + offset;
		if (!InDungeonBounds(candidate))
			continue;
		if (dMonster[candidate.x][candidate.y] != 0 || dPlayer[candidate.x][candidate.y] != 0)
			continue;
		if (TileHasAny(candidate, TileProperties::Solid))
			continue;
		target = candidate;
		found = true;
		break;
	}
	if (!found)
		return false;

	M_ClearSquares(monster);
	monster.position.tile = target;
	monster.position.old = target;
	monster.position.future = target;
	monster.position.last = target;
	monster.position.temp = target;
	monster.occupyTile(target, false);
	monster.mode = MonsterMode::Stand;
	monster.changeAnimationData(MonsterGraphic::Stand, monster.direction);
	return true;
}

void Ed3eCheckReviveLevel()
{
	if (!ReviveOwed || MyPlayer == nullptr || MyPlayer->plrlevel == RevivedLevel)
		return;
	// The player left the level the revive lives on. Levels stay in memory when they are
	// revisited, so the engine would keep the creature alive there: remove it for good.
	RemoveRevivedMonster();
	ReviveOwed = false;
	RevivedHitPoints = 0;
	RevivedLevel = -1;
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

	// Same numbers the mercenary uses: walk while close enough, teleport once it is lost.
	constexpr int FollowDistance = 3;
	constexpr int TeleportDistance = 12;
	const int distanceToPlayer = monster->position.tile.WalkingDistance(MyPlayer->position.tile);
	if (distanceToPlayer <= FollowDistance)
		return; // close enough: its own AI roams and picks fights
	if (distanceToPlayer > TeleportDistance) {
		// The player teleported, took a portal or changed level: reappear next to the player.
		PlaceReviveNearPlayer(*monster);
		return;
	}

	// Player speed: monsters advance their animation every few ticks, the revive one frame per tick.
	if (monster->isWalking() || IsAnyOf(monster->mode, MonsterMode::MeleeAttack, MonsterMode::SpecialMeleeAttack,
	                              MonsterMode::RangedAttack, MonsterMode::SpecialRangedAttack)) {
		monster->animInfo.tickCounterOfCurrentFrame = 0;
	}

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

void Ed3eForgetRevive()
{
	RemoveRevivedMonster();
	ReviveOwed = false;
	RevivedHitPoints = 0;
	RevivedLevel = -1;
}

void Ed3eOnLevelChanged()
{
	// The revive belongs to the level it was raised on: leaving the level ends it.
	RemoveRevivedMonster(true);
	RevivedMonsterIndex = -1;
	ReviveOwed = false;
	RevivedHitPoints = 0;
	RevivedLevel = -1;
}

void Ed3eOnReviveDied()
{
	ReviveOwed = false;
	RevivedMonsterIndex = -1;
}

void Ed3eUpdateReviveHealth()
{
	if (const Monster *monster = Ed3eGetRevivedMonster(); monster != nullptr)
		RevivedHitPoints = monster->hitPoints.whole();
}

void Ed3eDrawRevivePortrait(const Surface &out)
{
	// ed-3e: the portrait belongs to the game view. Menus, dialogs and the full screen quest
	// text must not have it on top of them.
	if (gmenu_is_active() || qtextflag)
		return;

	const Monster *monster = Ed3eGetRevivedMonster();
	if (monster == nullptr)
		return;

	Ed3eUpdateReviveHealth();

	const Point position = RevivePortraitPosition();
	const int maxHitPoints = std::max(1, monster->maxHitPoints.whole());
	const int hitPoints = std::max(0, monster->hitPoints.whole());
	const int barWidth = std::max(0, std::min(PortraitSize, (hitPoints * PortraitSize + maxHitPoints / 2) / maxHitPoints));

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

	// The health bar goes on top of the picture: the picture is the monster's own frame, which is
	// much taller than the box and reaches up over the bar, so drawing it last hid the bar.
	FillRect(out, position.x, position.y, PortraitSize, HealthBarHeight, PAL8_BLUE + 3);
	if (barWidth > 0)
		FillRect(out, position.x, position.y, barWidth, HealthBarHeight, PAL8_RED + 4);
}

} // namespace devilution
