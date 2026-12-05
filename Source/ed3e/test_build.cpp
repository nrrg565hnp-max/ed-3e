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
#include "ed3e/mercenary.hpp"
#include "ed3e/mercenary_entity.hpp"
#include "diablo_msg.hpp"
#include "ed3e/gemdrop.hpp"
#include "ed3e/titles.hpp"
#include "utils/log.hpp"
#include "utils/str_cat.hpp"
#include "ed3e/progress.hpp"
#include "ed3e/mercenary_inventory.hpp"
#include "ed3e/sockets.hpp"
#include "engine/backbuffer_state.hpp"
#include "engine/random.hpp"
#include "interfac.h"
#include "inv.h"
#include "items.h"
#include "levels/gendung.h"
#include "monster.h"
#include "player.h"
#include "stores.h"
#include "tables/itemdat.h"
#include "tables/spelldat.h"
#include "utils/language.h"
#include "utils/utf8.hpp"
#include "utils/format.hpp"

namespace devilution {

#if ED3E_TEST_BUILD

namespace {

/** @brief Armed by F9: level 16 is prepared as soon as it is loaded. */
bool TestWarpArmed = false;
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

/** @brief Arms F6: the gem items are reset to one of each on the next tick. */
bool TestGemResetArmed = false;

/** @brief True when the item is one of the ed-3e gems. */
bool IsTestGemItem(const Item &item)
{
	return static_cast<int>(item.IDidx) >= static_cast<int>(IDI_GEM_CHIPPED_RUBY)
	    && static_cast<int>(item.IDidx) <= static_cast<int>(IDI_GEM_PERFECT_SKULL);
}

/** @brief Removes every gem from the backpack and the belt, returning how many were dropped. */
int RemoveTestGems(Player &player)
{
	int removed = 0;
	for (int i = player._pNumInv - 1; i >= 0; i--) {
		if (IsTestGemItem(player.InvList[i])) {
			player.RemoveInvItem(i);
			removed++;
		}
	}
	for (Item &item : player.SpdList) {
		if (IsTestGemItem(item)) {
			item.clear();
			removed++;
		}
	}
	return removed;
}

/** @brief Replaces the messy gem pile with one gem of every kind. */
void ResetTestGems()
{
	Player &player = *MyPlayer;
	RemoveTestGems(player);
	if (MercenaryStateData.hired && IsMercenarySpawned()) {
		RemoveTestGems(GetMercenaryPlayer());
		PushMercenaryInventory();
	}
	for (int i = 0; i < 25; i++) {
		Item item;
		InitializeItem(item, static_cast<_item_indexes>(static_cast<int>(IDI_GEM_CHIPPED_RUBY) + i));
		item.updateRequiredStatsCacheForPlayer(player);
		AutoPlaceItemInInventory(player, item, true);
	}
	CalcPlrInv(player, true);
	RedrawComponent(PanelDrawComponent::Belt);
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
		// ed-3e test: learn every spell at a usable level, so the spell rework can be tested
		// without hunting for books. Every spell that exists gets a memory bit and a level.
		if (MyPlayer != nullptr) {
			Player &player = *MyPlayer;
			for (size_t i = 0; i < sizeof(player._pSplLvl); i++) {
				const auto spell = static_cast<SpellID>(i);
				if (!IsValidSpell(spell))
					continue;
				player._pMemSpells |= GetSpellBitmask(spell);
				player._pSplLvl[i] = 10;
			}
			CalcPlrInv(player, true);
			RedrawEverything();
			InitDiabloMsg(_("Test: all spells learned"));
		}
		return true;
	case SDLK_F5:
		// ed-3e test: roll three gems with the real drop table and drop them at the hero.
		if (MyPlayer != nullptr) {
			for (int i = 0; i < 3; i++) {
				const Point spot = MyPlayer->position.tile + Displacement { i - 1, 1 };
				SpawnQuestItem(Ed3eRollGemItem(sgGameInitInfo.nDifficulty), spot, 0, SelectionRegion::None, false);
			}
		}
		return true;
	case SDLK_F8:
		// ed-3e test: mark the current difficulty as beaten, so titles can be checked quickly.
		if (MyPlayer != nullptr) {
			Ed3eProgress[Ed3eActiveDifficulty].completed = 1;
			Ed3eRaiseTitleRank(*MyPlayer);
			Ed3eAnnounceTitle(*MyPlayer);
			LogInfo(StrCat("ed3e: F8 completed difficulty ", static_cast<int>(Ed3eActiveDifficulty), ", kill level ", static_cast<int>(MyPlayer->pDiabloKillLevel)));
		}
		return true;
	case SDLK_F7:
		// ed-3e test: give a socketed white item and a gem, so the socket system can be tested.
		if (MyPlayer != nullptr) {
			Item item;
			for (uint32_t seed = AdvanceRndSeed();;) {
				InitializeItem(item, IDI_WARRIOR);
				item._iSeed = seed;
				SetupItem(item);
				if (item._iSockets > 0)
					break;
				seed = AdvanceRndSeed();
			}
			item._iIdentified = true;
			item.updateRequiredStatsCacheForPlayer(*MyPlayer);
			AutoPlaceItemInInventory(*MyPlayer, item, true);

			Item gem;
			InitializeItem(gem, static_cast<_item_indexes>(static_cast<int>(IDI_GEM_CHIPPED_RUBY) + AdvanceRndSeed() % 25));
			gem._iIdentified = true;
			gem.updateRequiredStatsCacheForPlayer(*MyPlayer);
			AutoPlaceItemInInventory(*MyPlayer, gem, true);
			CalcPlrInv(*MyPlayer, true);
			RedrawEverything();
		}
		return true;
	case SDLK_F12:
		// ed-3e test: an apocalypse staff that needs no magic at all and carries 255 charges,
		// so the late game can be tested without hunting for gear.
		if (MyPlayer != nullptr) {
			Player &player = *MyPlayer;
			Item item;
			InitializeItem(item, IDI_SHORTSTAFF);
			item._iSeed = AdvanceRndSeed();
			SetupItem(item);
			// SetupItem only builds a spell staff when the random roll produced one, so the
			// spell, the staff marker and the name are set by hand. IMISC_STAFF is what makes
			// the game treat the item as a charged staff at all: only then does the tooltip show
			// the charges and does the spell come from the held item instead of the spellbook.
			item._iSpell = SpellID::Apocalypse;
			item._iMiscId = IMISC_STAFF;
			const std::string_view spellName = pgettext("spell", GetSpellData(SpellID::Apocalypse).sNameText);
			CopyUtf8(item._iName, FormatRuntime(/* TRANSLATORS: item name, format: {item} ({spell}) */ _("{:s} ({:s})"), _(item._iName), spellName), ItemNameLength);
			CopyUtf8(item._iIName, item._iName, ItemNameLength);
			item._iCharges = 255;
			item._iMaxCharges = 255;
			item._iMinStr = 0;
			item._iMinMag = 0;
			item._iMinDex = 0;
			item._iIdentified = true;
			// The spell has to be known for the staff to be usable.
			player._pMemSpells |= GetSpellBitmask(SpellID::Apocalypse);
			if (player._pSplLvl[static_cast<int>(SpellID::Apocalypse)] == 0)
				player._pSplLvl[static_cast<int>(SpellID::Apocalypse)] = 1;
			item.updateRequiredStatsCacheForPlayer(player);
			// Equip it straight away: a staff only provides its spell (and only uses its charges)
			// while it is held, so a staff sitting in the backpack cannot be cast.
			Item &hand = player.InvBody[INVLOC_HAND_LEFT];
			if (!hand.isEmpty()) {
				Item replaced = hand;
				hand.clear();
				AutoPlaceItemInInventory(player, replaced, true);
			}
			hand = item;
			CalcPlrInv(player, true);
			// Ready it as well, so a right click casts straight away.
			if ((player._pISpells & GetSpellBitmask(SpellID::Apocalypse)) != 0) {
				player._pRSpell = SpellID::Apocalypse;
				player._pRSplType = SpellType::Charges;
			}
			RedrawEverything();
			LogInfo(StrCat("ed3e: F12 staff spell ", static_cast<int>(hand._iSpell), " misc ", static_cast<int>(hand._iMiscId),
			    " charges ", static_cast<int>(hand._iCharges), " minMag ", static_cast<int>(hand._iMinMag),
			    " ready ", static_cast<int>(player._pRSplType), " ispells ", player._pISpells,
			    " level ", player.GetSpellLevel(SpellID::Apocalypse),
			    " check ", static_cast<int>(CheckSpell(player, SpellID::Apocalypse, SpellType::Charges, false)),
			    " name ", hand._iIName));
			InitDiabloMsg(_("Test: apocalypse staff"));
		}
		return true;
	case SDLK_F6:
		// ed-3e test: remove the duplicated gems from the backpack and hand out one of each.
		if (MyPlayer != nullptr)
			TestGemResetArmed = true;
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

	if (TestGemResetArmed && leveltype == DTYPE_TOWN) {
		TestGemResetArmed = false;
		ResetTestGems();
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

#else // ED3E_TEST_BUILD

bool Ed3eTestBuildHandleKey(uint32_t /*vkey*/)
{
	return false;
}

void Ed3eTestBuildTick() { }
#endif // ED3E_TEST_BUILD

} // namespace devilution
