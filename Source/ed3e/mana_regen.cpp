/**
 * @file mana_regen.cpp
 *
 * ed-3e passive mana regeneration, see mana_regen.hpp.
 */
#include "ed3e/mana_regen.hpp"

#include <algorithm>

#include "engine/backbuffer_state.hpp"
#include "ed3e/build_flags.hpp"
#include "items.h"
#include "player.h"
#include "utils/enum_traits.h"
#include "utils/fixed_point.hpp"
#include "utils/log.hpp"
#include "utils/str_cat.hpp"

namespace devilution {

namespace {

/** @brief Seconds a full pool may take at most; the ceiling in Ed3eManaRegenPerSecond() keeps it. */
constexpr int ManaRegenSeconds = 120;

/** @brief Milliseconds in one regeneration step. */
constexpr uint32_t ManaRegenStepMs = 1000;

} // namespace

int Ed3eManaRegenPerSecond(int maxMana)
{
	if (maxMana <= 0)
		return 0;
	return (maxMana + ManaRegenSeconds - 1) / ManaRegenSeconds;
}

void Ed3eProcessManaRegen(Player &player, uint32_t elapsedMs)
{
	if (player._pMaxMana.raw() <= 0)
		return;
	if (player._pmode == PM_DEATH || player.pDead)
		return;
	if (HasAnyOf(player._pIFlags, ItemSpecialEffect::NoMana))
		return;

	if (player._pMana >= player._pMaxMana) {
		// Nothing to restore - and a full pool does not hand out credit for later.
		player.ed3eManaRegenMs = 0;
		return;
	}

	player.ed3eManaRegenMs += elapsedMs;
	if (player.ed3eManaRegenMs < ManaRegenStepMs)
		return;

	// Round the fractional maximum up: whole() truncates 240.5 to 240 and would need 121 seconds,
	// one second past the promised two minutes. `raw()` has six fractional bits.
	const int maxMana = static_cast<int>((player._pMaxMana.raw() + 63) / 64);
	const int points = Ed3eManaRegenPerSecond(maxMana);
	if (points <= 0)
		return;
	const Fixed26_6 gain = Fixed26_6::fromInt(points);

	bool restored = false;
	while (player.ed3eManaRegenMs >= ManaRegenStepMs && player._pMana < player._pMaxMana) {
		player.ed3eManaRegenMs -= ManaRegenStepMs;
		player._pMana = Fixed26_6::fromRaw(std::min<int32_t>(player._pMana.raw() + gain.raw(), player._pMaxMana.raw()));
		player._pManaBase = Fixed26_6::fromRaw(std::min<int32_t>(player._pManaBase.raw() + gain.raw(), player._pMaxManaBase.raw()));
		restored = true;
	}
	if (restored)
		RedrawComponent(PanelDrawComponent::Mana);
}

#if ED3E_TEST_BUILD
bool Ed3eManaRegenSelfCheck()
{
	bool ok = Ed3eManaRegenPerSecond(0) == 0
	    && Ed3eManaRegenPerSecond(-5) == 0
	    && Ed3eManaRegenPerSecond(1) == 1
	    && Ed3eManaRegenPerSecond(100) == 1
	    && Ed3eManaRegenPerSecond(120) == 1
	    && Ed3eManaRegenPerSecond(121) == 2
	    && Ed3eManaRegenPerSecond(240) == 2
	    && Ed3eManaRegenPerSecond(241) == 3
	    && Ed3eManaRegenPerSecond(960) == 8;

	// A hero with an empty pool and no items, so only the regeneration moves the bar.
	const auto freshHero = [](int maxMana, int mana) {
		Player hero;
		hero._pmode = PM_STAND;
		hero.pDead = false;
		hero._pIFlags = ItemSpecialEffect::None;
		hero._pMaxMana = Fixed26_6::fromInt(maxMana);
		hero._pMaxManaBase = hero._pMaxMana;
		hero._pMana = Fixed26_6::fromInt(mana);
		hero._pManaBase = hero._pMana;
		return hero;
	};

	// 240 points at 2 per second: still 2 short one second before the two minutes are up, full
	// exactly at 120 seconds.
	Player refill = freshHero(240, 0);
	for (int tick = 0; tick < 20 * 119; tick++)
		Ed3eProcessManaRegen(refill, 50);
	const bool notYet = refill._pMana == 238;
	for (int tick = 0; tick < 20; tick++)
		Ed3eProcessManaRegen(refill, 50);
	const bool full = refill._pMana == 240 && refill._pManaBase == 240;

	// 100 points only regain 1 per second (ceil), so that pool is full after 100 seconds.
	Player small = freshHero(100, 0);
	for (int tick = 0; tick < 20 * 99; tick++)
		Ed3eProcessManaRegen(small, 50);
	const bool smallNotYet = small._pMana == 99;
	for (int tick = 0; tick < 20; tick++)
		Ed3eProcessManaRegen(small, 50);
	const bool smallFull = small._pMana == 100;

	// A fractional pool is clamped to its maximum instead of overshooting it.
	Player fractional = freshHero(100, 0);
	fractional._pMaxMana = Fixed26_6::fromRaw(Fixed26_6::fromInt(100).raw() + 32); // 100.5
	fractional._pMaxManaBase = fractional._pMaxMana;
	for (int tick = 0; tick < 20 * 110; tick++)
		Ed3eProcessManaRegen(fractional, 50);
	const bool clamped = fractional._pMana == fractional._pMaxMana;

	// The guards: no mana when an item takes it away, and none for a dead hero.
	Player noManaHero = freshHero(240, 0);
	noManaHero._pIFlags = ItemSpecialEffect::NoMana;
	for (int tick = 0; tick < 20 * 60; tick++)
		Ed3eProcessManaRegen(noManaHero, 50);
	const bool noManaBlocked = noManaHero._pMana == 0;

	Player deadHero = freshHero(240, 0);
	deadHero._pmode = PM_DEATH;
	for (int tick = 0; tick < 20 * 60; tick++)
		Ed3eProcessManaRegen(deadHero, 50);
	const bool deadBlocked = deadHero._pMana == 0;

	// The fractional maximum is rounded up: 240.5 regenerates 3 per second, not 2 (which would take
	// 121 seconds).
	Player fractionalCeilHero = freshHero(240, 0);
	fractionalCeilHero._pMaxMana = Fixed26_6::fromRaw(Fixed26_6::fromInt(240).raw() + 32);
	fractionalCeilHero._pMaxManaBase = fractionalCeilHero._pMaxMana;
	Ed3eProcessManaRegen(fractionalCeilHero, 1000);
	const bool fractionalCeil = fractionalCeilHero._pMana == 3;

	const bool refillOk = notYet && full && smallNotYet && smallFull && clamped && fractionalCeil && noManaBlocked && deadBlocked;
	ok = ok && refillOk;
	LogInfo(StrCat("ed3e self-check: ", ok ? "PASS" : "FAIL",
	    " mana regeneration (per second ", Ed3eManaRegenPerSecond(240), " for 240, 2 short at 119 s ",
	    notYet ? 1 : 0, ", full at 120 s ", full ? 1 : 0, ", 100 points full at 100 s ", smallFull ? 1 : 0,
	    ", fractional clamped ", clamped ? 1 : 0, ", fractional rounded up ", fractionalCeil ? 1 : 0,
	    ", no mana item blocks ", noManaBlocked ? 1 : 0, ", death blocks ", deadBlocked ? 1 : 0, ")"));
	return ok;
}
#endif // ED3E_TEST_BUILD

} // namespace devilution
