/**
 * @file ending.cpp
 *
 * ed-3e ending sequence: once Diablo dies the game keeps running for sixty
 * seconds (with a red countdown on screen), then the ending cinematic starts.
 */
#include "ed3e/ending.hpp"

#ifdef USE_SDL3
#include <SDL3/SDL_timer.h>
#else
#include <SDL.h>
#endif

#include <string>

#include "DiabloUI/ui_flags.hpp"
#include "diablo.h"
#include "ed3e/progress.hpp"
#include "engine/render/text_render.hpp"
#include "engine/surface.hpp"
#include "levels/dun_tile_data.hpp"
#include "monster.h"
#include "pfile.h"
#include "qol/stash.h"
#include "utils/format.hpp"

namespace devilution {

namespace {

constexpr Uint32 CountdownLengthMs = 60 * 1000;

bool CountdownActive;
Uint32 CountdownStartedAt;

} // namespace

bool IsEd3eEndingCountdownActive()
{
	return CountdownActive;
}

void Ed3eStartEndingCountdown()
{
	if (CountdownActive || gbIsSpawn)
		return;

	CountdownActive = true;
	CountdownStartedAt = SDL_GetTicks();
	// ed-3e: the sixty seconds are free time before the ending. The Diablo death sequence
	// freezes the player (DiabloDeath() sets gbProcessPlayers = false) and pans the view onto
	// Diablo, so both are undone here: the player gets control back and the view returns to
	// the player. Without this the countdown could only be watched.
	gbProcessPlayers = true;
	if (MyPlayer != nullptr)
		ViewPosition = MyPlayer->position.tile;
	// The difficulty is completed as soon as Diablo falls.
	Ed3eProgress[Ed3eActiveDifficulty].completed = 1;
}

void Ed3eEndingCountdownTick()
{
	if (!CountdownActive)
		return;

	if (SDL_GetTicks() - CountdownStartedAt < CountdownLengthMs)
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

	const Uint32 elapsed = SDL_GetTicks() - CountdownStartedAt;
	const Uint32 remaining = elapsed >= CountdownLengthMs ? 0 : CountdownLengthMs - elapsed;
	const std::string text = StrCat(remaining / 1000 + 1);

	const TextRenderOptions options {
		.flags = UiFlags::FontSize42 | UiFlags::ColorRed | UiFlags::AlignCenter,
		.spacing = 2,
	};
	DrawString(out, text, { 0, 10 }, options);
}

} // namespace devilution
