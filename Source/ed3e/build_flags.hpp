#pragma once

namespace devilution {

/**
 * @brief ed-3e: enables the test-only helpers.
 *
 * While this is true the game
 *  - keeps its saves and settings in a separate folder (`devxmods/ed3e_test`), so a test
 *    never touches the real save,
 *  - lets F9 warp the player to Diablo's level with an invincible character and a weakened
 *    Diablo, and F10 kill him outright (see ed3e/test_build.cpp).
 *
 * Never ship a build with this enabled.
 */
constexpr bool Ed3eTestBuild = false;

} // namespace devilution
