/**
 * @file hf_icons.cpp
 *
 * ed-3e: reads the two spell icon sheets from the player's own hellfire.mpq, see hf_icons.hpp.
 */
#include "ed3e/hf_icons.hpp"

#include <algorithm>
#include <expected>
#include <memory>
#include <string>
#include <vector>

#include "mpq/mpq_reader.hpp"
#include "utils/cel_to_clx.hpp"
#include "utils/file_util.h"
#include "utils/log.hpp"
#include "utils/paths.h"
#include "utils/str_cat.hpp"

namespace devilution {

namespace {

/** @brief The two files the mod needs from hellfire.mpq. */
constexpr const char *LargeIconSheet = "data\\spelicon.cel";
constexpr const char *SmallIconSheet = "data\\spelli2.cel";

std::optional<MpqArchive> HellfireArchive;
bool HellfireArchiveTried;

/** @brief The directories the game looks for its MPQ archives in (base path, prefs, config). */
std::vector<std::string> SearchPaths()
{
	std::vector<std::string> paths { paths::BasePath(), paths::PrefPath(), paths::ConfigPath() };
	paths.erase(std::unique(paths.begin(), paths.end()), paths.end());
	return paths;
}

MpqArchive *GetHellfireArchive()
{
	if (!HellfireArchiveTried) {
		HellfireArchiveTried = true;
		for (const std::string &dir : SearchPaths()) {
			const std::string path = StrCat(dir, "hellfire.mpq");
			if (!FileExists(path))
				continue;
			std::expected<MpqArchive, std::string> archive = MpqArchive::Open(path.c_str());
			if (!archive.has_value()) {
				LogError(StrCat("ed-3e: cannot open ", path, ": ", archive.error()));
				continue;
			}
			HellfireArchive = *std::move(archive);
			LogInfo(StrCat("ed-3e: spell icons come from ", path));
			break;
		}
		if (!HellfireArchive.has_value())
			LogError("ed-3e: hellfire.mpq not found, the spell icon sheets are missing");
	}
	if (!HellfireArchive.has_value())
		return nullptr;
	return &*HellfireArchive;
}

} // namespace

bool Ed3eHellfireIconsAvailable()
{
	MpqArchive *archive = GetHellfireArchive();
	if (archive == nullptr)
		return false;
	if (!archive->HasFile(LargeIconSheet) || !archive->HasFile(SmallIconSheet)) {
		LogError("ed-3e: hellfire.mpq does not hold the spell icon sheets");
		return false;
	}
	return true;
}

std::optional<OwnedClxSpriteList> Ed3eLoadHellfireIconSheet(const char *name, uint16_t width)
{
	MpqArchive *archive = GetHellfireArchive();
	if (archive == nullptr)
		return std::nullopt;

	std::size_t size = 0;
	int32_t error = 0;
	std::unique_ptr<std::byte[]> bytes = archive->ReadFile(name, size, error);
	if (bytes == nullptr || size == 0) {
		LogError(StrCat("ed-3e: cannot read ", name, " from hellfire.mpq (error ", error, ")"));
		return std::nullopt;
	}
	return std::move(CelToClx(reinterpret_cast<const uint8_t *>(bytes.get()), size, PointerOrValue<uint16_t>(width))).list();
}

} // namespace devilution
