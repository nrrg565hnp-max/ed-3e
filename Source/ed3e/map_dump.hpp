/**
 * @file map_dump.hpp
 *
 * ed-3e: dumps the current level into a binary file so it can be rendered offline.
 */

#pragma once

namespace devilution {

/**
 * @brief Writes the current level (tiles, objects, monsters, player) to `mapdump.bin` next to the saves.
 *
 * The file is read by `tools/render_mapdump.py`, which renders it with the real tileset and object
 * artwork. Test builds only - the release build calls a no-op stub.
 *
 * @param reason Short tag written into the log, e.g. "manual" or "level".
 */
void Ed3eDumpMap(const char *reason);

} // namespace devilution
