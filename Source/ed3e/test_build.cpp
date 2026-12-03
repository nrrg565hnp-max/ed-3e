/**
 * @file test_build.cpp
 *
 * ed-3e test build helpers: warping straight to Diablo so the ending sequence (Diablo's
 * death, the sixty second countdown and the cinematic) can be tested without playing
 * through sixteen dungeon levels.
 *
 * Everything here is inactive unless `Ed3eTestBuild` is true (see ed3e/build_flags.hpp).
 */
#include "ed3e/test_build.hpp"

#ifdef USE_SDL3
#include <SDL3/SDL_keycode.h>
#else
#include <SDL.h>
#endif

#include "diablo.h"
#include "ed3e/build_flags.hpp"
#include "ed3e/ending.hpp"
#include "interfac.h"
#include "inv.h"
#include "levels/gendung.h"
#include "monster.h"
#include "player.h"
#include "stores.h"

namespace devilution {

namespace {

/** @brief Armed by F9: level 16 is prepared as soon as it is loaded. */
bool TestWarpArmed = false;
/** @brief ed-3e test: the gems were handed out for this session. */
bool TestGemsGranted = false;
/** @brief True once Diablo was weakened for this test run. */
bool TestDiabloPrepared = false;

Monster *FindTestDiablo()
{
	for (size_t i = 0; i < ActiveMonsterCount; i++) {
		Monster &monster = Monsters[ActiveMonsters[i]];
		if (monster.isInvalid || monster.hitPoints.whole() <= 0)
			continue;
		if (monster.type().type == MT_DIABLO)
			return &monster;
	}
	return nullptr;
}

} // namespace

bool Ed3eTestBuildHandleKey(uint32_t vkey)
{
	if (!Ed3eTestBuild)
		return false;

	switch (vkey) {
	case SDLK_F9:
		// ed-3e test: jump to Diablo's level instead of walking through the whole dungeon.
		TestWarpArmed = true;
		TestDiabloPrepared = false;
		MyPlayer->_pInvincible = true;
		StartNewLvl(*MyPlayer, WM_DIABNEXTLVL, 16);
		return true;
	case SDLK_F10:
		// ed-3e test: kill him outright when the fight itself is not what is being tested.
		if (Monster *diablo = FindTestDiablo(); diablo != nullptr)
			M_StartKill(*diablo, *MyPlayer);
		return true;
	case SDLK_F11:
		// ed-3e test: drop the god mode F9 establishes, so the hero can actually die and the
		// expert (hardcore) death handling can be tested.
		TestWarpArmed = false;
		TestDiabloPrepared = false;
		MyPlayer->_pInvincible = false;
		return true;
	case SDLK_F4:
		// ed-3e test: open Adria's store from anywhere in town, so her screens can be tested
		// without walking to the shack.
		if (MyPlayer != nullptr && leveltype == DTYPE_TOWN)
			StartStore(TalkID::Witch);
		return true;
	default:
		return false;
	}
}

void Ed3eTestBuildTick()
{
	if (!Ed3eTestBuild)
		return;
	if (MyPlayer == nullptr)
		return;

	// ed-3e test: hand out one of every gem once per session so their artwork can be checked.
	if (!TestGemsGranted && leveltype == DTYPE_TOWN) {
		TestGemsGranted = true;
		Player &player = *MyPlayer;
		for (int i = 0; i < 25; i++) {
			Item item;
			InitializeItem(item, static_cast<_item_indexes>(static_cast<int>(IDI_GEM_CHIPPED_RUBY) + i));
			item._iCreateInfo = 0;
			item.updateRequiredStatsCacheForPlayer(player);
			AutoPlaceItemInInventory(player, item, true);
		}
		CalcPlrInv(player, true);
		return;
	}

	if (!TestWarpArmed || !MyPlayer->isOnLevel(16))
		return;

	// ed-3e test: the countdown has to behave exactly like the real game. The engine skips the
	// cursor hovers (item tooltips, monster names, ...) for an invincible player, so the god
	// mode is dropped as soon as Diablo is down.
	if (IsEd3eEndingCountdownActive()) {
		MyPlayer->_pInvincible = false;
		return;
	}

	// The test is about the ending, not about surviving Diablo.
	MyPlayer->_pInvincible = true;

	if (TestDiabloPrepared)
		return;
	Monster *diablo = FindTestDiablo();
	if (diablo == nullptr)
		return;
	// A few hits are enough, so the death animation and the countdown can be watched without
	// a long fight.
	diablo->hitPoints = Fixed26_6::fromInt(20);
	TestDiabloPrepared = true;
}

} // namespace devilution
