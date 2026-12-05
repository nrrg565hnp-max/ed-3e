/**
 * @file ending.cpp
 *
 * ed-3e ending sequence: once Diablo dies the game keeps running for sixty
 * seconds (with a red countdown on screen), then the ending cinematic starts.
 */
#include "ed3e/ending.hpp"
#include "utils/log.hpp"
#include "utils/str_cat.hpp"
#include "ed3e/titles.hpp"

#ifdef USE_SDL3
#include <SDL3/SDL_timer.h>
#else
#include <SDL.h>
#endif

#include <algorithm>
#include <string>

#include "DiabloUI/ui_flags.hpp"
#include "diablo.h"
#include "ed3e/progress.hpp"
#include "engine/render/text_render.hpp"
#include "engine/surface.hpp"
#include "gmenu.h"
#include "levels/dun_tile_data.hpp"
#include "monster.h"
#include "pfile.h"
#include "qol/stash.h"
#include "utils/format.hpp"

namespace devilution {

namespace {

constexpr Uint32 CountdownLengthMs = 60 * 1000;
/**
 * @brief Longest gap between two ticks that still counts as game time.
 *
 * The countdown follows the game clock, not the wall clock (pausing the game pauses it), so a
 * long gap - a hitch, a paused menu that does not tick, ... - must not be counted at once.
 */
constexpr Uint32 MaxCountdownDeltaMs = 250;

bool CountdownActive;
/** @brief Game time (milliseconds) the countdown has been running for. */
Uint32 CountdownElapsedMs;
/** @brief Timestamp of the last tick, used to measure the elapsed game time. */
Uint32 CountdownLastTickMs;

} // namespace

bool IsEd3eEndingCountdownActive()
{
	return CountdownActive;
}

void Ed3eResetEndingCountdown()
{
	CountdownActive = false;
	CountdownElapsedMs = 0;
}

void Ed3eStartEndingCountdown()
{
	if (CountdownActive || gbIsSpawn)
		return;

	CountdownActive = true;
	CountdownElapsedMs = 0;
	CountdownLastTickMs = SDL_GetTicks();
	// ed-3e: the sixty seconds are free time before the ending. The Diablo death sequence
	// freezes the player (DiabloDeath() sets gbProcessPlayers = false) and pans the view onto
	// Diablo, so both are undone here: the player gets control back and the view returns to
	// the player. Without this the countdown could only be watched.
	gbProcessPlayers = true;
	if (MyPlayer != nullptr)
		ViewPosition = MyPlayer->position.tile;
	// The difficulty is completed as soon as Diablo falls.
	Ed3eProgress[Ed3eActiveDifficulty].completed = 1;
	if (MyPlayer != nullptr) {
		Ed3eRaiseTitleRank(*MyPlayer);
		Ed3eAnnounceTitle(*MyPlayer);
	}
	LogInfo(StrCat("ed3e: Diablo killed on difficulty ", static_cast<int>(Ed3eActiveDifficulty), ", kill level ", static_cast<int>(MyPlayer != nullptr ? MyPlayer->pDiabloKillLevel : 0)));
	// ed-3e: the title is derived from these flags, so keep the engine value in sync too.
}

void Ed3eEndingCountdownTick()
{
	if (!CountdownActive || !gbRunGame)
		return;

	const Uint32 now = SDL_GetTicks();
	const Uint32 delta = std::min(now - CountdownLastTickMs, MaxCountdownDeltaMs);
	CountdownLastTickMs = now;
	// ed-3e: the countdown is game time. A paused game (menu open, window not focused, ...)
	// must not run it down while the player can not act.
	if (PauseMode == 0 && !gmenu_is_active())
		CountdownElapsedMs += delta;

	if (CountdownElapsedMs < CountdownLengthMs)
		return;

	CountdownActive = false;
	// Persist the finished game before the cinematic takes over.
	pfile_write_hero(/*writeGameData=*/true);
	sfile_write_stash();
	PrepDoEnding();
}

void Ed3eDrawEndingCountdown(const Surface &out)
{
	if (!CountdownActive)
		return;

	const Uint32 remaining = CountdownElapsedMs >= CountdownLengthMs ? 0 : CountdownLengthMs - CountdownElapsedMs;
	const std::string text = StrCat(remaining / 1000 + 1);

	const TextRenderOptions options {
		.flags = UiFlags::FontSize42 | UiFlags::ColorRed | UiFlags::AlignCenter,
		.spacing = 2,
	};
	DrawString(out, text, { 0, 10 }, options);
}

} // namespace devilution
