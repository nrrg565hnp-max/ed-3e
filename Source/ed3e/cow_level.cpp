/**
 * @file cow_level.cpp
 *
 * ed-3e: the secret cow level, see cow_level.hpp.
 */
#include "ed3e/cow_level.hpp"

#include <algorithm>
#include <cstring>
#include <cstdlib>
#include <string_view>

#include "dead.h"
#include "diablo.h"
#include "ed3e/d2_art.hpp"
#include "ed3e/expansion.hpp"
#include "ed3e/progress.hpp"
#include "interfac.h"
#include "levels/gendung.h"
#include "levels/tile_properties.hpp"
#include "loadsave.h"
#include "missiles.h"
#include "monster.h"
#include "player.h"
#include "portal.h"
#include "stores.h"
#include "tables/monstdat.h"
#include "utils/log.hpp"

namespace devilution {

bool Ed3eCowPortalOpened;

namespace {
/** @brief True while the self-check drives the rule, so it never opens a real portal. */
bool CowSelfCheckRunning = false;
/** @brief False until the cows of this visit have been spawned. */
bool CowSpawned;
/** @brief True once the cows of this game have been placed at least once. */
bool CowHerdSpawned;

/** @brief Level tile the way back stands on, and whether the player stepped off it once. */
Point CowExitPosition;
bool CowExitArmed;
/** @brief True once the loaded cow frames have been checked (they are loaded once per game). */
bool CowFramesChecked;

/** @brief Town tile the portal is opened on. */
Point CowPortalPosition;
/** @brief Town tile the player left from, so returning puts them back there. */
Point CowReturnPosition;
/** @brief True while a cow level return is pending. */
bool CowReturnPending;
/** @brief Set once the player stepped off the portal, so walking back on enters it. */
bool CowPortalArmed;

/** @brief One cow that was still alive when the level was left. */
struct CowSurvivor {
	Point position;
	int hitPoints;
};

/** @brief Cows that survived the last visit, re-placed when the level is entered again. */
std::vector<CowSurvivor> CowSurvivors;

} // namespace

bool Ed3eInCowLevel()
{
	return setlevel && setlvlnum == SL_COW;
}

bool Ed3eCowLevelAvailable()
{
	// The cow artwork is converted at runtime from the player's Diablo II archives, and the level
	// itself is expansion content: a classic (non-expansion) hero cannot open it.
	return Ed3eD2ItemArtAvailable() && Ed3eHeroIsExpansion();
}

bool Ed3eCowPortalPending()
{
	if (Ed3eCowPortalOpened)
		return false;
	return Ed3eProgress[Ed3eActiveDifficulty].completed != 0;
}

void Ed3eResetCowPortal()
{
	Ed3eCowPortalOpened = false;
	// A new game starts: the herd of this game has not been placed yet.
	CowHerdSpawned = false;
	CowSpawned = false;
	CowSurvivors.clear();
	// The town-side portal and the pending return belong to the previous game as well.
	CowPortalPosition = { 0, 0 };
	CowPortalArmed = false;
	CowReturnPending = false;
	CowExitArmed = false;
}

void Ed3eCowCainTalked(Player &player)
{
	if (!Ed3eCowLevelAvailable())
		return;
	if (!Ed3eCowPortalPending())
		return;
	Ed3eCowPortalOpened = true;
	LogInfo("ed3e: CainTalked (self check {})", CowSelfCheckRunning);
	if (CowSelfCheckRunning)
		return;
	player.SaySpecific(HeroSpeech::YepThatsACowAlright);
	LogInfo("ed3e: Cain opens the cow portal");
	Ed3eOpenCowPortal();
}

void Ed3eRegisterCowLevelDialogOption()
{
	static bool registered = false;
	if (registered)
		return;
	registered = true;
	RegisterTownerDialogOption(
	    "cain",
	    []() -> std::string {
		    if (!Ed3eCowLevelAvailable() || !Ed3eCowPortalPending())
			    return {};
		    return "请他打开通往奶牛关的传送门";
	    },
	    []() {
		    if (MyPlayer != nullptr)
			    Ed3eCowCainTalked(*MyPlayer);
	    });
}

namespace {

/**
 * @brief One herd per entry; every herd is ten cows placed around its centre.
 *
 * The centres are spread over the walkable part of the level, far enough from the entry point
 * that the hero is never dropped into a herd. They were picked from the dumped level data, so
 * they sit in open ground instead of inside a wall.
 */
constexpr Point CowHerdCentres[] = {
	{ 71, 29 }, { 29, 32 }, { 48, 45 }, { 78, 45 }, { 55, 61 },
	{ 25, 47 }, { 36, 61 }, { 73, 64 }, { 64, 15 },
};

/** @brief Cows per herd, the way Diablo II groups its Hell Bovines. */
constexpr int CowsPerHerd = 10;

/** @brief Herds per difficulty: normal, nightmare, hell. */
constexpr int CowHerdsPerDifficulty[] = { 7, 8, 9 };

/**
 * @brief Describes the first thing wrong with a loaded frame, or an empty string when it is sound.
 *
 * The renderer walks a frame's run data until it has drawn `height` lines of `width` pixels; it
 * does not know where the frame's bytes end. A frame whose runs add up to more or fewer pixels than
 * a line makes the blit read past the sprite data and write outside the back buffer, and that is a
 * heap corruption which only blows up much later, in the middle of drawing. So every frame of the
 * cow is decoded once, when its graphics are loaded, and the frame that is wrong is named.
 */
std::string CowFrameProblem(const ClxSprite &sprite)
{
	const unsigned width = sprite.width();
	const unsigned height = sprite.height();
	if (width == 0 || height == 0)
		return "empty frame";
	const uint8_t *src = sprite.pixelData();
	const uint8_t *end = src + sprite.pixelDataSize();
	if (src > end)
		return "frame data starts past its end";
	unsigned pixelsInLine = 0;
	unsigned lines = 0;
	while (src < end) {
		const uint8_t control = *src++;
		unsigned run;
		if (control < 0x80) {
			run = control;
		} else if (control <= 0xBE) {
			run = 0xBF - control;
			if (src >= end)
				return "fill run without a colour byte";
			src++;
		} else {
			run = 256 - control;
			if (static_cast<size_t>(end - src) < run)
				return "pixel run runs past the end of the frame";
			src += run;
		}
		pixelsInLine += run;
		while (pixelsInLine >= width) {
			pixelsInLine -= width;
			lines++;
		}
	}
	if (pixelsInLine != 0)
		return "the last line is not a full width";
	if (lines != height)
		return StrCat("decodes to ", lines, " lines, the header says ", height);
	return {};
}

/**
 * @brief Checks every loaded cow frame and logs what artwork is in use.
 *
 * The report matters as much as the check: the body-only artwork and the artwork with the halberd
 * layer loaded on top of it are both valid, and the only way to tell them apart in a log is the
 * frame height (the halberd makes the attack frames taller).
 *
 * @return false when a frame is broken, in which case the cow must not be spawned.
 */
bool CheckCowFrames(CMonster &levelType, const MonsterData &data)
{
	unsigned frames = 0;
	unsigned low = 0xFFFF;
	unsigned high = 0;
	unsigned canvasWidth = 0;
	for (size_t anim = 0; anim < 6; anim++) {
		if (!data.hasAnim(anim))
			continue;
		for (int direction = 0; direction < 8; direction++) {
			const OptionalClxSpriteList list = levelType.anims[anim].spritesForDirection(static_cast<Direction>(direction));
			if (!list)
				continue;
			for (uint32_t frame = 0; frame < list->numSprites(); frame++) {
				const ClxSprite sprite = (*list)[frame];
				frames++;
				low = std::min(low, static_cast<unsigned>(sprite.height()));
				high = std::max(high, static_cast<unsigned>(sprite.height()));
				canvasWidth = std::max(canvasWidth, static_cast<unsigned>(sprite.width()));
				const std::string problem = CowFrameProblem(sprite);
				if (!problem.empty()) {
					LogError("ed-3e: cow frame is broken: anim {} direction {} frame {} ({}x{}): {}", anim, direction,
					    frame, static_cast<int>(sprite.width()), static_cast<int>(sprite.height()), problem);
					return false;
				}
			}
		}
	}
	// The canvas width is what tells the two artwork sets apart in a log: the body-only set is 128
	// pixels wide, the set with the halberd layer is 256 (the weapon swings would be cut otherwise).
	LogInfo("ed-3e: cow sprites ok: {} frames, canvas {} wide, height {}..{}", frames, canvasWidth, low, high);
	return true;
}

} // namespace

/**
 * @brief Registers the cow monster type for this level and loads its graphics.
 *
 * Diablo 1 keeps visited levels in memory: when the cow level is entered again the engine restores
 * the monsters of the previous visit. Their type slot has to exist by then, or `monster.type()`
 * reads a stale slot and the sprites are garbage - which is what made the cows vanish and the
 * game crash.
 *
 * @return the level monster type index, or nothing when the setup failed.
 */
std::optional<size_t> EnsureCowMonsterType()
{
	_monster_id cowType {};
	bool found = false;
	for (size_t i = 0; i < MonstersData.size(); i++) {
		const char *path = MonstersData[i].spritePath();
		const bool isCowPath = path != nullptr && path[0] == 'c' && path[1] == 'o' && path[2] == 'w';
		if (isCowPath || MonstersData[i].name == "地狱奶牛" || MonstersData[i].name == "Hell Bovine") {
			cowType = static_cast<_monster_id>(i);
			found = true;
			break;
		}
	}
	if (!found) {
		LogError("ed-3e: no cow monster in the monster table ({} entries)", MonstersData.size());
		return std::nullopt;
	}
	const std::expected<size_t, std::string> typeIndex = AddMonsterType(cowType, PLACE_SPECIAL);
	if (!typeIndex.has_value()) {
		LogError("ed-3e: cannot register the cow monster: {}", typeIndex.error());
		return std::nullopt;
	}
	CMonster &levelType = LevelMonsterTypes[*typeIndex];
	const MonsterData &data = MonstersData[cowType];
	constexpr size_t AnimCount = 6;
	for (size_t i = 0; i < AnimCount; i++) {
		AnimStruct &anim = levelType.anims[i];
		anim.frames = data.frames[i];
		if (data.hasAnim(i)) {
			anim.rate = data.rate[i];
			anim.width = data.width;
		}
	}
	if (levelType.animData == nullptr) {
		const std::expected<void, std::string> gfxResult = InitMonsterGFX(levelType);
		if (!gfxResult.has_value()) {
			LogError("ed-3e: cannot load the cow graphics: {}", gfxResult.error());
			return std::nullopt;
		}
	}
	// The frames are only loaded once per game, so they only have to be checked once as well.
	if (!CowFramesChecked) {
		CowFramesChecked = true;
		if (!CheckCowFrames(levelType, data))
			return std::nullopt;
	}
	// The corpse slot is assigned by InitCorpses(), which runs after this registration on a level
	// load. Reloading the graphics here would free the buffer the corpse sprites point into.
	if (levelType.corpseId == 0)
		RegisterMonsterCorpse(levelType);
	return *typeIndex;
}

void Ed3eCowLevelLoaded()
{
	// The player is placed at the level spawn a moment later, so use the spawn itself: the
	// portal has to stand where the hero arrives, not where the previous level left them.
	CowExitPosition = ViewPosition;
	CowExitArmed = false;
	CowSpawned = false;
	// The engine does not clear these grids for set levels, so the previous level's monster, item
	// and corpse ids survive and point at monsters that no longer exist. That crashed the draw and
	// the cursor code, and it blocked the returning survivors from being placed.
	std::memset(dMonster, 0, sizeof(dMonster));
	std::memset(dItem, 0, sizeof(dItem));
	std::memset(dCorpse, 0, sizeof(dCorpse));
	// Register the monster type before the engine restores the monsters of a previous visit.
	EnsureCowMonsterType();
	// The level is daylight (see InitGlobals): mark every tile as lit so the whole herd is
	// visible from the start instead of appearing as the hero walks around.
	for (int x = 0; x < MAXDUNX; x++) {
		for (int y = 0; y < MAXDUNY; y++)
			dFlags[x][y] |= DungeonFlag::Lit;
	}
	LogInfo("ed-3e: cow level loaded, exit at {}, {}, herd already spawned {}",
	    CowExitPosition.x, CowExitPosition.y, CowHerdSpawned ? 1 : 0);
}

void Ed3eCowExitTick()
{
	if (!setlevel || setlvlnum != SL_COW)
		return;
	if (!CowSpawned) {
		CowSpawned = true;
		if (!CowHerdSpawned) {
			// First visit of this game: place the whole herd.
			CowHerdSpawned = true;
			Ed3eSpawnCows();
		} else if (!LevelFileAvailable()) {
			// The level file that would have restored the previous visit is not available (multiplayer
			// or a missing temp file): put the recorded survivors back instead of an empty pasture.
			Ed3eSpawnCowSurvivors();
		}
	}
	const bool exitVisible = std::any_of(Missiles.begin(), Missiles.end(), [](const Missile &missile) {
		return missile._mitype == MissileID::RedPortal && missile.position.tile == CowExitPosition;
	});
	if (!exitVisible) {
		// A RedPortal missile expires after 100 frames. Re-add it so the way back does not vanish
		// while the hero is still looting.
		AddMissile(CowExitPosition, CowExitPosition, Direction::South, MissileID::RedPortal, TARGET_MONSTERS, *MyPlayer, 0, 0);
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
	CowExitArmed = false;
	Ed3eLeaveCowLevel();
}

void Ed3eLeaveCowLevel()
{
	if (!setlevel || setlvlnum != SL_COW)
		return;
	// Remember the cows that are still alive: the level is rebuilt on the next visit, so without
	// this the whole herd would be gone - dead ones must stay dead, the rest have to come back.
	CowSurvivors.clear();
	for (int i = 0; i < ActiveMonsterCount; i++) {
		const Monster &monster = Monsters[ActiveMonsters[i]];
		if (monster.isInvalid || monster.hitPoints <= 0 || monster.type().type >= MonstersData.size())
			continue;
		const char *spritePath = monster.data().spritePath();
		if (spritePath == nullptr || spritePath[0] != 'c' || spritePath[1] != 'o' || spritePath[2] != 'w')
			continue;
		CowSurvivors.push_back({ monster.position.tile, monster.hitPoints.whole() });
	}
	LogInfo("ed-3e: leaving the cow level with {} survivors", CowSurvivors.size());
	CowExitArmed = false;
	StartNewLvl(*MyPlayer, WM_DIABRTNLVL, SL_NONE);
}

namespace {

/**
 * @brief Places up to @p count cows on free walkable tiles around @p centre.
 *
 * The tiles are taken nearest-first, so a herd is a tight group like the Diablo II ones instead
 * of a line of cows.
 *
 * @return how many cows were actually placed.
 */
int PlaceCowHerd(size_t typeIndex, Point centre, int count)
{
	std::vector<std::pair<int, Point>> candidates;
	constexpr int Radius = 7;
	for (int dy = -Radius; dy <= Radius; dy++) {
		for (int dx = -Radius; dx <= Radius; dx++) {
			const Point position = centre + Displacement { dx, dy };
			if (!InDungeonBounds(position))
				continue;
			if (dMonster[position.x][position.y] != 0 || dPlayer[position.x][position.y] != 0)
				continue;
			if (TileHasAny(position, TileProperties::Solid))
				continue;
			// Never drop a cow onto the tile the hero arrives on.
			if (std::abs(position.x - CowExitPosition.x) + std::abs(position.y - CowExitPosition.y) < 6)
				continue;
			candidates.push_back({ dx * dx + dy * dy, position });
		}
	}
	std::sort(candidates.begin(), candidates.end(), [](const auto &left, const auto &right) {
		return left.first < right.first;
	});
	int placed = 0;
	for (const auto &[distance, position] : candidates) {
		if (placed >= count)
			break;
		if (AddMonster(position, Direction::South, typeIndex, true) != nullptr)
			placed++;
	}
	return placed;
}

} // namespace

/** @brief Re-places the cows that were alive when the level was left. */
void Ed3eSpawnCowSurvivors()
{
	if (CowSurvivors.empty()) {
		LogInfo("ed-3e: no cows survived the last visit");
		return;
	}
	_monster_id cowType {};
	bool found = false;
	for (size_t i = 0; i < MonstersData.size(); i++) {
		const char *path = MonstersData[i].spritePath();
		if (path != nullptr && path[0] == 'c' && path[1] == 'o' && path[2] == 'w') {
			cowType = static_cast<_monster_id>(i);
			found = true;
			break;
		}
	}
	if (!found) {
		LogError("ed-3e: no cow monster in the monster table");
		return;
	}
	const std::expected<size_t, std::string> typeIndex = AddMonsterType(cowType, PLACE_SPECIAL);
	if (!typeIndex.has_value())
		return;
	CMonster &levelType = LevelMonsterTypes[*typeIndex];
	// The graphics of the previous level are replaced, so reload them the same way the first
	// visit does.
	const std::expected<void, std::string> gfxResult = InitMonsterGFX(levelType);
	if (!gfxResult.has_value()) {
		LogError("ed-3e: cannot reload the cow graphics: {}", gfxResult.error());
		return;
	}
	int placed = 0;
	for (const CowSurvivor &survivor : CowSurvivors) {
		const Point position = survivor.position;
		if (!InDungeonBounds(position) || dMonster[position.x][position.y] != 0 || dPlayer[position.x][position.y] != 0
		    || TileHasAny(position, TileProperties::Solid)) {
			if (placed == 0 && &survivor == &CowSurvivors.front()) {
				LogInfo("ed-3e: first survivor {}:{} rejected (bounds {}, monster {}, player {}, solid {})",
				    position.x, position.y, InDungeonBounds(position) ? 1 : 0,
				    dMonster[position.x][position.y], dPlayer[position.x][position.y],
				    TileHasAny(position, TileProperties::Solid) ? 1 : 0);
			}
			continue;
		}
		if (Monster *monster = AddMonster(position, Direction::South, *typeIndex, true); monster != nullptr) {
			monster->hitPoints = Fixed26_6::fromInt(survivor.hitPoints);
			monster->maxHitPoints = std::max(monster->maxHitPoints, monster->hitPoints);
			placed++;
		}
	}
	LogInfo("ed-3e: re-placed {} of {} cows that survived the last visit", placed, CowSurvivors.size());
}

void Ed3eSpawnCows()
{
	const std::optional<size_t> typeIndex = EnsureCowMonsterType();
	if (!typeIndex.has_value())
		return;

	const int difficulty = std::clamp(static_cast<int>(Ed3eActiveDifficulty), 0, 2);
	const int herds = std::clamp(CowHerdsPerDifficulty[difficulty], 0, static_cast<int>(std::size(CowHerdCentres)));
	int spawned = 0;
	for (int herd = 0; herd < herds; herd++)
		spawned += PlaceCowHerd(*typeIndex, CowHerdCentres[herd], CowsPerHerd);
	LogInfo("ed-3e: cow level spawned {} cows in {} herds (difficulty {}), type index {}",
	    spawned, herds, difficulty, *typeIndex);
}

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

bool Ed3eIsCowExitPosition(Point position)
{
	return setlevel && setlvlnum == SL_COW && position == CowExitPosition;
}

bool Ed3eCowReturnPosition(Point &position)
{
	if (!CowReturnPending)
		return false;
	position = CowReturnPosition;
	return true;
}

void Ed3eClearCowReturn()
{
	// The town load that follows the cow level has used the position (or used a town portal
	// instead); keeping it pending would make the next normal return to town land on the old
	// cow portal spot.
	CowReturnPending = false;
}

void Ed3eCowPortalTick()
{
	if (!Ed3eCowPortalOpened || setlevel)
		return;
	if (leveltype != DTYPE_TOWN)
		return;
	if (Portals[MyPlayer->getId()].open) {
		// The engine only adds the town missile while the level loads; placing it here keeps the
		// door on screen for a portal that was cast on the cow level.
		const bool hasMissile = std::any_of(Missiles.begin(), Missiles.end(), [](const Missile &missile) {
			return missile._mitype == MissileID::TownPortal && missile._misource == static_cast<int>(MyPlayer->getId());
		});
		if (!hasMissile) {
			AddPortalInTown(*MyPlayer);
			LogInfo("ed-3e: town side cow portal placed");
		}
	}
	const bool portalVisible = std::any_of(Missiles.begin(), Missiles.end(), [](const Missile &missile) {
		return missile._mitype == MissileID::RedPortal && missile.position.tile == CowPortalPosition;
	});
	if (!portalVisible) {
		// A RedPortal missile expires after 100 frames, and the level load clears the missile list.
		// Re-add it so the way into the cow level stays visible and usable for the whole game.
		AddMissile(CowPortalPosition, CowPortalPosition, Direction::South, MissileID::RedPortal, TARGET_MONSTERS, *MyPlayer, 0, 0);
		// The player may be standing on the spot (e.g. just returned from the cow level); the
		// trigger starts disarmed so the re-added portal does not swallow the next step.
		CowPortalArmed = false;
	}
	if (MyPlayer->position.tile != CowPortalPosition) {
		CowPortalArmed = true;
		return;
	}
	if (!CowPortalArmed)
		return;
	// The portal stays open: it is placed again whenever the missile list is cleared, so the way
	// back to the cow level does not have to be opened a second time.
	Ed3eEnterCowLevel();
}

void Ed3eEnterCowLevel()
{
	if (setlevel || !Ed3eCowLevelAvailable())
		return;
	// Remember where the hero leaves town so the way back does not dump them on the drunkard.
	CowReturnPosition = MyPlayer->position.tile;
	CowReturnPending = true;
	CowPortalArmed = false;
	setlvltype = DTYPE_CATHEDRAL;
	StartNewLvl(*MyPlayer, WM_DIABSETLVL, SL_COW);
	LogInfo("ed-3e: entering the cow level");
}

void Ed3eDebugCowMonster(const Monster &monster)
{
	static bool resolved = false;
	static int cowType = -1;
	if (!resolved) {
		resolved = true;
		for (size_t i = 0; i < MonstersData.size(); i++) {
			if (MonstersData[i].spritePath() != nullptr && MonstersData[i].spritePath()[0] == 'c' && MonstersData[i].spritePath()[1] == 'o' && MonstersData[i].spritePath()[2] == 'w') {
				cowType = static_cast<int>(i);
				break;
			}
		}
	}
	if (cowType < 0 || static_cast<int>(monster.type().type) != cowType)
		return;
	static int logged = 0;
	if (logged >= 24)
		return;
	logged++;
	LogInfo("ed3e: cow draw levelType {} mode {} anim {} dir {} frame {}/{} sprites {}",
	    static_cast<int>(monster.levelType), static_cast<int>(monster.mode),
	    static_cast<int>(monster.animInfo.currentFrame), static_cast<int>(monster.direction),
	    static_cast<int>(monster.animInfo.currentFrame), static_cast<int>(monster.animInfo.numberOfFrames),
	    monster.animInfo.sprites.has_value() ? "yes" : "null");
}

void Ed3eDebugCowSprite(const ClxSprite &sprite, const Displacement &offset)
{
	static int logged = 0;
	if (logged >= 40)
		return;
	logged++;
	LogInfo("ed3e: cow sprite {}x{} offset {},{}", static_cast<int>(sprite.width()),
	    static_cast<int>(sprite.height()), offset.deltaX, offset.deltaY);
}

std::string Ed3eCowSpriteReport()
{
	if (!Ed3eD2ItemArtAvailable())
		return "skipped (no Diablo II archives)";
	if (!Ed3eHeroIsExpansion())
		return "skipped (classic hero)";
	for (size_t i = 0; i < MonstersData.size(); i++) {
		const MonsterData &row = MonstersData[i];
		if (row.name != "地狱奶牛" && row.name != "Hell Bovine")
			continue;
		return StrCat("row ok sprite=", row.spritePath(), " width=", row.width,
		    " frames=", static_cast<int>(row.frames[0]), ",",
		    static_cast<int>(row.frames[1]), ",", static_cast<int>(row.frames[2]), ",",
		    static_cast<int>(row.frames[3]), ",", static_cast<int>(row.frames[4]));
	}
	return "BAD no Hell Bovine row";
}

bool Ed3eCowSelfCheck()
{
	CowSelfCheckRunning = true;
	const uint8_t previousDifficulty = Ed3eActiveDifficulty;
	const uint8_t previousCompleted = Ed3eProgress[Ed3eActiveDifficulty].completed;
	Ed3eActiveDifficulty = 0;
	Ed3eResetCowPortal();

	bool ok = true;

	// Before Diablo is dead Cain cannot open the way.
	Ed3eProgress[0].completed = 0;
	Player &dummy = *MyPlayer;
	ok = ok && !Ed3eCowPortalPending() && !Ed3eCowPortalOpened;

	// After the kill the portal is available and Cain opens it.
	Ed3eProgress[0].completed = 1;
	ok = ok && Ed3eCowPortalPending() && !Ed3eCowPortalOpened;
	Ed3eCowCainTalked(dummy);
	ok = ok && Ed3eCowPortalOpened && !Ed3eCowPortalPending();
	// Talking to Cain again must not open another portal (it is already open).
	const bool wasOpened = Ed3eCowPortalOpened;
	Ed3eCowCainTalked(dummy);
	ok = ok && wasOpened && Ed3eCowPortalOpened;

	Ed3eResetCowPortal();
	CowSelfCheckRunning = false;
	LogInfo("ed3e: cow self-check finished");
	Ed3eProgress[0].completed = previousCompleted;
	Ed3eActiveDifficulty = previousDifficulty;
	return ok;
}

} // namespace devilution
