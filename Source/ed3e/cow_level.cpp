/**
 * @file cow_level.cpp
 *
 * ed-3e: the secret cow level entry counter, see cow_level.hpp.
 */
#include "ed3e/cow_level.hpp"

#include <string_view>

#include "diablo.h"
#include "ed3e/progress.hpp"
#include "interfac.h"
#include "levels/gendung.h"
#include "monster.h"
#include "player.h"
#include "missiles.h"
#include "tables/monstdat.h"
#include "utils/log.hpp"

namespace devilution {

int Ed3eCowClicks;
bool Ed3eCowPortalOpened;

namespace {
/**
 * @brief True while the self-check drives the counter.
 *
 * The test build runs the counter rules on every town entry; without this flag the final moo
 * would open a real portal at the player and swallow the thirteen clicks of the actual game.
 */
bool CowSelfCheckRunning = false;
} // namespace

bool Ed3eCowPortalPending()
{
	if (Ed3eCowPortalOpened)
		return false;
	return Ed3eProgress[Ed3eActiveDifficulty].completed != 0;
}

void Ed3eResetCowPortal()
{
	Ed3eCowClicks = 0;
	Ed3eCowPortalOpened = false;
}

bool Ed3eCowMooed(Player &player)
{
	if (!Ed3eCowPortalPending()) {
		LogInfo("ed3e: cow moo ignored (difficulty {}, diablo killed {}, portal open {})",
		    static_cast<int>(Ed3eActiveDifficulty), Ed3eProgress[Ed3eActiveDifficulty].completed != 0, Ed3eCowPortalOpened);
		return false;
	}
	Ed3eCowClicks++;
	LogInfo("ed3e: cow moo {}/{}", Ed3eCowClicks, Ed3eCowPortalClicksNeeded);
	if (Ed3eCowClicks < Ed3eCowPortalClicksNeeded)
		return false;

	Ed3eCowPortalOpened = true;
	Ed3eCowClicks = 0;
	// The hero line is the signal that the portal is there.
	if (!CowSelfCheckRunning)
		player.SaySpecific(HeroSpeech::YepThatsACowAlright);
	LogInfo("ed3e: the cow portal opens ({} moos)", Ed3eCowPortalClicksNeeded);
	if (!CowSelfCheckRunning)
		Ed3eOpenCowPortal();
	return true;
}

namespace {

/** @brief Fixed cow positions on the level (world tiles). */
constexpr Point CowPositions[] = {
	{ 30, 30 }, { 40, 30 }, { 50, 30 }, { 30, 40 }, { 50, 40 },
	{ 30, 50 }, { 40, 50 }, { 50, 50 }, { 36, 36 }, { 44, 44 },
};

} // namespace

namespace {

/** @brief Level tile the way back stands on, and whether the player stepped off it once. */
Point CowExitPosition;
bool CowExitArmed;
/** @brief False until the portal missile has actually been placed in the level. */
bool CowExitSpawned;

} // namespace

void Ed3eCowLevelLoaded()
{
	// The player is placed at the level spawn a moment later, so use the spawn itself: the
	// portal has to stand where the hero arrives, not where the previous level left them.
	CowExitPosition = ViewPosition;
	CowExitArmed = false;
	CowExitSpawned = false;
	LogInfo("ed-3e: cow level loaded, exit at {}, {}", CowExitPosition.x, CowExitPosition.y);
}

void Ed3eCowExitTick()
{
	if (!setlevel || setlvlnum != SL_COW)
		return;
	if (!CowExitSpawned) {
		// The level creation clears the missile list, so the portal can only be placed once the
		// level is running.
		AddMissile(CowExitPosition, CowExitPosition, Direction::South, MissileID::RedPortal, TARGET_MONSTERS, *MyPlayer, 0, 0);
		CowExitSpawned = true;
		LogInfo("ed-3e: cow exit portal placed at {}, {}", CowExitPosition.x, CowExitPosition.y);
		return;
	}
	const int deltaX = std::abs(MyPlayer->position.tile.x - CowExitPosition.x);
	const int deltaY = std::abs(MyPlayer->position.tile.y - CowExitPosition.y);
	const int distance = std::max(deltaX, deltaY);
	// Only arm once the hero is well clear of the portal, otherwise standing on the landing tile
	// would send them straight back to town.
	if (distance > 1) {
		CowExitArmed = true;
		return;
	}
	if (distance != 0 || !CowExitArmed)
		return;
	LogInfo("ed-3e: leaving the cow level");
	StartNewLvl(*MyPlayer, WM_DIABRTNLVL, SL_NONE);
}

void Ed3eLeaveCowLevel()
{
	if (!setlevel || setlvlnum != SL_COW)
		return;
	LogInfo("ed-3e: leaving the cow level");
	StartNewLvl(*MyPlayer, WM_DIABRTNLVL, SL_NONE);
}

void Ed3eSpawnCows()
{
	// The cow monster is a data-only monster (its id is not part of the compiled enum), so look it
	// up by its sprite path.
	_monster_id cowType {};
	bool found = false;
	for (size_t i = 0; i < MonstersData.size(); i++) {
		const MonsterData &data = MonstersData[i];
		const char *path = data.spritePath();
		const bool isCowPath = path != nullptr && path[0] == 'c' && path[1] == 'o' && path[2] == 'w';
		if (data.name == "Hell Bovine" || isCowPath) {
			cowType = static_cast<_monster_id>(i);
			found = true;
			break;
		}
	}
	if (!found) {
		LogError("ed-3e: no cow monster in the monster table ({} entries)", MonstersData.size());
		for (size_t i = 0; i < MonstersData.size(); i++) {
			const std::string_view path = MonstersData[i].spritePath();
			if (path.find("cow") != std::string_view::npos)
				LogError("ed-3e:   candidate {}: '{}'", i, path);
		}
		return;
	}
	const std::expected<size_t, std::string> typeIndex = AddMonsterType(cowType, PLACE_SPECIAL);
	if (!typeIndex.has_value()) {
		LogError("ed-3e: cannot register the cow monster: {}", typeIndex.error());
		return;
	}
	CMonster &levelType = LevelMonsterTypes[*typeIndex];
	if (levelType.animData == nullptr) {
		const std::expected<void, std::string> gfxResult = InitMonsterGFX(levelType);
		if (!gfxResult.has_value()) {
			LogError("ed-3e: cannot load the cow graphics: {}", gfxResult.error());
			return;
		}
	}
	int spawned = 0;
	for (const Point &position : CowPositions) {
		if (AddMonster(position, Direction::South, *typeIndex, true) != nullptr)
			spawned++;
	}
	LogInfo("ed-3e: cow level spawned {} cows", spawned);
}

namespace {

/** @brief Town tile the portal is opened on. */
Point CowPortalPosition;
/** @brief Set once the player stepped off the portal, so walking back on enters it. */
bool CowPortalArmed;

} // namespace

void Ed3eOpenCowPortal()
{
	CowPortalPosition = MyPlayer->position.tile;
	CowPortalArmed = false;
	AddMissile(CowPortalPosition, CowPortalPosition, Direction::South, MissileID::RedPortal, TARGET_MONSTERS, *MyPlayer, 0, 0);
	LogInfo("ed-3e: cow portal opened at {}, {}", CowPortalPosition.x, CowPortalPosition.y);
}

bool Ed3eIsCowPortalPosition(Point position)
{
	return Ed3eCowPortalOpened && position == CowPortalPosition;
}

void Ed3eCowPortalTick()
{
	if (!Ed3eCowPortalOpened || setlevel)
		return;
	if (leveltype != DTYPE_TOWN)
		return;
	if (MyPlayer->position.tile != CowPortalPosition) {
		CowPortalArmed = true;
		return;
	}
	if (!CowPortalArmed)
		return;
	Ed3eCowPortalOpened = false;
	Ed3eEnterCowLevel();
}

void Ed3eEnterCowLevel()
{
	if (setlevel)
		return;
	setlvltype = DTYPE_TOWN;
	StartNewLvl(*MyPlayer, WM_DIABSETLVL, SL_COW);
	LogInfo("ed-3e: entering the cow level");
}

bool Ed3eCowSelfCheck()
{
	CowSelfCheckRunning = true;
	const uint8_t previousDifficulty = Ed3eActiveDifficulty;
	const uint8_t previousCompleted = Ed3eProgress[Ed3eActiveDifficulty].completed;
	Ed3eActiveDifficulty = 0;
	Ed3eResetCowPortal();

	bool ok = true;

	// Before Diablo is dead a moo never counts.
	Ed3eProgress[0].completed = 0;
	// Use the real player: a local Player is large and only partly initialised, and speech
	// triggered on it crashed the game.
	Player &dummy = *MyPlayer;
	ok = ok && !Ed3eCowMooed(dummy) && Ed3eCowClicks == 0;

	// After the kill every moo counts once.
	Ed3eProgress[0].completed = 1;
	for (int i = 1; i < Ed3eCowPortalClicksNeeded; i++) {
		ok = ok && !Ed3eCowMooed(dummy) && Ed3eCowClicks == i;
	}
	// The last moo opens the portal.
	ok = ok && Ed3eCowMooed(dummy) && Ed3eCowPortalOpened;

	// Once open, more moos do nothing.
	ok = ok && !Ed3eCowMooed(dummy) && Ed3eCowPortalOpened && !Ed3eCowPortalPending();

	Ed3eResetCowPortal();
	CowSelfCheckRunning = false;
	Ed3eProgress[0].completed = previousCompleted;
	Ed3eActiveDifficulty = previousDifficulty;
	return ok;
}

} // namespace devilution
