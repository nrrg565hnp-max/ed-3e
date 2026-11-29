#pragma once

namespace devilution {

struct Surface;

/** @brief ed-3e: 60 second countdown that starts when Diablo dies (Diablo II style). */
void Ed3eStartEndingCountdown();

/** @brief Advances the countdown; forces the ending once it expires. */
void Ed3eEndingCountdownTick();

/** @brief Draws the red countdown timer. */
void Ed3eDrawEndingCountdown(const Surface &out);

bool IsEd3eEndingCountdownActive();

} // namespace devilution
