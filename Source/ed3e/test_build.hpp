#pragma once

#include <cstdint>

namespace devilution {

/**
 * @brief ed-3e test build: handles the test-only keys.
 *
 * F9 warps the player to Diablo's level, F10 kills him outright. Does nothing at all
 * unless ed3e/build_flags.hpp has `Ed3eTestBuild` set to true.
 *
 * @return true when the key was consumed by the test build.
 */
bool Ed3eTestBuildHandleKey(uint32_t vkey);

/** @brief ed-3e test build: prepares Diablo once his level is loaded. */
void Ed3eTestBuildTick();

/** @brief ed-3e test build: dumps the freshly loaded level to mapdump.bin. */
void Ed3eTestBuildAfterLevelLoad();

} // namespace devilution
