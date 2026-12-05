#pragma once

namespace devilution {

struct Surface;

/** @brief ed-3e: 60 second countdown that starts when Diablo dies (Diablo II style). */
void Ed3eStartEndingCountdown();

/**
 * @brief Clears the countdown state.
 *
 * The countdown lives outside the game state, so leaving a run in the middle of it (ESC, quit,
 * death) left it running for the next game. Every game start clears it.
 */
void Ed3eResetEndingCountdown();

/** @brief Advances the countdown; forces the ending once it expires. */
void Ed3eEndingCountdownTick();

/** @brief Draws the red countdown timer. */
void Ed3eDrawEndingCountdown(const Surface &out);

bool IsEd3eEndingCountdownActive();

} // namespace devilution
