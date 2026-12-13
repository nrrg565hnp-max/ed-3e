/**
 * @file map_dump.cpp
 *
 * ed-3e: writes the current level into a binary file for offline rendering, see map_dump.hpp.
 */

#include "ed3e/map_dump.hpp"

#include "ed3e/build_flags.hpp"

#if ED3E_TEST_BUILD

#include <cstdio>
#include <cstring>

#include "engine/load_file.hpp"
#include "levels/dun_tile_data.hpp"
#include "levels/gendung.h"
#include "levels/gendung_defs.hpp"
#include "monster.h"
#include "objects.h"
#include "player.h"
#include "utils/log.hpp"
#include "utils/paths.h"
#include "utils/str_cat.hpp"

namespace devilution {

namespace {

constexpr char MapDumpMagic[8] = { 'E', 'D', '3', 'E', 'M', 'A', 'P', '3' };
constexpr uint32_t MapDumpVersion = 3;

/** @brief Little endian writer over a growing buffer. */
class DumpWriter {
public:
	void Write(const void *data, size_t size)
	{
		const auto *bytes = static_cast<const uint8_t *>(data);
		buffer.insert(buffer.end(), bytes, bytes + size);
	}

	template <typename T>
	void WriteValue(T value)
	{
		Write(&value, sizeof(T));
	}

	void WriteString(const char *text, size_t maxLength)
	{
		const size_t length = std::strlen(text);
		const uint16_t stored = static_cast<uint16_t>(length < maxLength ? length : maxLength - 1);
		WriteValue(stored);
		Write(text, stored);
	}

	std::vector<uint8_t> buffer;
};

} // namespace

void Ed3eDumpMap(const char *reason)
{
	DumpWriter out;
	out.Write(MapDumpMagic, sizeof(MapDumpMagic));
	out.WriteValue(MapDumpVersion);

	// Level identity.
	out.WriteValue(static_cast<uint8_t>(leveltype));
	out.WriteValue(static_cast<uint8_t>(setlevel ? 1 : 0));
	out.WriteValue(static_cast<int16_t>(setlvlnum));
	out.WriteValue(static_cast<int16_t>(currlevel));
	out.WriteValue(static_cast<int16_t>(MAXDUNX));
	out.WriteValue(static_cast<int16_t>(MAXDUNY));
	// Bounds of the generated level area; everything outside is leftover data.
	out.WriteValue(static_cast<int16_t>(dminPosition.x));
	out.WriteValue(static_cast<int16_t>(dminPosition.y));
	out.WriteValue(static_cast<int16_t>(dmaxPosition.x));
	out.WriteValue(static_cast<int16_t>(dmaxPosition.y));

	// Player.
	if (MyPlayer != nullptr) {
		out.WriteValue(static_cast<int16_t>(MyPlayer->position.tile.x));
		out.WriteValue(static_cast<int16_t>(MyPlayer->position.tile.y));
		out.WriteValue(static_cast<int16_t>(MyPlayer->_pdir));
	} else {
		out.WriteValue(static_cast<int16_t>(0));
		out.WriteValue(static_cast<int16_t>(0));
		out.WriteValue(static_cast<int16_t>(0));
	}

	// Tile layers.
	for (int x = 0; x < MAXDUNX; x++)
		for (int y = 0; y < MAXDUNY; y++)
			out.WriteValue(dPiece[x][y]);
	for (int x = 0; x < MAXDUNX; x++)
		for (int y = 0; y < MAXDUNY; y++)
			out.WriteValue(dObject[x][y]);
	for (int x = 0; x < MAXDUNX; x++)
		for (int y = 0; y < MAXDUNY; y++)
			out.WriteValue(dSpecial[x][y]);
	for (int x = 0; x < MAXDUNX; x++)
		for (int y = 0; y < MAXDUNY; y++)
			out.WriteValue(dTransVal[x][y]);

	// Active objects with the animation state that decides which sprite is drawn.
	out.WriteValue(static_cast<uint32_t>(ActiveObjectCount));
	for (int i = 0; i < ActiveObjectCount; i++) {
		const Object &object = Objects[ActiveObjects[i]];
		out.WriteValue(static_cast<int16_t>(object._otype));
		out.WriteValue(static_cast<int16_t>(object.position.x));
		out.WriteValue(static_cast<int16_t>(object.position.y));
		out.WriteValue(static_cast<uint16_t>(object._oAnimFrame));
		out.WriteValue(static_cast<uint16_t>(object._oAnimWidth));
		out.WriteValue(static_cast<uint8_t>(object._oVar1 > 0 ? 1 : 0));
	}

	// Monsters.
	out.WriteValue(static_cast<uint32_t>(ActiveMonsterCount));
	for (int i = 0; i < ActiveMonsterCount; i++) {
		const Monster &monster = Monsters[ActiveMonsters[i]];
		out.WriteValue(static_cast<int16_t>(monster.type().type));
		out.WriteValue(static_cast<int16_t>(monster.position.tile.x));
		out.WriteValue(static_cast<int16_t>(monster.position.tile.y));
		out.WriteValue(static_cast<int16_t>(monster.hitPoints.whole()));
		out.WriteValue(static_cast<uint8_t>(monster.mode));
	}

	const std::string path = StrCat(paths::PrefPath(), "mapdump.bin");
	if (FILE *file = OpenFile(path.c_str(), "wb"); file != nullptr) {
		std::fwrite(out.buffer.data(), 1, out.buffer.size(), file);
		std::fclose(file);
		LogInfo(StrCat("ed3e: map dump (", reason, ") written to ", path, " (", out.buffer.size(), " bytes, ",
		    ActiveObjectCount, " objects, ", ActiveMonsterCount, " monsters)"));
	} else {
		LogError(StrCat("ed3e: cannot write the map dump to ", path));
	}
}

} // namespace devilution

#endif // ED3E_TEST_BUILD
