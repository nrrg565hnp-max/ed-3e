/**
 * @file elemental.cpp
 *
 * ed-3e elemental summon, see elemental.hpp.
 */
#include "ed3e/elemental.hpp"

#include <algorithm>
#include <cmath>
#include <vector>

#include "engine/displacement.hpp"
#include "engine/palette.h"
#include "engine/render/clx_render.hpp"
#include "engine/render/primitive_render.hpp"
#include "ed3e/revive.hpp"
#include "gmenu.h"
#include "minitext.h"
#include "spells.h"
#include "levels/dun_tile_data.hpp"
#include "levels/gendung.h"
#include "levels/tile_properties.hpp"
#include "missiles.h"
#include "monster.h"
#include "player.h"
#include "tables/monstdat.h"
#include "utils/log.hpp"

namespace devilution {
namespace {

/** @brief The monster type the elemental is built from (the unused Hellfire fireman graphics). */
constexpr _monster_id ElementalMonsterType = MT_INCIN;

/** @brief The monster type the blood knight companion is built from. */
constexpr _monster_id BloodKnightMonsterType = MT_RBLACK;

/** @brief Which of the two companions the tracked slot currently holds. */
enum class SummonKind {
	Elemental,
	BloodKnight,
};

SummonKind SummonedKind = SummonKind::Elemental;

/** @brief The monster type the tracked companion was built from. */
_monster_id SummonedMonsterType()
{
	return SummonedKind == SummonKind::BloodKnight ? BloodKnightMonsterType : ElementalMonsterType;
}

/** @brief True when the monster is one of the summons this module can create. */
bool IsSummonType(_monster_id type)
{
	return type == ElementalMonsterType || type == BloodKnightMonsterType;
}

/** Index of the elemental in the Monsters array, -1 when there is none. */
int ElementalIndex = -1;

/** Slot of the player that owns the elemental. */
int ElementalOwner = -1;

/** Level the elemental lives on, -1 when it does not exist. */
int ElementalLevel = -1;

/**
 * @brief Set when the monster type could not be prepared.
 *
 * A failed AddMonster looks like a missing asset (the fireman shipped without its own sound
 * files once). The level keeps a half initialised monster type behind in that case, so retrying
 * would use it and crash: the spell stays unavailable until the game is restarted.
 */
bool ElementalUnavailable = false;

/**
 * @brief Recolours the golem sprites into glowing fire colours.
 *
 * The elemental borrows the golem graphics (a red hot golem, like the Diablo II fire golem).
 * The translation table is built from the palette that is loaded right now: every grey stone
 * entry is replaced by the fire entry with the closest brightness. It is applied once per
 * loaded graphic set.
 */
void TintElementalGraphics(CMonster &monsterType)
{
	// ed-3e: disabled while the summon crash is being tracked down.
	return;
	static const void *TintedAnimData = nullptr;
	if (TintedAnimData == monsterType.animData.get())
		return;

	std::array<uint8_t, 256> trans {};
	for (int i = 0; i < 256; i++)
		trans[i] = static_cast<uint8_t>(i);

	// Bright orange/red entries of the first 128 colours (the spr drawn with the level palette).
	struct Candidate {
		int index;
		int luminance;
	};
	std::vector<Candidate> fire;
	for (int i = 1; i < 128; i++) {
		const SDL_Color &color = logical_palette[i];
		const int r = color.r;
		const int g = color.g;
		const int b = color.b;
		if (r < 90 || r < g + 40 || g < b) {
			continue; // not a hot colour
		}
		fire.push_back({ i, (r * 3 + g * 4 + b) / 8 });
	}
	if (fire.empty()) {
		TintedAnimData = monsterType.animData.get();
		return;
	}
	std::sort(fire.begin(), fire.end(), [](const Candidate &a, const Candidate &b) { return a.luminance < b.luminance; });

	for (int i = 1; i < 128; i++) {
		const SDL_Color &color = logical_palette[i];
		const int r = color.r;
		const int g = color.g;
		const int b = color.b;
		const int luminance = (r * 3 + g * 4 + b) / 8;
		const bool isGrey = std::abs(r - g) < 26 && std::abs(g - b) < 26 && std::abs(r - b) < 26;
		if (!isGrey || luminance < 14) {
			continue; // colour detail and the black outline stay as they are
		}
		// Closest fire entry by brightness.
		size_t best = 0;
		int bestDelta = std::abs(fire[0].luminance - luminance);
		for (size_t c = 1; c < fire.size(); c++) {
			const int delta = std::abs(fire[c].luminance - luminance);
			if (delta < bestDelta) {
				bestDelta = delta;
				best = c;
			}
		}
		trans[static_cast<size_t>(i)] = static_cast<uint8_t>(fire[best].index);
	}

	for (size_t i = 0; i < std::size(monsterType.anims); i++) {
		if (!monsterType.data().hasAnim(i))
			continue;
		AnimStruct &anim = monsterType.anims[i];
		if (!anim.sprites.has_value())
			continue;
		if (anim.sprites->isSheet()) {
			ClxApplyTrans(ClxSpriteSheet { anim.sprites->sheet() }, trans.data());
		} else {
			ClxApplyTrans(ClxSpriteList { anim.sprites->list() }, trans.data());
		}
	}
	TintedAnimData = monsterType.animData.get();
}

/** @brief Spell scaling used by the missile code (12.5% per spell level). */
int ScaleSpellPower(int base, int spellLevel)
{
	for (int i = 0; i < spellLevel; i++)
		base += base / 8;
	return base;
}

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

/**
 * @brief Retires a minion the way the game retires a golem.
 *
 * Marking it invalid is not enough: DeleteMonsterList keeps the reserved golem slots alive by
 * moving them to the holding cell and clearing the invalid flag, so a "removed" minion stayed
 * alive there with its own AI and kept firing (an invisible attacker). A real death goes through
 * the engine's own clean up, and the golem AI keeps the recycled slot inert afterwards.
 */
void RetireMinion(Monster &monster)
{
	if (monster.isInvalid || monster.hitPoints <= 0)
		return;
	LogInfo("ed3e: retiring elemental at index {} position {}:{}",
	    monster.getId(), monster.position.tile.x, monster.position.tile.y);
	monster.ai = MonsterAIID::Golem;
	monster.flags |= MFLAG_GOLEM;
	StartMonsterDeath(monster, *MyPlayer, false);
}

/** @brief Removes the current elemental immediately (level teardown, nothing is rendered after). */
void RemoveElementalHard()
{
	Monster *monster = Ed3eGetElemental();
	ElementalIndex = -1;
	if (monster == nullptr)
		return;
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

/** @brief Removes the current elemental without leaving a corpse behind. */
void RemoveElemental(bool immediate = false)
{
	Monster *monster = Ed3eGetElemental();
	if (monster == nullptr) {
		ElementalIndex = -1;
		return;
	}
	if (immediate) {
		RemoveElementalHard();
		return;
	}
	RetireMinion(*monster);
	ElementalIndex = -1;
}

} // namespace

void Ed3eClearOtherMinions()
{
	// One companion at a time: every other player minion (revive, golem) is removed first.
	for (size_t i = 0; i < ActiveMonsterCount; i++) {
		Monster &monster = Monsters[ActiveMonsters[i]];
		if (monster.isInvalid || !monster.isPlayerMinion())
			continue;
		RetireMinion(monster);
	}
	ElementalIndex = -1;
	ElementalLevel = -1;
	Ed3eForgetRevive();
}

namespace {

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

bool Ed3eIsTrackedElemental(const Monster &monster)
{
	return ElementalIndex >= 0 && monster.getId() == static_cast<uint16_t>(ElementalIndex);
}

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
	ElementalUnavailable = false;
}

namespace {

bool SummonCompanion(SummonKind kind, const Player &caster, Point target)
{
	// The town has no monster type table and no monster graphics, so nothing can be raised there.
	if (leveltype == DTYPE_TOWN)
		return false;

	if (ElementalUnavailable)
		return false;

	LogInfo("ed3e: elemental summon start");
	// The creature appears where the player aimed; when that tile is taken it looks outward from
	// there and only falls back to the caster when nothing around the target is free.
	Point spawn;
	if (SummonTileIsFree(target)) {
		spawn = target;
	} else if (!FindSummonTile(target, spawn) && !FindSummonTile(caster.position.tile, spawn)) {
		return false;
	}

	// Only one companion at a time: the revive, the golem and an older elemental all go.
	Ed3eClearOtherMinions();
	RemoveElemental();

	if (LevelMonsterTypeCount >= MaxLvlMTypes)
		return false;
	LogInfo("ed3e: elemental adding monster type");
	const _monster_id monsterType = kind == SummonKind::BloodKnight ? BloodKnightMonsterType : ElementalMonsterType;
	const std::expected<size_t, std::string> typeIndex = AddMonsterType(monsterType, PLACE_SPECIAL);
	if (!typeIndex.has_value()) {
		LogError("ed3e: cannot summon the elemental: {}", typeIndex.error());
		return false;
	}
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
	LogInfo("ed3e: elemental used type index {}", *typeIndex);
	if (kind == SummonKind::Elemental) {
		TintElementalGraphics(levelType);
	}

	LogInfo("ed3e: elemental spawning the monster");
	Monster *monster = AddMonster(spawn, Direction::South, *typeIndex, true);
	LogInfo("ed3e: elemental spawned");
	if (monster == nullptr) {
		ElementalUnavailable = true;
		LogError("ed3e: the elemental monster type cannot be prepared, summoning is disabled");
		return false;
	}

	// The golem flag turns it into a player minion: monsters attack it, the player and the
	// mercenary leave it alone, and it picks monsters as its own enemies.
	monster->flags |= MFLAG_GOLEM | MFLAG_ED3E_SUMMON;
	// The magma demon sprite set is complete (stand, walk, attack, hit, death), so the animation
	// AddMonster installed stays valid; it starts out in the stand animation.
	// Its fireball is cast as the elemental spell level the summoner has. Monster missile damage
	// is read as plain hit points (ProcessFireball passes it unshifted), so the fields below hold
	// the hit itself, not a fixed point value.
	LogInfo("ed3e: elemental ready");
	// ed-3e: MonsterAttackMonster() credits a minion's melee kills to Players[attacker.goalVar3]
	// and InitMonster() leaves that at 0, which is only the owner by coincidence in single player.
	monster->goalVar3 = static_cast<int8_t>(caster.getId());
	SummonKind previousKind = SummonedKind;
	SummonedKind = kind;
	if (kind == SummonKind::BloodKnight) {
		// ed-3e: the engine halves the hit points of every monster it spawns in single player
		// (see InitMonster) and has no difficulty scaling of its own, so the blood knight gets
		// its hit points for the current difficulty here. It is a tank: one point of melee damage
		// and its own resistances.
		int knightHitPoints = 200;
		if (sgGameInitInfo.nDifficulty == DIFF_NIGHTMARE)
			knightHitPoints = 350;
		else if (sgGameInitInfo.nDifficulty == DIFF_HELL)
			knightHitPoints = 500;
		monster->maxHitPoints = Fixed26_6::fromInt(knightHitPoints);
		monster->hitPoints = monster->maxHitPoints;
		// ed-3e: Monster::toHit() returns golemToHit for every player minion and only InitGolem()
		// ever filled it in, so the knight rolled against 0 and every blow was dropped by
		// MonsterAttackMonster(). The golem spell is what pays for this companion.
		monster->golemToHit = static_cast<uint16_t>(5 * (caster.GetSpellLevel(SpellID::Golem) + 8) + 2 * caster.getCharacterLevel());
		// ed-3e: these fields hold hit points, not fixed point - MonsterAttackMonster() does
		// RandomIntBetween(mind, maxd) << 6 - so 64 meant sixty four points per blow.
		monster->minDamage = 1;
		monster->maxDamage = 1;
		LogInfo("ed3e: blood knight summoned with {} hit points (difficulty {})",
		    knightHitPoints, static_cast<int>(sgGameInitInfo.nDifficulty));
	} else {
		int elementalHitPoints = 140;
		if (sgGameInitInfo.nDifficulty == DIFF_NIGHTMARE)
			elementalHitPoints = 280;
		else if (sgGameInitInfo.nDifficulty == DIFF_HELL)
			elementalHitPoints = 420;
		monster->maxHitPoints = Fixed26_6::fromInt(elementalHitPoints);
		monster->hitPoints = monster->maxHitPoints;

		const int spellLevel = std::max(1, caster.GetSpellLevel(SpellID::Elemental));
		const int fireballBase = (2 * caster.getCharacterLevel()) + 22;
		const int fireballDamage = std::max(1, ScaleSpellPower(fireballBase, spellLevel));
		// ed-3e: same invariant as the blood knight - a player minion must never roll against the
		// golemToHit zero the engine leaves behind.
		monster->golemToHit = static_cast<uint16_t>(5 * (spellLevel + 8) + 2 * caster.getCharacterLevel());
		// ed-3e: the fields are uint8_t and the fireball reads them as hit points, so the value is
		// stored as is and only capped to what the field can hold (the *64 version wrapped modulo
		// 256: 42 * 64 became 128, 52 * 64 became 0).
		monster->minDamage = static_cast<uint8_t>(std::min(fireballDamage, 255));
		monster->maxDamage = static_cast<uint8_t>(std::min(fireballDamage, 255));
	}
	(void)previousKind;
	ElementalIndex = static_cast<int>(monster->getId());
	ElementalOwner = static_cast<int>(caster.getId());
	ElementalLevel = caster.plrlevel;
	LogDebug("ed3e: elemental summoned at {}:{} (owner {})", spawn.x, spawn.y, ElementalOwner);
	return true;
}

} // namespace

bool Ed3eSummonElemental(const Player &caster, Point target)
{
	return SummonCompanion(SummonKind::Elemental, caster, target);
}

bool Ed3eSummonBloodKnight(const Player &caster, Point target)
{
	return SummonCompanion(SummonKind::BloodKnight, caster, target);
}

void Ed3eElementalOnLevelChanged()
{
	RemoveElemental(true);
	ElementalIndex = -1;
	ElementalOwner = -1;
	ElementalLevel = -1;
	LogInfo("ed3e: elemental removed with the level");
}

void Ed3eOnElementalDied()
{
	ElementalIndex = -1;
	ElementalLevel = -1;
}

void Ed3eCheckElementalLevel()
{
	// A level change can revive the reserved monster slots, and such an orphan keeps its own AI
	// and shoots from an empty tile. Only an instance this module raised may be reaped: MT_RBLACK
	// and MT_INCIN are ordinary monster types as well (blood knights spawn on levels 13, 14 and
	// 16), so keying on the type alone killed the level's own monsters on the first game tick and
	// paid out their experience and loot.
	for (size_t i = 0; i < ActiveMonsterCount; i++) {
		Monster &orphan = Monsters[ActiveMonsters[i]];
		if (orphan.isInvalid || orphan.hitPoints <= 0)
			continue;
		if (!IsSummonType(orphan.type().type) || (orphan.flags & MFLAG_ED3E_SUMMON) == 0)
			continue;
		if (Ed3eGetElemental() == &orphan || Ed3eGetRevivedMonster() == &orphan)
			continue;
		LogInfo("ed3e: reaping orphaned elemental at {}:{}", orphan.position.tile.x, orphan.position.tile.y);
		orphan.ai = MonsterAIID::Golem;
		StartMonsterDeath(orphan, *MyPlayer, false);
	}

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
	static bool logged = false;
	if (!logged) {
		LogInfo("ed3e: elemental first tick");
		logged = true;
	}

	Monster *monster = Ed3eGetElemental();
	if (monster == nullptr)
		return;
	const Player *owner = ElementalOwnerPlayer();
	if (owner == nullptr || !owner->isOnActiveLevel())
		return;

	// A hidden minion would be invisible while still acting, which reads as an empty tile that
	// keeps casting fireballs.
	monster->flags &= ~MFLAG_HIDDEN;

	// Same numbers the mercenary uses: walk while close enough, reappear once it is lost.
	constexpr int FollowDistance = 4;
	constexpr int TeleportDistance = 12;
	const int distanceToOwner = monster->position.tile.WalkingDistance(owner->position.tile);

	if (distanceToOwner > TeleportDistance) {
		// Far away: come back regardless of what it is doing, otherwise a minion that keeps
		// fighting stays behind and shoots from outside the view.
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
			monster->changeAnimationData(MonsterGraphic::Walk, monster->direction);
		}
		return;
	}

	if (distanceToOwner <= FollowDistance)
		return;

	// Never interrupt a fight, a hit reaction or a death while it is close by.
	if (IsAnyOf(monster->mode, MonsterMode::Death, MonsterMode::MeleeAttack, MonsterMode::SpecialMeleeAttack,
	        MonsterMode::RangedAttack, MonsterMode::SpecialRangedAttack, MonsterMode::HitRecovery,
	        MonsterMode::Charge, MonsterMode::Petrified, MonsterMode::FadeIn, MonsterMode::FadeOut)
	    || monster->isWalking())
		return;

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

void Ed3eDrawElementalPortrait(const Surface &out)
{
	// Same rules as the revive portrait: part of the game view only.
	if (gmenu_is_active() || qtextflag)
		return;

	const Monster *monster = Ed3eGetElemental();
	if (monster == nullptr)
		return;

	constexpr int PortraitSize = 32;
	constexpr int HealthBarHeight = 4;
	// The revive portrait sits at the same spot, and only one companion exists at a time.
	// Same position as the revive portrait: low enough that the picture (the monster's own stand
	// frame, which is much taller than the box) stays clear of the mercenary portrait above it.
	constexpr int CompanionPortraitTop = 168;
	const Point position { 8, CompanionPortraitTop };

	const int maxHitPoints = std::max(1, monster->maxHitPoints.whole());
	const int hitPoints = std::max(0, monster->hitPoints.whole());
	const int barWidth = std::max(0, std::min(PortraitSize, (hitPoints * PortraitSize + maxHitPoints / 2) / maxHitPoints));

	const Point picturePosition { position.x, position.y + HealthBarHeight };
	FillRect(out, picturePosition.x, picturePosition.y, PortraitSize, PortraitSize, 0);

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
	// The health bar goes on top of the picture, which is the monster's own frame and reaches up
	// over the bar (same as the revive portrait).
	FillRect(out, position.x, position.y, PortraitSize, HealthBarHeight, PAL8_BLUE + 3);
	if (barWidth > 0)
		FillRect(out, position.x, position.y, barWidth, HealthBarHeight, PAL8_RED + 4);
}

} // namespace devilution
