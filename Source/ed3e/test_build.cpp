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
#include "ed3e/map_dump.hpp"
#include "missiles.h"

#include <algorithm>
#include <cstring>
#include <utility>
#include "utils/paths.h"
#include <filesystem>

#include <magic_enum/magic_enum.hpp>

#ifdef USE_SDL3
#include <SDL3/SDL_keycode.h>
#else
#include <SDL.h>
#endif

#include "diablo.h"
#include "ed3e/build_flags.hpp"
#include "ed3e/cow_level.hpp"
#include "ed3e/expansion.hpp"
#include "ed3e/d2_art.hpp"
#include "ed3e/ending.hpp"
#include "ed3e/mercenary.hpp"
#include "ed3e/mercenary_entity.hpp"
#include "diablo_msg.hpp"
#include "ed3e/crafted.hpp"
#include "ed3e/cube_ui.hpp"
#include "ed3e/gemdrop.hpp"
#include "ed3e/mana_regen.hpp"
#include "ed3e/runes.hpp"
#include "ed3e/titles.hpp"
#include "ed3e/unique_rings.hpp"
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
#include "pack.h"
#include "player.h"
#include "qol/stash.h"
#include "stores.h"
#include "tables/itemdat.h"
#include "tables/spelldat.h"
#include "utils/language.h"
#include "utils/utf8.hpp"
#include "utils/format.hpp"

namespace devilution {

#if ED3E_TEST_BUILD

/** @brief Logs the regression self check once the game reaches town (defined below the key handler). */
void RunSelfCheck();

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

/** @brief True once the startup half of the self check has been logged. */
bool SelfCheckLogged = false;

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

/** @brief True when the automated cow level round trip marker file exists. */
bool Ed3eCowRoundTripArmed()
{
	static int armed = -1;
	if (armed < 0) {
		const std::string path = StrCat(paths::PrefPath(), "autocow.txt");
		armed = std::filesystem::exists(path) ? 1 : 0;
		if (armed != 0)
			LogInfo(StrCat("ed-3e: auto test armed by ", path));
	}
	return armed != 0;
}

bool Ed3eTestBuildHandleKey(uint32_t vkey)
{
	if (!Ed3eTestBuild)
		return false;

	switch (vkey) {
	case SDLK_F3:
		// ed-3e test: jump into the cow level.
		if (Ed3eCowLevelAvailable()) {
			setlvltype = DTYPE_CATHEDRAL;
			StartNewLvl(*MyPlayer, WM_DIABSETLVL, SL_COW);
		}
		return true;
	case SDLK_F2:
		// ed-3e test: dump the current level for offline rendering.
		Ed3eDumpMap("manual");
		InitDiabloMsg(_("Test: map exported"));
		return true;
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

			// ed-3e test: and one rune, so the rune side of the socket system can be checked too.
			Item rune;
			InitializeItem(rune, static_cast<_item_indexes>(static_cast<int>(IDI_RUNE_AR) + AdvanceRndSeed() % RuneCount));
			rune._iIdentified = true;
			rune.updateRequiredStatsCacheForPlayer(*MyPlayer);
			AutoPlaceItemInInventory(*MyPlayer, rune, true);
			CalcPlrInv(*MyPlayer, true);
			RedrawEverything();
		}
		return true;
	case SDLK_F6:
		// ed-3e test: remove the duplicated gems from the backpack and hand out one of each.
		if (MyPlayer != nullptr)
			TestGemResetArmed = true;
		return true;
	case SDLK_F12:
		// ed-3e test (GM): simulate one craft of every recipe that makes a crafted (手工) item - the
		// all resistance amulet, the three single resistance rings and one of the two Diablo II
		// rings - and drop the results at the hero. The ingredients are not needed.
		if (MyPlayer != nullptr) {
			const int level = MyPlayer->getCharacterLevel();
			Item made[] = {
				Ed3eCreateCraftedAmulet(Ed3eRollCraftedResist(level, CraftedAmuletMaxResist)),
				Ed3eCreateCraftedRing(IDI_ED3E_CRAFTED_RING_FIRE, Ed3eRollCraftedResist(level, CraftedRingMaxResist)),
				Ed3eCreateCraftedRing(IDI_ED3E_CRAFTED_RING_LIGHTNING, Ed3eRollCraftedResist(level, CraftedRingMaxResist)),
				Ed3eCreateCraftedRing(IDI_ED3E_CRAFTED_RING_MAGIC, Ed3eRollCraftedResist(level, CraftedRingMaxResist)),
				Ed3eCreateD2Ring(GenerateRnd(2) == 0 ? IDI_ED3E_SOJ : IDI_ED3E_MANALD),
			};
			int dropped = 0;
			for (Item &item : made) {
				// PlaceItemInWorld() only has an assert for this, and the build is RelWithDebInfo
				// (NDEBUG), so the key would write past Items[] once the world is full.
				if (ActiveItemCount >= MAXITEMS)
					break;
				const Point spot = GetSuperItemLoc(MyPlayer->position.tile);
				if (spot.x == 0 && spot.y == 0)
					break; // no free tile nearby
				PlaceItemInWorld(std::move(item), spot);
				dropped++;
			}
			if (dropped > 0)
				InitDiabloMsg(_("Test: crafted items dropped"));
			else
				LogInfo("ed-3e: F12 found no room for another crafted item");
		}
		return true;
	default:
		return false;
	}
}

namespace {

/**
 * @brief A plain item of the given type, used to test every rune word against every allowed type.
 */
_item_indexes TestItemForType(ItemType type)
{
	switch (type) {
	case ItemType::Sword:
		return IDI_WARRIOR;
	case ItemType::Axe:
		return IDI_CLEAVER;
	case ItemType::Mace:
		return IDI_WARRCLUB;
	case ItemType::Bow:
		return IDI_ROGUE;
	case ItemType::Staff:
		return IDI_SORCERER;
	case ItemType::Shield:
		return IDI_WARRSHLD;
	case ItemType::Helm:
		return IDI_SKCROWN;
	case ItemType::MediumArmor:
		return IDI_ARMOFVAL;
	default:
		return IDI_NONE;
	}
}

/** @brief Compares every stat field a socket bonus can change (the applied marker is ignored). */
bool SameSocketBonusFields(const Item &left, const Item &right)
{
	const auto flags = [](const Item &item) {
		return static_cast<uint32_t>(item._iFlags) & ~static_cast<uint32_t>(ItemSpecialEffect::SocketBonusApplied);
	};
	return left._iPLLight == right._iPLLight && left._iPLToHit == right._iPLToHit
	    && left._iAC == right._iAC && left._iPLGetHit == right._iPLGetHit && left._iPLDam == right._iPLDam
	    && left._iPLStr == right._iPLStr && left._iPLDex == right._iPLDex && left._iPLMag == right._iPLMag
	    && left._iPLVit == right._iPLVit && left._iPLFR == right._iPLFR && left._iPLLR == right._iPLLR
	    && left._iPLMR == right._iPLMR && left._iPLHP.whole() == right._iPLHP.whole()
	    && left._iPLMana.whole() == right._iPLMana.whole() && left._iSplLvlAdd == right._iSplLvlAdd
	    && left._iMaxDur == right._iMaxDur && left._iDurability == right._iDurability
	    && left._iCharges == right._iCharges && left._iMaxCharges == right._iMaxCharges
	    && left._iLMinDam == right._iLMinDam && left._iLMaxDam == right._iLMaxDam && flags(left) == flags(right);
}

} // namespace

/**
 * @brief F12: self check of the fixes made before 1.0.
 *
 * Runs the regressions that can be exercised without a save file and writes one
 * `ed3e self-check: PASS/FAIL <name>` line per case to the log.
 */
void RunSelfCheck()
{
	Player &player = *MyPlayer;
	int failures = 0;

	// 2. Baking the gem bonuses twice must not add them twice.
	Item weapon;
	InitializeItem(weapon, IDI_WARRIOR);
	weapon._iSockets = 2;
	weapon._iSockGems[0] = 1; // chipped ruby
	weapon._iSockGems[1] = 6; // cracked ruby
	weapon._iFlags = ItemSpecialEffect::None;
	Ed3eApplySocketBonuses(weapon);
	const int fireAfterFirst = weapon._iFMinDam;
	const int fireMaxAfterFirst = weapon._iFMaxDam;
	Ed3eApplySocketBonuses(weapon);
	const bool socketOk = fireAfterFirst == weapon._iFMinDam && fireMaxAfterFirst == weapon._iFMaxDam
	    && fireAfterFirst == 3 && fireMaxAfterFirst == 5;
	LogInfo(StrCat("ed3e self-check: ", socketOk ? "PASS" : "FAIL", " gem bonuses are applied once (fire ",
	    fireAfterFirst, "-", fireMaxAfterFirst, ", after second call ", weapon._iFMinDam, "-", weapon._iFMaxDam, ")"));
	if (!socketOk)
		failures++;

	// 3. The hero record reader must keep attributes above 255 (16 bit fields).
	PlayerPack packed {};
	packed.pLevel = 1;
	packed.pClass = static_cast<uint8_t>(MyPlayer->_pClass);
	packed.pBaseStr = 300;
	packed.pBaseMag = 275;
	packed.pBaseDex = 256;
	packed.pBaseVit = 400;
	Player scratch;
	UnPackPlayer(packed, scratch);
	const bool attrsOk = scratch._pBaseStr == 300 && scratch._pBaseMag == 275
	    && scratch._pBaseDex == 256 && scratch._pBaseVit == 400;
	LogInfo(StrCat("ed3e self-check: ", attrsOk ? "PASS" : "FAIL", " 16 bit attributes survive the hero record (str ",
	    scratch._pBaseStr, ", mag ", scratch._pBaseMag, ", dex ", scratch._pBaseDex, ", vit ", scratch._pBaseVit, ")"));
	if (!attrsOk)
		failures++;

	// 5. The quest reward guards must count a worn item, and one left in the stash.
	Item ownedAmulet;
	InitializeItem(ownedAmulet, IDI_OPTAMULET);
	ownedAmulet._iIdentified = true;
	const Item savedAmulet = player.InvBody[INVLOC_AMULET];
	player.InvBody[INVLOC_AMULET] = ownedAmulet;
	const bool wornCounts = PlayerOwnsItem(player, IDI_OPTAMULET);
	player.InvBody[INVLOC_AMULET] = savedAmulet;

	Stash.stashList.push_back(ownedAmulet);
	const bool stashCounts = PlayerOwnsItemEverywhere(player, IDI_OPTAMULET);
	Stash.stashList.pop_back();

	const bool ownsOk = wornCounts && stashCounts;
	LogInfo(StrCat("ed3e self-check: ", ownsOk ? "PASS" : "FAIL", " quest reward ownership counts worn and stashed items (worn ",
	    wornCounts ? 1 : 0, ", stash ", stashCounts ? 1 : 0, ")"));
	if (!ownsOk)
		failures++;

	// 6. Runes go into sockets like gems: the rune survives the dwBuff round trip, the socket is not
	// reported as a gem and the weapon column reaches the player level steal share.
	Item runeSword;
	InitializeItem(runeSword, IDI_WARRIOR);
	runeSword._iSockets = 3;
	const bool runeInserted = Ed3eSetSocketRune(runeSword, 0, 10 /* Zorak: 5% life steal */);
	const int runeOnWeapon = Ed3eSocketRune(runeSword, 0);
	const int stealPercent = Ed3eSocketLifeStealPercent(runeSword);
	const uint32_t packedRuneBuffer = Ed3eSaveSockets(runeSword, runeSword.dwBuff);
	Item runeReloaded = runeSword;
	runeReloaded._iSockGems[0] = 0;
	Ed3eLoadSockets(runeReloaded, packedRuneBuffer);
	const bool runeOk = runeInserted && runeOnWeapon == 10 && stealPercent == 5
	    && Ed3eSocketRune(runeReloaded, 0) == 10 && Ed3eSocketGem(runeReloaded, 0) == -1
	    && Ed3eSocketRune(runeSword, 1) == -1;
	LogInfo(StrCat("ed3e self-check: ", runeOk ? "PASS" : "FAIL", " runes socket like gems (index ", runeOnWeapon,
	    ", steal ", stealPercent, "%, reloaded ", Ed3eSocketRune(runeReloaded, 0), ")"));
	if (!runeOk)
		failures++;

	// 7. A rune's baked bonus must be applied once, exactly like a gem's.
	Item runeArmour;
	InitializeItem(runeArmour, IDI_WARRIOR);
	runeArmour._iSockets = 1;
	Ed3eSetSocketRune(runeArmour, 0, 6 /* Kael: +7 strength on a weapon */);
	const int strengthAfterFirst = runeArmour._iPLStr;
	Ed3eApplySocketBonuses(runeArmour);
	const bool runeBonusOk = strengthAfterFirst == 7 && runeArmour._iPLStr == 7;
	LogInfo(StrCat("ed3e self-check: ", runeBonusOk ? "PASS" : "FAIL", " rune bonus is applied once (strength ",
	    strengthAfterFirst, ", after second call ", runeArmour._iPLStr, ")"));
	if (!runeBonusOk)
		failures++;

	// 8. Vor's weapon column is the knockback, not the Thorns flag (that one is Zur's armour
	// effect: "attacker takes 1-3 damage" only fires while the player is being hit).
	Item vorBlade;
	InitializeItem(vorBlade, IDI_WARRIOR);
	vorBlade._iSockets = 1;
	Ed3eSetSocketRune(vorBlade, 0, 4 /* Vor */);
	const bool knockbackOk = HasAnyOf(vorBlade._iFlags, ItemSpecialEffect::Knockback)
	    && HasNoneOf(vorBlade._iFlags, ItemSpecialEffect::Thorns);
	LogInfo(StrCat("ed3e self-check: ", knockbackOk ? "PASS" : "FAIL", " Vor on a weapon knocks the target back, not thorns"));
	if (!knockbackOk)
		failures++;

	// 9. En's armour column is a flat +10 armour (Item::_iAC). The percent field _iPLAC would have
	// turned it into "+10% of the item's own armour", which is one point on a helm.
	Item enShield;
	InitializeItem(enShield, IDI_WARRSHLD);
	const int baseAc = enShield._iAC;
	enShield._iSockets = 1;
	Ed3eSetSocketRune(enShield, 0, 1 /* En */);
	const bool acOk = enShield._iAC == baseAc + 10 && enShield._iPLAC == 0;
	LogInfo(StrCat("ed3e self-check: ", acOk ? "PASS" : "FAIL", " En on armour is a flat +10 armour (",
	    baseAc, " -> ", enShield._iAC, ", percent field ", enShield._iPLAC, ")"));
	if (!acOk)
		failures++;

	// 10. Tharn is the "极速" (Faster) tier of the engine flags, not "最快" (Fastest).
	Item tharnBlade;
	InitializeItem(tharnBlade, IDI_WARRIOR);
	tharnBlade._iSockets = 1;
	Ed3eSetSocketRune(tharnBlade, 0, 8 /* Tharn */);
	Item tharnShield;
	InitializeItem(tharnShield, IDI_WARRSHLD);
	tharnShield._iSockets = 1;
	Ed3eSetSocketRune(tharnShield, 0, 8 /* Tharn */);
	const bool speedOk = HasAnyOf(tharnBlade._iFlags, ItemSpecialEffect::FasterAttack)
	    && HasNoneOf(tharnBlade._iFlags, ItemSpecialEffect::FastestAttack)
	    && HasAnyOf(tharnShield._iFlags, ItemSpecialEffect::FasterHitRecovery)
	    && HasNoneOf(tharnShield._iFlags, ItemSpecialEffect::FastestHitRecovery);
	LogInfo(StrCat("ed3e self-check: ", speedOk ? "PASS" : "FAIL", " Tharn is the Faster tier, not the Fastest one"));
	if (!speedOk)
		failures++;

	// 11. A rune word needs the exact socket count, the item type and the insertion order. The
	// table's word effects already include the runes, so they replace the rune bonuses.
	Item wordBlade;
	InitializeItem(wordBlade, IDI_WARRIOR);
	wordBlade._iSockets = 2;
	Ed3eSetSocketRune(wordBlade, 0, 1 /* En */);
	const bool noWordYet = Ed3eRuneWordIndex(wordBlade) == 0;
	const int toHitWithEnOnly = wordBlade._iPLToHit;
	Ed3eSetSocketRune(wordBlade, 1, 0 /* Ar */);
	const bool wordOk = noWordYet && Ed3eRuneWordIndex(wordBlade) == 1
	    && wordBlade._iIName[0] != '\0'
	    && toHitWithEnOnly == 20
	    && wordBlade._iPLToHit == 100 // the word's +100 replaces En's +20
	    && wordBlade._iPLLight == 2 // the word's +20% replaces Ar's
	    && HasAnyOf(wordBlade._iFlags, ItemSpecialEffect::Knockback);
	LogInfo(StrCat("ed3e self-check: ", wordOk ? "PASS" : "FAIL", " En+Ar spells 断罪 (word ", Ed3eRuneWordIndex(wordBlade),
	    ", to hit ", wordBlade._iPLToHit, ", light ", wordBlade._iPLLight, ")"));
	if (!wordOk)
		failures++;

	// 12. Wrong order, too many sockets, or a gem in one of them must never form a word.
	Item reversedBlade;
	InitializeItem(reversedBlade, IDI_WARRIOR);
	reversedBlade._iSockets = 2;
	Ed3eSetSocketRune(reversedBlade, 0, 0 /* Ar */);
	Ed3eSetSocketRune(reversedBlade, 1, 1 /* En */);
	Item wideBlade;
	InitializeItem(wideBlade, IDI_WARRIOR);
	wideBlade._iSockets = 3;
	Ed3eSetSocketRune(wideBlade, 0, 1 /* En */);
	Ed3eSetSocketRune(wideBlade, 1, 0 /* Ar */);
	Ed3eSetSocketRune(wideBlade, 2, 8 /* Tharn */);
	Item mixedBlade;
	InitializeItem(mixedBlade, IDI_WARRIOR);
	mixedBlade._iSockets = 3;
	mixedBlade._iSockGems[0] = static_cast<uint8_t>(0x80 | 2); // En
	mixedBlade._iSockGems[1] = static_cast<uint8_t>(0x80 | 1); // Ar
	mixedBlade._iSockGems[2] = 1; // a chipped ruby instead of a rune
	const bool rejectOk = Ed3eRuneWordIndex(reversedBlade) == 0 && Ed3eRuneWordIndex(wideBlade) == 0
	    && Ed3eRuneWordIndex(mixedBlade) == 0;
	LogInfo(StrCat("ed3e self-check: ", rejectOk ? "PASS" : "FAIL", " wrong order / extra socket / gem make no word (",
	    Ed3eRuneWordIndex(reversedBlade), ", ", Ed3eRuneWordIndex(wideBlade), ", ", Ed3eRuneWordIndex(mixedBlade), ")"));
	if (!rejectOk)
		failures++;

	// 13. Maces are socketable and use the weapon column of the rune table.
	Item mace;
	InitializeItem(mace, IDI_WARRCLUB);
	mace._iSockets = 1;
	const bool maceSocketable = Ed3eSetSocketRune(mace, 0, 1 /* En */) && mace._iPLToHit == 20;
	LogInfo(StrCat("ed3e self-check: ", maceSocketable ? "PASS" : "FAIL", " a mace takes runes on the weapon column (to hit ",
	    mace._iPLToHit, ")"));
	if (!maceSocketable)
		failures++;

	// 14. The combine window: the cell geometry round trips, items keep their inventory footprint,
	// the provisional gem and rune recipes work and three magic rings make a magic amulet.
	Item cubeSword;
	InitializeItem(cubeSword, IDI_WARRIOR);
	Item cubeArmour;
	InitializeItem(cubeArmour, IDI_ARMOFVAL);
	const Size cubeSwordSize = GetInventorySize(cubeSword);
	const Size cubeArmourSize = GetInventorySize(cubeArmour);
	const bool cubeOk = Ed3eCubeSelfCheck();
	LogInfo(StrCat("ed3e self-check: ", cubeOk ? "PASS" : "FAIL", " combine window (cells, a ",
	    cubeSwordSize.width, "x", cubeSwordSize.height, " sword, a ", cubeArmourSize.width, "x", cubeArmourSize.height,
	    " armour, three gems, three runes, three magic rings)"));
	if (!cubeOk)
		failures++;

	// 15. Every rune word of the design table: the allowed item types form it, the finished item
	// carries exactly the word's numbers (the base runes are replaced), the name is the word's, and
	// a wrong type / order / socket count never forms it.
	int wordFailures = 0;
	for (int word = 1; word <= Ed3eRuneWordCount(); word++) {
		const int sockets = Ed3eRuneWordSocketCount(word);
		const uint16_t mask = Ed3eRuneWordTypeMask(word);
		const RuneBonus bonus = Ed3eRuneWordBonus(word);
		bool ok = true;
		int testedTypes = 0;
		_item_indexes firstBase = IDI_NONE;

		for (int type = 0; type < 16; type++) {
			if ((mask & (1U << type)) == 0)
				continue;
			const _item_indexes base = TestItemForType(static_cast<ItemType>(type));
			if (base == IDI_NONE)
				continue;
			if (firstBase == IDI_NONE)
				firstBase = base;
			testedTypes++;

			Item wordItem;
			InitializeItem(wordItem, base);
			wordItem._iSockets = static_cast<uint8_t>(sockets);
			Item control; // the same item with only the word's bonus applied
			InitializeItem(control, base);
			control._iSockets = static_cast<uint8_t>(sockets);
			Ed3eApplyRuneWordBonus(control, word);

			for (int slot = 0; slot < sockets; slot++)
				Ed3eSetSocketRune(wordItem, slot, Ed3eRuneWordRuneAt(word, slot));

			if (Ed3eRuneWordIndex(wordItem) != word)
				ok = false;
			if (std::strcmp(wordItem._iIName, Ed3eRuneWordName(word)) != 0)
				ok = false;
			if (!SameSocketBonusFields(wordItem, control))
				ok = false;
			if (Ed3eSocketLifeStealPercent(wordItem) != bonus.stealLifePercent
			    || Ed3eSocketManaStealPercent(wordItem) != bonus.stealManaPercent
			    || Ed3eSocketUndeadDamagePercent(wordItem) != bonus.undeadDamagePercent
			    || Ed3eSocketDemonDamagePercent(wordItem) != bonus.demonDamagePercent)
				ok = false;
		}

		// A type the word is not allowed on must never form it.
		const ItemType foreign = (mask & (1U << static_cast<int>(ItemType::Sword))) != 0 ? ItemType::Staff : ItemType::Sword;
		{
			Item wrongType;
			InitializeItem(wrongType, TestItemForType(foreign));
			wrongType._iSockets = static_cast<uint8_t>(sockets);
			for (int slot = 0; slot < sockets; slot++)
				Ed3eSetSocketRune(wrongType, slot, Ed3eRuneWordRuneAt(word, slot));
			if (Ed3eRuneWordIndex(wrongType) != 0)
				ok = false;
		}
		// Swapping the first two runes must not form it either (疾风 is En+En, so skip it there).
		if (firstBase != IDI_NONE && sockets >= 2 && Ed3eRuneWordRuneAt(word, 0) != Ed3eRuneWordRuneAt(word, 1)) {
			Item swapped;
			InitializeItem(swapped, firstBase);
			swapped._iSockets = static_cast<uint8_t>(sockets);
			for (int slot = 0; slot < sockets; slot++) {
				int rune = Ed3eRuneWordRuneAt(word, slot);
				if (slot == 0)
					rune = Ed3eRuneWordRuneAt(word, 1);
				else if (slot == 1)
					rune = Ed3eRuneWordRuneAt(word, 0);
				Ed3eSetSocketRune(swapped, slot, rune);
			}
			if (Ed3eRuneWordIndex(swapped) != 0)
				ok = false;
		}
		// One socket more than the word needs must not form it.
		if (firstBase != IDI_NONE && sockets < 3) {
			Item tooWide;
			InitializeItem(tooWide, firstBase);
			tooWide._iSockets = static_cast<uint8_t>(sockets + 1);
			for (int slot = 0; slot < sockets; slot++)
				Ed3eSetSocketRune(tooWide, slot, Ed3eRuneWordRuneAt(word, slot));
			if (Ed3eRuneWordIndex(tooWide) != 0)
				ok = false;
		}

		LogInfo(StrCat("ed3e self-check: WORD ", word, " ", Ed3eRuneWordName(word), " ", ok ? "PASS" : "FAIL",
		    " (sockets ", sockets, ", types ", testedTypes, ")"));
		if (!ok)
			failures++;
		if (!ok)
			wordFailures++;
	}
	LogInfo(StrCat("ed3e self-check: rune words ", Ed3eRuneWordCount(), " checked, ", wordFailures, " failed"));

	// 16. ed-3e removed every cursed affix from the tables; guard against reintroducing one.
	const auto isCursedAffix = [](const PLStruct &affix) {
		const std::string_view power = magic_enum::enum_name(affix.power.type);
		return power == "NOMANA" || power.ends_with("_CURSE");
	};
	int cursedAffixes = 0;
	for (const PLStruct &affix : ItemPrefixes) {
		if (isCursedAffix(affix))
			cursedAffixes++;
	}
	for (const PLStruct &affix : ItemSuffixes) {
		if (isCursedAffix(affix))
			cursedAffixes++;
	}
	const bool affixesOk = cursedAffixes == 0 && !ItemPrefixes.empty() && !ItemSuffixes.empty();
	LogInfo(StrCat("ed3e self-check: ", affixesOk ? "PASS" : "FAIL", " no cursed affixes (", ItemPrefixes.size(),
	    " prefixes, ", ItemSuffixes.size(), " suffixes, cursed ", cursedAffixes, ")"));
	if (!affixesOk)
		failures++;

	// 17. Every unique needs a base item in the item table. A unique whose base does not exist
	// (the old "Lightforge" row pointed at a base no item uses) can never drop, and the lookup that
	// searches for its base would even run past the end of the item list.
	int orphanUniques = 0;
	for (const UniqueItem &unique : UniqueItems) {
		const bool hasBase = std::any_of(AllItemsList.begin(), AllItemsList.end(),
		    [&unique](const ItemData &item) { return item.iItemId == unique.UIItemId; });
		if (!hasBase)
			orphanUniques++;
	}
	const bool uniquesOk = orphanUniques == 0 && !UniqueItems.empty();
	LogInfo(StrCat("ed3e self-check: ", uniquesOk ? "PASS" : "FAIL", " every unique has a base item (",
	    UniqueItems.size(), " uniques, orphans ", orphanUniques, ")"));
	if (!uniquesOk)
		failures++;

	// 18. SETDAM (the weapon's fixed damage range) must not print its misleading line.
	Item damageRangeWeapon;
	InitializeItem(damageRangeWeapon, IDI_WARRIOR);
	const bool hiddenLineOk = PrintItemPower(IPL_SETDAM, damageRangeWeapon).empty();
	LogInfo(StrCat("ed3e self-check: ", hiddenLineOk ? "PASS" : "FAIL", " the SETDAM line stays hidden"));
	if (!hiddenLineOk)
		failures++;

	// 19. ed-3e monster balance: normal keeps the table HP, nightmare x4 and hell x6.
	const Fixed26_6 baseHp = Fixed26_6::fromInt(100);
	const bool monsterHpOk = ScaledMonsterHitPoints(baseHp, DIFF_NORMAL) == baseHp
	    && ScaledMonsterHitPoints(baseHp, DIFF_NIGHTMARE) == Fixed26_6::fromInt(400)
	    && ScaledMonsterHitPoints(baseHp, DIFF_HELL) == Fixed26_6::fromInt(600);
	LogInfo(StrCat("ed3e self-check: ", monsterHpOk ? "PASS" : "FAIL", " monster HP scaling (100 -> normal ",
	    ScaledMonsterHitPoints(baseHp, DIFF_NORMAL).whole(), ", nightmare ",
	    ScaledMonsterHitPoints(baseHp, DIFF_NIGHTMARE).whole(), ", hell ",
	    ScaledMonsterHitPoints(baseHp, DIFF_HELL).whole(), ")"));
	if (!monsterHpOk)
		failures++;

	// 20. ed-3e monster experience: nightmare x1.5 and hell x2 on the vanilla difficulty value.
	const bool monsterXpOk = ScaledMonsterExperience(1000, false, DIFF_NORMAL) == 1000
	    && ScaledMonsterExperience(1000, false, DIFF_NIGHTMARE) == 6000
	    && ScaledMonsterExperience(1000, false, DIFF_HELL) == 16000;
	LogInfo(StrCat("ed3e self-check: ", monsterXpOk ? "PASS" : "FAIL", " monster experience scaling (1000 -> normal ",
	    ScaledMonsterExperience(1000, false, DIFF_NORMAL), ", nightmare ",
	    ScaledMonsterExperience(1000, false, DIFF_NIGHTMARE), ", hell ",
	    ScaledMonsterExperience(1000, false, DIFF_HELL), ")"));
	if (!monsterXpOk)
		failures++;

	// 21. ed-3e: optional Diablo II item artwork for the gems and runes.
	const int d2ArtSprites = Ed3eD2ItemSpriteCount();
	LogInfo(StrCat("ed3e self-check: ", d2ArtSprites > 0 ? "PASS" : "INFO", " Diablo II gem/rune art sprites (", d2ArtSprites,
	    d2ArtSprites > 0 ? ", d2data.mpq + d2exp.mpq in use" : ", using the mod's own artwork", ")"));
	if (d2ArtSprites > 0 && d2ArtSprites != 37)
		failures++;

	// 22. ed-3e: Cain opens the cow portal once Diablo is dead in this difficulty. The cow level is
	// expansion content, so a classic hero is expected not to have it at all.
	if (Ed3eHeroIsExpansion()) {
		const bool cowOk = Ed3eCowSelfCheck();
		LogInfo(StrCat("ed3e self-check: ", cowOk ? "PASS" : "FAIL", " cow portal counter"));
		if (!cowOk)
			failures++;
	} else {
		LogInfo(StrCat("ed3e self-check: ", Ed3eCowLevelAvailable() ? "FAIL" : "PASS",
		    " a classic hero has no cow level"));
		if (Ed3eCowLevelAvailable())
			failures++;
	}

	// 23. ed-3e: the cow monster sprites must form the expected 8-direction sheets.
	{
		const std::string report = Ed3eCowSpriteReport();
		LogInfo(StrCat("ed3e self-check: cow sprites ", report));
		if (report.find("BAD") != std::string::npos)
			failures++;
	}

	// 24. ed-3e: a level 30 monster must actually roll loot now and then.
	{
		int dropped = 0;
		for (int i = 0; i < 40; i++) {
			SetRndSeed(AdvanceRndSeed());
			if (RndItemForMonsterLevel(30) != IDI_NONE)
				dropped++;
		}
		LogInfo(StrCat("ed3e self-check: monster loot rolls ", dropped, "/40 for a level 30 monster"));
		if (dropped == 0) {
			LogInfo("ed3e self-check: FAIL no loot rolls succeed - drops are broken");
			failures++;
		}
	}

	// 25. ed-3e: the expansion flag survives the hero record, and an old save (marker zero) is an
	// expansion hero.
	{
		Player scratch;
		PlayerPack packed {};
		const bool wasExpansion = MyPlayer->pExpansion;

		MyPlayer->pExpansion = false;
		PackPlayer(packed, *MyPlayer);
		UnPackPlayer(packed, scratch);
		const bool classicRoundTrip = !scratch.pExpansion && packed.reserved3[2] == 1;

		MyPlayer->pExpansion = true;
		PackPlayer(packed, *MyPlayer);
		UnPackPlayer(packed, scratch);
		const bool expansionRoundTrip = scratch.pExpansion && packed.reserved3[2] == 0;

		// A save written before the split has a zero marker.
		packed.reserved3[2] = 0;
		UnPackPlayer(packed, scratch);
		const bool oldSaveIsExpansion = scratch.pExpansion;

		MyPlayer->pExpansion = wasExpansion;
		const bool flagOk = classicRoundTrip && expansionRoundTrip && oldSaveIsExpansion;
		LogInfo(StrCat("ed3e self-check: ", flagOk ? "PASS" : "FAIL", " the expansion flag round trips (classic ",
		    classicRoundTrip ? 1 : 0, ", expansion ", expansionRoundTrip ? 1 : 0, ", old save ",
		    oldSaveIsExpansion ? 1 : 0, ")"));
		if (!flagOk)
			failures++;
	}

	// 26. ed-3e: a classic hero gets none of the expansion content.
	{
		const bool wasExpansion = MyPlayer->pExpansion;
		MyPlayer->pExpansion = true;
		Item blade;
		InitializeItem(blade, IDI_WARRIOR);
		blade._iMagical = ITEM_QUALITY_NORMAL;
		bool foundSocketSeed = false;
		for (uint32_t seed = 1; seed < 200 && !foundSocketSeed; seed++) {
			blade._iSeed = seed;
			Ed3eRollSockets(blade);
			foundSocketSeed = blade._iSockets > 0;
		}
		const bool expansionSockets = blade._iSockets > 0;
		// The combine window is expansion content as well: it opens for an expansion hero and must
		// stay closed for a classic one.
		OpenCubePanel();
		const bool expansionHasCube = IsCubeOpen;
		if (IsCubeOpen)
			CloseCubePanel();
		MyPlayer->pExpansion = false;
		Ed3eRollSockets(blade);
		const bool classicHasNoSockets = blade._iSockets == 0;
		OpenCubePanel();
		const bool classicHasNoCube = !IsCubeOpen;
		const bool classicHasNoMercenary = !IsMercenaryAllowed();
		const bool classicHasNoCowLevel = !Ed3eCowLevelAvailable();
		MyPlayer->pExpansion = wasExpansion;

		const bool gatesOk = expansionSockets && expansionHasCube && classicHasNoSockets && classicHasNoCube
		    && classicHasNoMercenary && classicHasNoCowLevel;
		LogInfo(StrCat("ed3e self-check: ", gatesOk ? "PASS" : "FAIL", " classic heroes get no expansion content (sockets ",
		    expansionSockets ? 1 : 0, "->", classicHasNoSockets ? 0 : 1, ", combine ", expansionHasCube ? 1 : 0, "->",
		    classicHasNoCube ? 0 : 1, ", mercenary ", classicHasNoMercenary ? 0 : 1, ", cow level ",
		    classicHasNoCowLevel ? 0 : 1, ")"));
		if (!gatesOk)
			failures++;
	}

	// 27. ed-3e: nightmare takes 20 and hell 50 points of fire, lightning and magic resistance from
	// an expansion hero and its mercenary; a classic hero keeps everything.
	{
		const bool wasExpansion = MyPlayer->pExpansion;
		const _difficulty savedDifficulty = sgGameInitInfo.nDifficulty;

		// A warrior without gear has no resistance of its own, so every value below is the penalty.
		// Value initialised, so no stray spell flag (a rage cooldown would subtract again).
		Player scratch {};
		scratch._pClass = HeroClass::Warrior;

		MyPlayer->pExpansion = true;
		sgGameInitInfo.nDifficulty = DIFF_NORMAL;
		CalcPlrResistances(scratch, ItemSpecialEffect::None, 0, 0, 0);
		const int normalFire = scratch._pFireResist;
		const int normalMercFire = ComputeMercenaryStats().fireResistance;

		sgGameInitInfo.nDifficulty = DIFF_NIGHTMARE;
		CalcPlrResistances(scratch, ItemSpecialEffect::None, 0, 0, 0);
		const int nightmareFire = scratch._pFireResist;

		sgGameInitInfo.nDifficulty = DIFF_HELL;
		CalcPlrResistances(scratch, ItemSpecialEffect::None, 0, 0, 0);
		const int hellFire = scratch._pFireResist;
		const int hellLightning = scratch._pLghtResist;
		const int hellMagic = scratch._pMagResist;
		const int hellMercFire = ComputeMercenaryStats().fireResistance;

		// The classic hero is exempt, whatever the difficulty.
		MyPlayer->pExpansion = false;
		CalcPlrResistances(scratch, ItemSpecialEffect::None, 0, 0, 0);
		const int classicHellFire = scratch._pFireResist;

		MyPlayer->pExpansion = wasExpansion;
		sgGameInitInfo.nDifficulty = savedDifficulty;
		CalcPlrInv(*MyPlayer, false);

		const bool penaltyOk = normalFire == 0 && nightmareFire == -Ed3eNightmareResistPenalty
		    && hellFire == -Ed3eHellResistPenalty && hellLightning == -Ed3eHellResistPenalty
		    && hellMagic == -Ed3eHellResistPenalty && classicHellFire == 0
		    && hellMercFire == normalMercFire - Ed3eHellResistPenalty;
		LogInfo(StrCat("ed3e self-check: ", penaltyOk ? "PASS" : "FAIL",
		    " the difficulty resistance penalty (hero normal ", normalFire, ", nightmare ", nightmareFire,
		    ", hell ", hellFire, "; lightning ", hellLightning, ", magic ", hellMagic, "; classic hell ",
		    classicHellFire, "; mercenary ", normalMercFire, "->", hellMercFire, ")"));
		if (!penaltyOk)
			failures++;
	}

	// 28. ed-3e: the two title ladders. A classic hero gets the Diablo titles, an expansion hero the
	// Diablo II ones, and only the hell title of an ordinary expansion hero is gendered. The
	// comparison uses equality only, so it holds in every language.
	{
		const Ed3eTitleRank normal = Ed3eTitleRankFromProgress(1, false);
		const Ed3eTitleRank hell = Ed3eTitleRankFromProgress(3, false);
		const Ed3eTitleRank hellExpert = Ed3eTitleRankFromProgress(3, true);

		const std::string_view classicHellM = Ed3eGetTitleName(hell, false, false);
		const std::string_view classicHellF = Ed3eGetTitleName(hell, true, false);
		const std::string_view classicExpertM = Ed3eGetTitleName(hellExpert, false, false);
		const std::string_view classicExpertF = Ed3eGetTitleName(hellExpert, true, false);
		const std::string_view expansionNormalM = Ed3eGetTitleName(normal, false, true);
		const std::string_view expansionNormalF = Ed3eGetTitleName(normal, true, true);
		const std::string_view expansionHellM = Ed3eGetTitleName(hell, false, true);
		const std::string_view expansionHellF = Ed3eGetTitleName(hell, true, true);
		const std::string_view expansionExpertM = Ed3eGetTitleName(hellExpert, false, true);
		const std::string_view expansionExpertF = Ed3eGetTitleName(hellExpert, true, true);
		const bool titledNameOk = Ed3eTitledName("X", hell, false, true) == StrCat(expansionHellM, " X")
		    && Ed3eTitledName("X", Ed3eTitleRank::None, false, true) == "X";

		const bool titlesOk = hell == Ed3eTitleRank::Tier3 && hellExpert == MaxTitleRank
		    && !expansionNormalM.empty() && expansionNormalM == expansionNormalF
		    && !classicHellM.empty() && classicHellM != classicHellF
		    && !expansionHellM.empty() && expansionHellM != expansionHellF
		    && classicHellM != expansionHellM
		    && classicExpertM != classicExpertF && classicExpertM != expansionExpertM
		    && !expansionExpertM.empty() && expansionExpertM == expansionExpertF
		    && titledNameOk;

		LogInfo(StrCat("ed3e self-check: ", titlesOk ? "PASS" : "FAIL",
		    " the title ladders (classic hell ", classicHellM, "/", classicHellF, " expert ", classicExpertM,
		    "/", classicExpertF, "; expansion normal ", expansionNormalM, " hell ", expansionHellM, "/",
		    expansionHellF, " expert ", expansionExpertM, "/", expansionExpertF, ")"));
		if (!titlesOk)
			failures++;
	}

	// 29. ed-3e: Cain's menu entries have to lead where the store switch expects them. The menu was
	// shifted up by two lines to keep line 14 free for the cow level portal option, and the switch
	// kept dispatching on the old lines: "Talk to Cain" and "Say goodbye" did nothing and "Identify
	// an item" started the gossip.
	{
		const bool storytellerOk = Ed3eStorytellerMenuSelfCheck();
		LogInfo(StrCat("ed3e self-check: ", storytellerOk ? "PASS" : "FAIL",
		    " Cain's dialog entries (talk, identify, say goodbye, the free line for extra options)"));
		if (!storytellerOk)
			failures++;
	}

	// 30. ed-3e: an item that wears out stays equipped and stops counting, and an unidentified item
	// cannot be equipped at all (not by hand and not automatically).
	{
		Item worn;
		InitializeItem(worn, IDI_WARRIOR);
		worn._iMagical = ITEM_QUALITY_NORMAL;
		worn._iMaxDur = 60;
		worn._iDurability = 2;
		const bool wearOne = !Ed3eWearItem(worn) && worn._iDurability == 1;
		const bool wearLast = Ed3eWearItem(worn) && worn._iDurability == 0;
		const bool stayBroken = !Ed3eWearItem(worn) && worn._iDurability == 0;

		Item indestructible = worn;
		indestructible._iMaxDur = DUR_INDESTRUCTIBLE;
		indestructible._iDurability = DUR_INDESTRUCTIBLE;
		const bool neverWears = !Ed3eWearItem(indestructible) && indestructible._iDurability == DUR_INDESTRUCTIBLE;

		Item jewelry = worn;
		jewelry._iMaxDur = 0;
		jewelry._iDurability = 0;
		const bool noDurability = !Ed3eWearItem(jewelry) && jewelry._iDurability == 0;

		// A broken item stays in its slot and counts for nothing; repairing it brings it back.
		Player equipped {};
		equipped._pBaseStr = equipped._pStrength = 200;
		equipped._pBaseMag = equipped._pMagic = 200;
		equipped._pBaseDex = equipped._pDexterity = 200;
		Item broken;
		InitializeItem(broken, IDI_WARRIOR);
		broken._iMagical = ITEM_QUALITY_NORMAL;
		broken._iIdentified = true;
		broken._iMaxDur = 60;
		broken._iDurability = 0;
		equipped.InvBody[INVLOC_HAND_LEFT] = broken;
		CalcSelfItems(equipped);
		const bool brokenIgnored = !equipped.InvBody[INVLOC_HAND_LEFT]._iStatFlag;
		equipped.InvBody[INVLOC_HAND_LEFT]._iDurability = 60;
		CalcSelfItems(equipped);
		const bool repairedCounts = equipped.InvBody[INVLOC_HAND_LEFT]._iStatFlag;

		// Unidentified magic items cannot be worn, even when a stale flag says they can. A fresh
		// hero is used here: the hands of the one above are taken by the repaired sword, and
		// AutoEquip() cannot equip into an occupied slot.
		Player wearer {};
		wearer._pBaseStr = wearer._pStrength = 200;
		wearer._pBaseMag = wearer._pMagic = 200;
		wearer._pBaseDex = wearer._pDexterity = 200;
		Item hidden;
		InitializeItem(hidden, IDI_WARRIOR);
		hidden._iMagical = ITEM_QUALITY_MAGIC;
		hidden._iIdentified = false;
		hidden._iStatFlag = true; // a stale flag, as a stash or a shop item carries it
		const bool hiddenRejected = !AutoEquip(wearer, hidden, false) && !wearer.CanUseItem(hidden) && !Ed3eItemIsKnown(hidden);
		hidden._iIdentified = true;
		const bool identifiedAccepted = AutoEquip(wearer, hidden, false) && wearer.CanUseItem(hidden) && Ed3eItemIsKnown(hidden);

		const bool equipmentOk = wearOne && wearLast && stayBroken && neverWears && noDurability
		    && brokenIgnored && repairedCounts && hiddenRejected && identifiedAccepted;
		LogInfo(StrCat("ed3e self-check: ", equipmentOk ? "PASS" : "FAIL",
		    " worn out equipment stays and stops counting, unidentified items cannot be worn (wear ",
		    wearOne ? 1 : 0, wearLast ? 1 : 0, stayBroken ? 1 : 0, neverWears ? 1 : 0, noDurability ? 1 : 0,
		    ", broken ignored ", brokenIgnored ? 1 : 0, ", repaired ", repairedCounts ? 1 : 0,
		    ", unidentified rejected ", hiddenRejected ? 1 : 0, ", identified accepted ",
		    identifiedAccepted ? 1 : 0, ")"));
		if (!equipmentOk)
			failures++;
	}

	// 31. ed-3e: passive mana regeneration. Every second restores ceil(maxMana / 120), so a full
	// pool is back within two minutes; a full pool, a dead hero and an item that takes the mana
	// away all stay untouched.
	{
		const bool manaOk = Ed3eManaRegenSelfCheck();
		LogInfo(StrCat("ed3e self-check: ", manaOk ? "PASS" : "FAIL",
		    " passive mana regeneration (a full pool within two minutes)"));
		if (!manaOk)
			failures++;
	}

	// 32. ed-3e: the two Diablo II unique rings (their item rows, their unique rows, the bonuses,
	// the record round trip), and the combine recipe that makes them out of the five classic rings.
	// The recipe itself is part of the combine window self check above.
	{
		const bool ringsOk = Ed3eD2RingSelfCheck();
		LogInfo(StrCat("ed3e self-check: ", ringsOk ? "PASS" : "FAIL",
		    " Diablo II unique rings (The Stone of Jordan, Manald Heal)"));
		if (!ringsOk)
			failures++;
	}

	LogInfo(StrCat("ed3e self-check: done, ", failures, " failure(s)"));
	InitDiabloMsg(failures == 0 ? _("Self check: all passed") : StrCat(_("Self check: failed "), failures));
}

/** @brief Set when a level has loaded and its map still has to be dumped. */
bool MapDumpPending = false;

void Ed3eTestBuildAfterLevelLoad()
{
	// The level is not fully populated when loading finishes (objects are created afterwards), so
	// the dump is taken from the first game tick instead.
	MapDumpPending = true;
}

void Ed3eTestBuildTick()
{
	if (MapDumpPending) {
		MapDumpPending = false;
		Ed3eDumpMap("level");
	}

	if (!Ed3eTestBuild)
		return;
	if (MyPlayer == nullptr)
		return;

	// ed-3e test: automated cow level round trip, used to reproduce the re-entry crash without
	// anyone having to press keys. Only runs when the marker file exists next to the saves.
	// The level is visited three times with cows killed each time, because the crash needed a
	// death before a re-entry (the corpses are what dangled).
	if (Ed3eCowRoundTripArmed()) {
		static int step = 0; // 0: in town, 1: in the cow level, 2: back in town, 3: done
		static int visits = 0;
		static uint32_t stepStarted = 0;
		static bool CowsKilled = false;
		const uint32_t now = SDL_GetTicks();
		const bool inCowLevel = setlevel && setlvlnum == SL_COW;
		if (step == 0 && leveltype == DTYPE_TOWN) {
			LogInfo("ed-3e: auto test: entering the cow level (visit {})", visits + 1);
			Ed3eEnterCowLevel();
			step = 1;
			stepStarted = now;
		} else if (step == 1 && inCowLevel && !CowsKilled) {
			// Kill a few cows so the drops and corpses are part of the round trip. The herd is
			// spawned by the first game tick of the level, so this is retried until it works.
			int killed = 0;
			for (int i = 0; i < ActiveMonsterCount && killed < 6; i++) {
				Monster &monster = Monsters[ActiveMonsters[i]];
				if (monster.isInvalid || monster.hitPoints <= 0)
					continue;
				if (monster.type().type >= MonstersData.size())
					continue;
				const char *spritePath = monster.data().spritePath();
				if (spritePath == nullptr || spritePath[0] != 'c' || spritePath[1] != 'o' || spritePath[2] != 'w')
					continue;
				M_StartKill(monster, *MyPlayer);
				killed++;
			}
			if (killed > 0) {
				CowsKilled = true;
				LogInfo(StrCat("ed-3e: auto test: killed ", killed, " cows on visit ", visits + 1));
			}
		} else if (step == 1 && inCowLevel && now - stepStarted > 6000) {
			LogInfo("ed-3e: auto test: leaving the cow level");
			Ed3eLeaveCowLevel();
			step = 2;
			stepStarted = now;
		} else if (step == 2 && leveltype == DTYPE_TOWN && now - stepStarted > 3000) {
			visits++;
			if (visits >= 3) {
				LogInfo("ed-3e: auto test: survived three round trips");
				step = 3;
			} else {
				LogInfo(StrCat("ed-3e: auto test: entering the cow level again (re-entry ", visits + 1, ")"));
				Ed3eEnterCowLevel();
				CowsKilled = false;
				step = 1;
				stepStarted = now;
			}
		}
	}

	// ed-3e test: run the self check once, as soon as the game reaches town, so the log always
	// carries the result without anyone having to press a key. The checks mutate a lot of in-memory
	// state on purpose (and advance the RNG), so the random seed is put back afterwards; the rest is
	// test-build-only behaviour.
	if (!SelfCheckLogged && leveltype == DTYPE_TOWN) {
		SelfCheckLogged = true;
		const uint32_t rngState = GetLCGEngineState();
		RunSelfCheck();
		SetRndSeed(rngState);
	}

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

void Ed3eTestBuildAfterLevelLoad() { }
#endif // ED3E_TEST_BUILD

} // namespace devilution
