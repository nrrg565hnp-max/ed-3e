#pragma once

#include <cstdint>

namespace devilution {

/**
 * @brief ed-3e difficulty selection, shown after the hero has been chosen.
 *
 * Lists the difficulties that have been unlocked (normal is always available,
 * nightmare and hell unlock when Diablo has been defeated in the previous one).
 *
 * @param selected Receives the chosen difficulty index.
 * @return false when the player cancelled the dialog.
 */
bool Ed3eSelectDifficulty(uint8_t &selected);

} // namespace devilution
