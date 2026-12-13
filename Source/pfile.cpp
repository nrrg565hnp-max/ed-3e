/**
 * @file pfile.cpp
 *
 * Implementation of the save game encoding functionality.
 */
#include "pfile.h"
#include "ed3e/progress.hpp"
#include "ed3e/titles.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <ankerl/unordered_dense.h>

#ifdef USE_SDL3
#include <SDL3/SDL_iostream.h>
#include <SDL3/SDL_timer.h>
#else
#include <SDL.h>
#endif

#include "appfat.h"
#include "codec.h"
#include "engine/load_file.hpp"
#include "engine/render/primitive_render.hpp"
#include "game_mode.hpp"
#include "loadsave.h"
#include "menu.h"
#include "mods/mod_identity.h"
#include "mpq/mpq_common.hpp"
#include "pack.h"
#include "qol/stash.h"
#include "tables/playerdat.hpp"
#include "utils/endian_read.hpp"
#include "utils/endian_swap.hpp"
#include "utils/file_util.h"
#include "utils/language.h"
#include "utils/parse_int.hpp"
#include "utils/paths.h"
#include "utils/sdl_compat.h"
#include "utils/stdcompat/filesystem.hpp"
#include "utils/str_cat.hpp"
#include "utils/str_split.hpp"
#include "utils/utf8.hpp"

#ifdef UNPACKED_SAVES
#include "utils/file_util.h"
#else
#include "mpq/mpq_reader.hpp"
#endif

#ifdef __EMSCRIPTEN__
#include <emscripten.h>
#endif

namespace devilution {

// ed-3e: save passwords are intentionally different from DevilutionX/Diablo so
// that neither build can read the other's save files.
#define PASSWORD_SPAWN_SINGLE "e3spwnsg"
#define PASSWORD_SPAWN_MULTI "e3spwnml"
#define PASSWORD_SINGLE "e3snglng"
#define PASSWORD_MULTI "e3multpl"

bool gbValidSaveFile;

/** @brief Drop the level files carried over from the previous session on the next save. */
bool Ed3eDropStaleLevelFiles = false;

namespace {

/** List of character names for the character selection screen. */
char hero_names[MAX_CHARACTERS][PlayerNameLength];

// Effective save-file extension token (no leading dot). Defaults to "sv"; an active mod may
// override the save namespace by declaring `saveExtension` in its manifest.
std::string_view GetSaveExtension()
{
	const std::string_view modExtension = GetActiveModSaveExtension();
	return modExtension.empty() ? std::string_view("e3s") : modExtension;
}

std::string GetSavePath(uint32_t saveNum, std::string_view savePrefix = {})
{
	const std::string_view ext = GetSaveExtension();
	// ed-3e: single player and multiplayer share the same save file.
	return StrCat(paths::PrefPath(), savePrefix,
	    gbIsSpawn ? "spawn_" : "single_",
	    saveNum,
#ifdef UNPACKED_SAVES
	    "_", ext, DIRECTORY_SEPARATOR_STR
#else
	    ".", ext
#endif
	);
}

std::string GetStashSavePath()
{
	const std::string_view ext = GetSaveExtension();
	return StrCat(paths::PrefPath(),
	    gbIsSpawn ? "stash_spawn" : "stash",
#ifdef UNPACKED_SAVES
	    "_", ext, DIRECTORY_SEPARATOR_STR
#else
	    ".", ext
#endif
	);
}

bool GetSaveNames(uint8_t index, std::string_view prefix, char *out)
{
	char suf;
	if (index < giNumberOfLevels)
		suf = 'l';
	else if (index < giNumberOfLevels * 2) {
		index -= giNumberOfLevels;
		suf = 's';
	} else {
		return false;
	}

	*BufCopy(out, prefix, std::string_view(&suf, 1), LeftPad(index, 2, '0')) = '\0';
	return true;
}

bool GetPermSaveNames(uint8_t dwIndex, char *szPerm)
{
	return GetSaveNames(dwIndex, "perm", szPerm);
}

bool GetTempSaveNames(uint8_t dwIndex, char *szTemp)
{
	return GetSaveNames(dwIndex, "temp", szTemp);
}

void RenameTempToPerm(SaveWriter &saveWriter)
{
	char szTemp[MaxMpqPathSize];
	char szPerm[MaxMpqPathSize];

	uint32_t dwIndex = 0;
	while (GetTempSaveNames(dwIndex, szTemp)) {
		[[maybe_unused]] const bool result = GetPermSaveNames(dwIndex, szPerm); // DO NOT PUT DIRECTLY INTO ASSERT!
		assert(result);
		dwIndex++;
		if (saveWriter.HasFile(szTemp)) {
			if (saveWriter.HasFile(szPerm))
				saveWriter.RemoveHashEntry(szPerm);
			saveWriter.RenameFile(szTemp, szPerm);
		}
	}
	assert(!GetPermSaveNames(dwIndex, szPerm));
}

bool ReadHero(SaveReader &archive, PlayerPack *pPack)
{
	size_t read;

	auto buf = ReadArchive(archive, "hero", &read);
	if (buf == nullptr)
		return false;

	// ed-3e: the record grew twice - the two hands of the second weapon set and the four attributes
	// plus the stat point pool (8 -> 16 bit). Every size ever written is accepted and converted, so
	// old saves keep loading.
	constexpr size_t AltHandsSize = 2 * sizeof(ItemPack);
	// Bytes the four attributes and the stat point pool gained by becoming 16 bit.
	constexpr size_t LegacyDelta = 5 * (sizeof(uint16_t) - sizeof(uint8_t));
	constexpr size_t LegacySize = sizeof(*pPack) - LegacyDelta;
	static_assert(sizeof(PlayerPack) > AltHandsSize + LegacyDelta);

	const bool isCurrent = read == sizeof(*pPack);
	const bool hasAltHands = read == LegacySize;
	const bool lacksAltHands = read == LegacySize - AltHandsSize;
	if (!isCurrent && !hasAltHands && !lacksAltHands)
		return false;

	memset(pPack, 0, sizeof(*pPack));

	if (isCurrent) {
		memcpy(pPack, buf.get(), read);
		return true;
	}

	// Convert a record written while the attributes and the stat point pool were still single
	// bytes: everything up to the attributes is byte identical, the five values are widened and
	// the tail moves up by LegacyDelta bytes (the struct is packed, so it is a straight shift).
	const auto *src = reinterpret_cast<const uint8_t *>(buf.get());
	auto *dst = reinterpret_cast<uint8_t *>(pPack);
	constexpr size_t AttributeOffset = offsetof(PlayerPack, pBaseStr);
	constexpr size_t LegacyLevelOffset = AttributeOffset + 4;
	constexpr size_t LegacyPointsOffset = AttributeOffset + 5;
	constexpr size_t LegacyTailOffset = AttributeOffset + 6;
	static_assert(offsetof(PlayerPack, pLevel) == AttributeOffset + 8);
	static_assert(offsetof(PlayerPack, pStatPts) == AttributeOffset + 9);
	static_assert(offsetof(PlayerPack, pExperience) == AttributeOffset + 11);

	memcpy(dst, src, AttributeOffset);
	for (size_t i = 0; i < 4; i++) {
		const uint16_t value = src[AttributeOffset + i];
		memcpy(dst + AttributeOffset + i * sizeof(uint16_t), &value, sizeof(value));
	}
	dst[AttributeOffset + 8] = src[LegacyLevelOffset];
	const uint16_t points = src[LegacyPointsOffset];
	memcpy(dst + AttributeOffset + 9, &points, sizeof(points));
	memcpy(dst + AttributeOffset + 11, src + LegacyTailOffset, read - LegacyTailOffset);

	if (lacksAltHands) {
		// The tail of an older record has no weapon set. A zeroed ItemPack would unpack as a
		// gold pile (item index 0), so both slots are marked as empty explicitly.
		for (ItemPack &item : pPack->altHands)
			item.idx = 0xFFFF;
	}
	return true;
}

void EncodeHero(SaveWriter &saveWriter, const PlayerPack *pack)
{
	const size_t packedLen = codec_get_encoded_len(sizeof(*pack));
	const std::unique_ptr<std::byte[]> packed { new std::byte[packedLen] };

	memcpy(packed.get(), pack, sizeof(*pack));
	codec_encode(packed.get(), sizeof(*pack), packedLen, pfile_get_password());
	saveWriter.WriteFile("hero", packed.get(), packedLen);
}

SaveWriter GetSaveWriter(uint32_t saveNum, bool carryForward = true)
{
	return SaveWriter(GetSavePath(saveNum), carryForward);
}

SaveWriter GetStashWriter()
{
	// ed-3e: rewritten from scratch, see sfile_write_stash().
	return SaveWriter(GetStashSavePath(), /*carryForward=*/false);
}

#ifndef DISABLE_DEMOMODE
void CopySaveFile(uint32_t saveNum, std::string targetPath)
{
	const std::string savePath = GetSavePath(saveNum);
#if defined(UNPACKED_SAVES)
#ifdef DVL_NO_FILESYSTEM
#error "UNPACKED_SAVES requires either DISABLE_DEMOMODE or C++17 <filesystem>"
#endif
	if (!targetPath.empty()) {
		CreateDir(targetPath.c_str());
	}
	for (const std::filesystem::directory_entry &entry : std::filesystem::directory_iterator(savePath)) {
		CopyFileOverwrite(entry.path().string().c_str(), (targetPath + entry.path().filename().string()).c_str());
	}
#else
	CopyFileOverwrite(savePath.c_str(), targetPath.c_str());
#endif
}
#endif

void Game2UiPlayer(const Player &player, _uiheroinfo *heroinfo, bool bHasSaveFile)
{
	CopyUtf8(heroinfo->name, player._pName, sizeof(heroinfo->name));
	heroinfo->level = player.getCharacterLevel();
	heroinfo->heroclass = player._pClass;
	heroinfo->strength = player._pStrength;
	heroinfo->magic = player._pMagic;
	heroinfo->dexterity = player._pDexterity;
	heroinfo->vitality = player._pVitality;
	heroinfo->hassaved = bHasSaveFile;
	heroinfo->herorank = player.pDiabloKillLevel;
	heroinfo->spawned = gbIsSpawn;
	// ed-3e: the hero selection screen has to know whether a hero is an expert one and
	// whether it already died.
	heroinfo->hardcore = player.pHardcore;
	heroinfo->dead = player.pDead;
	// ed-3e: and whether the hero has the expansion content (mercenary, gems, sockets, cow level).
	heroinfo->expansion = player.pExpansion;
}

bool GetFileName(uint8_t lvl, char *dst)
{
	if (gbIsMultiplayer) {
		if (lvl != 0)
			return false;
		memcpy(dst, "hero", 5);
		return true;
	}
	if (GetPermSaveNames(lvl, dst)) {
		return true;
	}
	if (lvl == giNumberOfLevels * 2) {
		memcpy(dst, "game", 5);
		return true;
	}
	if (lvl == giNumberOfLevels * 2 + 1) {
		memcpy(dst, "hero", 5);
		return true;
	}
	return false;
}

bool ArchiveContainsGame(SaveReader &hsArchive)
{
	if (gbIsMultiplayer)
		return false;

	auto gameData = ReadArchive(hsArchive, "game");
	if (gameData == nullptr)
		return false;

	const uint32_t hdr = LoadLE32(gameData.get());

	return IsHeaderValid(hdr);
}

std::optional<SaveReader> CreateSaveReader(std::string &&path)
{
#ifdef UNPACKED_SAVES
	if (!FileExists(path))
		return std::nullopt;
	return SaveReader(std::move(path));
#else
	std::expected<MpqArchive, std::string> opened = MpqArchive::Open(path.c_str());
	if (!opened.has_value()) return std::nullopt;
	return std::move(*opened);
#endif
}

#ifndef DISABLE_DEMOMODE
struct CompareInfo {
	std::unique_ptr<std::byte[]> &data;
	size_t currentPosition;
	size_t size;
	bool isTownLevel;
	bool dataExists;
};

struct CompareCounter {
	int reference;
	int actual;
	[[nodiscard]] int max() const
	{
		return std::max(reference, actual);
	}
	void checkIfDataExists(int count, CompareInfo &compareInfoReference, CompareInfo &compareInfoActual) const
	{
		if (reference == count)
			compareInfoReference.dataExists = false;
		if (actual == count)
			compareInfoActual.dataExists = false;
	}
};

inline bool string_ends_with(std::string_view value, std::string_view suffix)
{
	if (suffix.size() > value.size())
		return false;
	return std::equal(suffix.rbegin(), suffix.rend(), value.rbegin());
}

void CreateDetailDiffs(std::string_view prefix, std::string_view memoryMapFile, CompareInfo &compareInfoReference, CompareInfo &compareInfoActual, ankerl::unordered_dense::segmented_map<std::string, size_t> &foundDiffs)
{
	// Note: Detail diffs are currently only supported in unit tests
	const std::string memoryMapFileAssetName = StrCat(paths::BasePath(), "/test/fixtures/memory_map/", memoryMapFile, ".txt");

	SDL_IOStream *handle = SDL_IOFromFile(memoryMapFileAssetName.c_str(), "r");
	if (handle == nullptr) {
		app_fatal(StrCat("MemoryMapFile ", memoryMapFile, " is missing"));
		return;
	}

	const auto readBytes = static_cast<size_t>(SDL_GetIOSize(handle));
	const std::unique_ptr<std::byte[]> memoryMapFileData { new std::byte[readBytes] };
	SDL_ReadIO(handle, memoryMapFileData.get(), readBytes);
	SDL_CloseIO(handle);

	const std::string_view buffer(reinterpret_cast<const char *>(memoryMapFileData.get()), readBytes);

	ankerl::unordered_dense::segmented_map<std::string, CompareCounter> counter;

	auto getCounter = [&](const std::string &counterAsString) {
		auto it = counter.find(counterAsString);
		if (it != counter.end())
			return it->second;
		const ParseIntResult<int> countFromMapFile = ParseInt<int>(counterAsString);
		if (!countFromMapFile.has_value())
			app_fatal(StrCat("Failed to parse ", counterAsString, " as int"));
		return CompareCounter { countFromMapFile.value(), countFromMapFile.value() };
	};
	auto addDiff = [&](const std::string &diffKey) {
		auto it = foundDiffs.find(diffKey);
		if (it == foundDiffs.end()) {
			foundDiffs.insert_or_assign(diffKey, 1);
		} else {
			foundDiffs.insert_or_assign(diffKey, it->second + 1);
		}
	};

	auto compareBytes = [&](size_t countBytes) {
		if (compareInfoReference.dataExists && compareInfoReference.currentPosition + countBytes > compareInfoReference.size)
			app_fatal(StrCat("Comparison failed. Not enough bytes in reference to compare. Location: ", prefix));
		if (compareInfoActual.dataExists && compareInfoActual.currentPosition + countBytes > compareInfoActual.size)
			app_fatal(StrCat("Comparison failed. Not enough bytes in actual to compare. Location: ", prefix));
		bool result = true;
		if (compareInfoReference.dataExists && compareInfoActual.dataExists)
			result = memcmp(compareInfoReference.data.get() + compareInfoReference.currentPosition, compareInfoActual.data.get() + compareInfoActual.currentPosition, countBytes) == 0;
		if (compareInfoReference.dataExists)
			compareInfoReference.currentPosition += countBytes;
		if (compareInfoActual.dataExists)
			compareInfoActual.currentPosition += countBytes;
		return result;
	};

	auto read32BitInt = [&](CompareInfo &compareInfo, bool useLE) {
		int32_t value = 0;
		if (!compareInfo.dataExists)
			return value;
		if (compareInfo.currentPosition + sizeof(value) > compareInfo.size)
			app_fatal("read32BitInt failed. Too less bytes to read.");
		memcpy(&value, compareInfo.data.get() + compareInfo.currentPosition, sizeof(value));
		if (useLE)
			value = Swap32LE(value);
		else
			value = Swap32BE(value);
		return value;
	};

	for (std::string_view line : SplitByChar(buffer, '\n')) {
		if (!line.empty() && line.back() == '\r')
			line.remove_suffix(1);
		if (line.empty())
			continue;
		const auto tokens = SplitByChar(line, ' ');
		auto it = tokens.begin();
		const auto end = tokens.end();
		if (it == end)
			continue;

		std::string_view command = *it;

		const bool dataExistsReference = compareInfoReference.dataExists;
		const bool dataExistsActual = compareInfoActual.dataExists;

		if (string_ends_with(command, "_HF")) {
			if (!gbIsHellfire)
				continue;
			command.remove_suffix(3);
		}
		if (string_ends_with(command, "_DA")) {
			if (gbIsHellfire)
				continue;
			command.remove_suffix(3);
		}
		if (string_ends_with(command, "_DL")) {
			if (compareInfoReference.isTownLevel && compareInfoActual.isTownLevel)
				continue;
			if (compareInfoReference.isTownLevel)
				compareInfoReference.dataExists = false;
			if (compareInfoActual.isTownLevel)
				compareInfoActual.dataExists = false;
			command.remove_suffix(3);
		}
		if (command == "R" || command == "LT" || command == "LC" || command == "LC_LE") {
			const auto bitsAsString = std::string(*++it);
			const auto comment = std::string(*++it);
			const ParseIntResult<size_t> parsedBytes = ParseInt<size_t>(bitsAsString);
			if (!parsedBytes.has_value())
				app_fatal(StrCat("Failed to parse ", bitsAsString, " as size_t"));
			const auto bytes = static_cast<size_t>(parsedBytes.value() / 8);

			if (command == "LT") {
				const int32_t valueReference = read32BitInt(compareInfoReference, false);
				const int32_t valueActual = read32BitInt(compareInfoActual, false);
				assert(sizeof(valueReference) == bytes);
				compareInfoReference.isTownLevel = valueReference == 0;
				compareInfoActual.isTownLevel = valueActual == 0;
			}
			if (command == "LC" || command == "LC_LE") {
				const int32_t valueReference = read32BitInt(compareInfoReference, command == "LC_LE");
				const int32_t valueActual = read32BitInt(compareInfoActual, command == "LC_LE");
				assert(sizeof(valueReference) == bytes);
				counter.insert_or_assign(std::string(comment), CompareCounter { valueReference, valueActual });
			}

			if (!compareBytes(bytes)) {
				const std::string diffKey = StrCat(prefix, ".", comment);
				addDiff(diffKey);
			}
		} else if (command == "M") {
			const auto countAsString = std::string(*++it);
			const auto bitsAsString = std::string(*++it);
			const std::string_view comment = *++it;

			const CompareCounter count = getCounter(countAsString);
			const ParseIntResult<size_t> parsedBytes = ParseInt<size_t>(bitsAsString);
			if (!parsedBytes.has_value())
				app_fatal(StrCat("Failed to parse ", bitsAsString, " as size_t"));
			const auto bytes = static_cast<size_t>(parsedBytes.value() / 8);
			for (int i = 0; i < count.max(); i++) {
				count.checkIfDataExists(i, compareInfoReference, compareInfoActual);
				if (!compareBytes(bytes)) {
					const std::string diffKey = StrCat(prefix, ".", comment);
					addDiff(diffKey);
				}
			}
		} else if (command == "C") {
			const auto countAsString = std::string(*++it);
			auto subMemoryMapFile = std::string(*++it);
			const auto comment = std::string(*++it);

			const CompareCounter count = getCounter(countAsString);
			subMemoryMapFile.erase(std::remove(subMemoryMapFile.begin(), subMemoryMapFile.end(), '\r'), subMemoryMapFile.end());
			for (int i = 0; i < count.max(); i++) {
				count.checkIfDataExists(i, compareInfoReference, compareInfoActual);
				const std::string subPrefix = StrCat(prefix, ".", comment);
				CreateDetailDiffs(subPrefix, subMemoryMapFile, compareInfoReference, compareInfoActual, foundDiffs);
			}
		}

		compareInfoReference.dataExists = dataExistsReference;
		compareInfoActual.dataExists = dataExistsActual;
	}
}

struct CompareTargets {
	std::string fileName;
	std::string memoryMapFileName;
	bool isTownLevel;
};

HeroCompareResult CompareSaves(const std::string &actualSavePath, const std::string &referenceSavePath, bool logDetails)
{
	std::vector<CompareTargets> possibleFileToCheck;
	possibleFileToCheck.push_back({ "hero", "hero", false });
	possibleFileToCheck.push_back({ "game", "game", false });
	possibleFileToCheck.push_back({ "additionalMissiles", "additionalMissiles", false });
	char szPerm[MaxMpqPathSize];
	for (int i = 0; GetPermSaveNames(i, szPerm); i++) {
		possibleFileToCheck.push_back({ std::string(szPerm), "level", i == 0 });
	}

	SaveReader actualArchive = *CreateSaveReader(std::string(actualSavePath));
	SaveReader referenceArchive = *CreateSaveReader(std::string(referenceSavePath));

	bool compareResult = true;
	std::string message;
	for (const auto &compareTarget : possibleFileToCheck) {
		size_t fileSizeActual = 0;
		auto fileDataActual = ReadArchive(actualArchive, compareTarget.fileName.c_str(), &fileSizeActual);
		size_t fileSizeReference = 0;
		auto fileDataReference = ReadArchive(referenceArchive, compareTarget.fileName.c_str(), &fileSizeReference);
		if (fileDataActual.get() == nullptr && fileDataReference.get() == nullptr) {
			continue;
		}
		if (fileSizeActual == fileSizeReference && memcmp(fileDataReference.get(), fileDataActual.get(), fileSizeActual) == 0)
			continue;
		compareResult = false;
		if (!message.empty())
			message.append("\n");
		if (fileSizeActual != fileSizeReference)
			StrAppend(message, "file \"", compareTarget.fileName, "\" is different size. Expected: ", fileSizeReference, " Actual: ", fileSizeActual);
		else
			StrAppend(message, "file \"", compareTarget.fileName, "\" has different content.");
		if (!logDetails)
			continue;
		ankerl::unordered_dense::segmented_map<std::string, size_t> foundDiffs;
		CompareInfo compareInfoReference = { fileDataReference, 0, fileSizeReference, compareTarget.isTownLevel, fileSizeReference != 0 };
		CompareInfo compareInfoActual = { fileDataActual, 0, fileSizeActual, compareTarget.isTownLevel, fileSizeActual != 0 };
		CreateDetailDiffs(compareTarget.fileName, compareTarget.memoryMapFileName, compareInfoReference, compareInfoActual, foundDiffs);
		if (compareInfoReference.currentPosition != fileSizeReference)
			app_fatal(StrCat("Comparison failed. Uncompared bytes in reference. File: ", compareTarget.fileName));
		if (compareInfoActual.currentPosition != fileSizeActual)
			app_fatal(StrCat("Comparison failed. Uncompared bytes in actual. File: ", compareTarget.fileName));
		for (const auto &[location, count] : foundDiffs) {
			StrAppend(message, "\nDiff found in ", location, " count: ", count);
		}
	}
	return { compareResult ? HeroCompareResult::Same : HeroCompareResult::Difference, message };
}
#endif // !DISABLE_DEMOMODE

void pfile_write_hero(SaveWriter &saveWriter, bool writeGameData)
{
	if (writeGameData) {
		SaveGameData(saveWriter);
		// ed-3e: the combine slots are game state as well; the entry has to be rewritten on every
		// save, including the empty case, so a stale copy cannot come back.
		SaveCubeItems(saveWriter);
		RenameTempToPerm(saveWriter);
	}
	PlayerPack pkplr;
	Player &myPlayer = *MyPlayer;

	PackPlayer(pkplr, myPlayer);
	EncodeHero(saveWriter, &pkplr);
	if (!gbVanilla) {
		SaveHotkeys(saveWriter, myPlayer);
		SaveHeroItems(saveWriter, myPlayer);
	}
}

void RemoveAllInvalidItems(Player &player)
{
	for (int i = 0; i < NUM_INVLOC; i++)
		RemoveInvalidItem(player.InvBody[i]);
	for (int i = 0; i < player._pNumInv; i++)
		RemoveInvalidItem(player.InvList[i]);
	for (int i = 0; i < MaxBeltItems; i++)
		RemoveInvalidItem(player.SpdList[i]);
	RemoveEmptyInventory(player);
}

} // namespace

#ifdef UNPACKED_SAVES
std::unique_ptr<std::byte[]> SaveReader::ReadFile(const char *filename, std::size_t &fileSize, int32_t &error)
{
	std::unique_ptr<std::byte[]> result;
	error = 0;
	const std::string path = dir_ + filename;
	uintmax_t size;
	if (!GetFileSize(path.c_str(), &size)) {
		error = 1;
		return nullptr;
	}
	fileSize = size;
	FILE *file = OpenFile(path.c_str(), "rb");
	if (file == nullptr) {
		error = 1;
		return nullptr;
	}
	result.reset(new std::byte[size]);
	if (std::fread(result.get(), size, 1, file) != 1) {
		std::fclose(file);
		error = 1;
		return nullptr;
	}
	std::fclose(file);
	return result;
}

bool SaveWriter::WriteFile(const char *filename, const std::byte *data, size_t size)
{
	const std::string path = dir_ + filename;
	FILE *file = OpenFile(path.c_str(), "wb");
	if (file == nullptr) {
		return false;
	}
	if (std::fwrite(data, size, 1, file) != 1) {
		std::fclose(file);
		return false;
	}
	std::fclose(file);
	return true;
}

void SaveWriter::RemoveHashEntries(bool (*fnGetName)(uint8_t, char *))
{
	char pszFileName[MaxMpqPathSize];

	for (uint8_t i = 0; fnGetName(i, pszFileName); i++) {
		RemoveHashEntry(pszFileName);
	}
}
#endif

std::optional<SaveReader> OpenSaveArchive(uint32_t saveNum)
{
	return CreateSaveReader(GetSavePath(saveNum));
}

std::optional<SaveReader> OpenStashArchive()
{
	return CreateSaveReader(GetStashSavePath());
}

std::unique_ptr<std::byte[]> ReadArchive(SaveReader &archive, const char *pszName, size_t *pdwLen)
{
	int32_t error;
	std::size_t length;

	std::unique_ptr<std::byte[]> result = archive.ReadFile(pszName, length, error);
	if (error != 0)
		return nullptr;

	const std::size_t decodedLength = codec_decode(result.get(), length, pfile_get_password());
	if (decodedLength == 0)
		return nullptr;

	if (pdwLen != nullptr)
		*pdwLen = decodedLength;

	return result;
}

const char *pfile_get_password()
{
	// ed-3e: one save file, one password, regardless of game mode.
	return gbIsSpawn ? PASSWORD_SPAWN_SINGLE : PASSWORD_SINGLE;
}

namespace {

struct SaveArchiveEntry {
	std::string name;
	std::unique_ptr<std::byte[]> data;
	std::size_t size;
};

void CollectSaveEntry(SaveReader &archive, const char *name, std::vector<SaveArchiveEntry> &entries)
{
	if (!archive.HasFile(name))
		return;
	std::size_t size = 0;
	int32_t error = 0;
	std::unique_ptr<std::byte[]> data = archive.ReadFile(name, size, error);
	if (error != 0 || data == nullptr)
		return;
	entries.push_back(SaveArchiveEntry { name, std::move(data), size });
}

} // namespace

void CompactSaveArchive(uint32_t saveNum)
{
	// Every entry the save can hold. The MPQ writer cannot replace a file in place, so a
	// carried-forward archive keeps the replaced copies as dead bytes; rewriting the
	// archive from these entries keeps the save at its real size.
	static constexpr const char *FixedNames[] = {
		"game", "hero", "hotkeys", "heroitems", "cubeitems", "ed3e", "additionalMissiles", "levelseeds"
	};

	std::vector<SaveArchiveEntry> entries;
	{
		std::optional<SaveReader> archive = OpenSaveArchive(saveNum);
		if (!archive)
			return;
		for (const char *name : FixedNames)
			CollectSaveEntry(*archive, name, entries);
		char name[MaxMpqPathSize];
		for (uint8_t i = 0; GetTempSaveNames(i, name); i++)
			CollectSaveEntry(*archive, name, entries);
		for (uint8_t i = 0; GetPermSaveNames(i, name); i++)
			CollectSaveEntry(*archive, name, entries);
	}

	if (entries.empty())
		return;

	// The previous archive has to be closed before it can be replaced.
	SaveWriter saveWriter = GetSaveWriter(saveNum, /*carryForward=*/false);
	for (const SaveArchiveEntry &entry : entries)
		saveWriter.WriteFile(entry.name.c_str(), entry.data.get(), entry.size);
}

void pfile_write_hero(bool writeGameData)
{
	{
		SaveWriter saveWriter = GetSaveWriter(gSaveNumber, /*carryForward=*/true);
		if (Ed3eDropStaleLevelFiles) {
			saveWriter.RemoveHashEntries(GetTempSaveNames);
			saveWriter.RemoveHashEntries(GetPermSaveNames);
			Ed3eDropStaleLevelFiles = false;
		}
		pfile_write_hero(saveWriter, writeGameData);
	}
	// ed-3e: carrying the old archive forward leaves the replaced copies behind as dead
	// data, so the file grew with every save. Rewriting it from the live entries keeps it
	// at its real size. The writer above has to be closed before this runs.
	CompactSaveArchive(gSaveNumber);
	pfile_backup_save(gSaveNumber);

#ifdef __EMSCRIPTEN__
	// Persist saves to IndexedDB for browser storage
	emscripten_run_script("if (typeof Module !== 'undefined' && Module.saveToIndexedDB) Module.saveToIndexedDB();");
#endif
}

#ifndef DISABLE_DEMOMODE
void pfile_write_hero_demo(int demo)
{
	const std::string savePath = GetSavePath(gSaveNumber, StrCat("demo_", demo, "_reference_"));
	CopySaveFile(gSaveNumber, savePath);
	auto saveWriter = SaveWriter(savePath.c_str());
	pfile_write_hero(saveWriter, true);
}

HeroCompareResult pfile_compare_hero_demo(int demo, bool logDetails)
{
	const std::string referenceSavePath = GetSavePath(gSaveNumber, StrCat("demo_", demo, "_reference_"));

	if (!FileExists(referenceSavePath.c_str()))
		return { HeroCompareResult::ReferenceNotFound, {} };

	const std::string actualSavePath = GetSavePath(gSaveNumber, StrCat("demo_", demo, "_actual_"));
	{
		CopySaveFile(gSaveNumber, actualSavePath);
		SaveWriter saveWriter(actualSavePath.c_str());
		pfile_write_hero(saveWriter, true);
	}

	return CompareSaves(actualSavePath, referenceSavePath, logDetails);
}
#endif

void sfile_write_stash()
{
	if (!Stash.dirty)
		return;

	SaveWriter stashWriter = GetStashWriter();

	// ed-3e: the stash file is rewritten from scratch, and both the single player and
	// the multiplayer entries are written so switching game modes never loses the stash.
	SaveStash(stashWriter, "spstashitems");
	SaveStash(stashWriter, "mpstashitems");

	Stash.dirty = false;
}

bool pfile_ui_set_hero_infos(bool (*uiAddHeroInfo)(_uiheroinfo *))
{
	memset(hero_names, 0, sizeof(hero_names));

	for (uint32_t i = 0; i < MAX_CHARACTERS; i++) {
		std::optional<SaveReader> archive = OpenSaveArchive(i);
		if (archive) {
			PlayerPack pkplr;
			if (!ReadHero(*archive, &pkplr)) {
				LogError("ed-3e: hero list skipped save {} (multiplayer {})", i, gbIsMultiplayer);
			} else {
				_uiheroinfo uihero;
				uihero.saveNumber = i;
				CopyUtf8(hero_names[i], std::string_view(pkplr.pName, PlayerNameLength), sizeof(hero_names[i]));
				const bool hasSaveGame = ArchiveContainsGame(*archive);
				if (hasSaveGame)
					pkplr.bIsHellfire = gbIsHellfireSaveGame ? 1 : 0;

				Player &player = Players[0];

				UnPackPlayer(pkplr, player);
				LoadHeroItems(player);
				RemoveAllInvalidItems(player);
				CalcPlrInv(player, false);

				Game2UiPlayer(player, &uihero, hasSaveGame);
				// The stored rank is a session value that older saves do not carry; derive it from
				// the hero itself so the list always shows the title the hero earned.
				const uint8_t derivedRank = static_cast<uint8_t>(Ed3eTitleRankFromProgress(
				    player.pDiabloKillLevel, player.pHardcore != 0));
				const uint8_t storedRank = hasSaveGame ? Ed3eReadHeroTitleRank(static_cast<int>(i)) : 0;
				uihero.titleRank = std::max(derivedRank, storedRank);
				LogInfo("ed-3e: hero list {} '{}' kill level {} hardcore {} expansion {} rank {} (stored {})",
				    i, std::string_view(pkplr.pName, strnlen(pkplr.pName, PlayerNameLength)),
				    player.pDiabloKillLevel, player.pHardcore != 0, player.pExpansion ? 1 : 0, uihero.titleRank, storedRank);
				uiAddHeroInfo(&uihero);
			}
		}
	}

	return true;
}

void pfile_ui_set_class_stats(HeroClass playerClass, _uidefaultstats *classStats)
{
	const ClassAttributes &classAttributes = GetClassAttributes(playerClass);
	classStats->strength = classAttributes.baseStr;
	classStats->magic = classAttributes.baseMag;
	classStats->dexterity = classAttributes.baseDex;
	classStats->vitality = classAttributes.baseVit;
}

uint32_t pfile_ui_get_first_unused_save_num()
{
	uint32_t saveNum;
	for (saveNum = 0; saveNum < MAX_CHARACTERS; saveNum++) {
		if (hero_names[saveNum][0] == '\0')
			break;
	}
	return saveNum;
}

bool pfile_ui_save_create(_uiheroinfo *heroinfo)
{
	PlayerPack pkplr;

	const uint32_t saveNum = heroinfo->saveNumber;
	if (saveNum >= MAX_CHARACTERS)
		return false;
	heroinfo->saveNumber = saveNum;

	giNumberOfLevels = gbIsHellfire ? 25 : 17;

	SaveWriter saveWriter = GetSaveWriter(saveNum, /*carryForward=*/false);
	saveWriter.RemoveHashEntries(GetFileName);
	CopyUtf8(hero_names[saveNum], heroinfo->name, sizeof(hero_names[saveNum]));

	Player &player = Players[0];
	CreatePlayer(player, heroinfo->heroclass);
	CopyUtf8(player._pName, heroinfo->name, PlayerNameLength);
	// ed-3e: a freshly created expert hero starts alive; the flag is part of the save.
	player.pHardcore = heroinfo->hardcore;
	player.pDead = false;
	// ed-3e: classic or expansion is decided by the hero selection and is stored with the hero.
	player.pExpansion = heroinfo->expansion;
	PackPlayer(pkplr, player);
	EncodeHero(saveWriter, &pkplr);
	Game2UiPlayer(player, heroinfo, false);
	if (!gbVanilla) {
		SaveHotkeys(saveWriter, player);
		SaveHeroItems(saveWriter, player);
	}

	return true;
}

bool pfile_delete_save(_uiheroinfo *heroInfo)
{
	const uint32_t saveNum = heroInfo->saveNumber;
	if (saveNum < MAX_CHARACTERS) {
		hero_names[saveNum][0] = '\0';
		RemoveFile(GetSavePath(saveNum).c_str());
	}
	return true;
}

void pfile_read_player_from_save(uint32_t saveNum, Player &player)
{
	PlayerPack pkplr;
	{
		std::optional<SaveReader> archive = OpenSaveArchive(saveNum);
		if (!archive)
			app_fatal(_("Unable to open archive"));
		if (!ReadHero(*archive, &pkplr)) {
			LogError("ed-3e: cannot read the hero record of save {} (multiplayer {})", saveNum, gbIsMultiplayer);
			app_fatal(_("Unable to load character"));
		}

		gbValidSaveFile = ArchiveContainsGame(*archive);
		if (gbValidSaveFile)
			pkplr.bIsHellfire = gbIsHellfireSaveGame ? 1 : 0;
	}

	UnPackPlayer(pkplr, player);
	LoadHeroItems(player);
	RemoveAllInvalidItems(player);
	CalcPlrInv(player, false);
}

void pfile_apply_hero_flags(Player &player, uint32_t saveNum)
{
	// ed-3e: the expert state is part of the hero record, but the single player game data
	// block does not carry it. The live player has to match the save, otherwise the next
	// save would write the flag away. The classic/expansion marker is read from the same
	// record (and defaults to expansion, like any save written before the split).
	player.pHardcore = false;
	player.pDead = false;
	player.pExpansion = true;

	std::optional<SaveReader> archive = OpenSaveArchive(saveNum);
	if (!archive)
		return;
	PlayerPack pkplr;
	if (!ReadHero(*archive, &pkplr))
		return;

	player.pHardcore = pkplr.reserved3[0] != 0;
	player.pDead = pkplr.reserved3[1] != 0;
	player.pExpansion = pkplr.reserved3[2] == 0;
}

bool pfile_ui_set_hero_expansion(_uiheroinfo *heroinfo, bool expansion)
{
	const uint32_t saveNum = heroinfo->saveNumber;
	if (saveNum >= MAX_CHARACTERS)
		return false;

	PlayerPack pkplr;
	{
		std::optional<SaveReader> archive = OpenSaveArchive(saveNum);
		if (!archive)
			return false;
		if (!ReadHero(*archive, &pkplr)) {
			LogError("ed-3e: cannot read the hero record of save {} to set its expansion flag", saveNum);
			return false;
		}
	}

	// ed-3e: the classic marker is stored inverted, see PackPlayer.
	pkplr.reserved3[2] = expansion ? 0 : 1;
	{
		SaveWriter saveWriter = GetSaveWriter(saveNum);
		EncodeHero(saveWriter, &pkplr);
	}
	CompactSaveArchive(saveNum);
	heroinfo->expansion = expansion;
	LogInfo("ed-3e: save {} is now a {} hero", saveNum, expansion ? "expansion" : "classic");
	return true;
}

void pfile_save_level()
{
	{
		SaveWriter saveWriter = GetSaveWriter(gSaveNumber);
		SaveLevel(saveWriter);
	}
	CompactSaveArchive(gSaveNumber);
	pfile_backup_save(gSaveNumber);
}

std::expected<void, std::string> pfile_convert_levels()
{
	SaveWriter saveWriter = GetSaveWriter(gSaveNumber);
	return ConvertLevels(saveWriter);
}

void pfile_remove_temp_files()
{
	if (gbIsMultiplayer)
		return;

	// ed-3e: a new session always regenerates the world, so the level files of the
	// previous session are stale: they belong to another session and they still carry
	// the old lighting state. Drop them right away and keep the archive compact.
	Ed3eDropStaleLevelFiles = false;
	{
		std::optional<SaveReader> archive = OpenSaveArchive(gSaveNumber);
		if (!archive)
			return;
		char name[MaxMpqPathSize];
		bool hasLevelFiles = false;
		for (uint8_t i = 0; !hasLevelFiles && GetPermSaveNames(i, name); i++)
			hasLevelFiles = archive->HasFile(name);
		for (uint8_t i = 0; !hasLevelFiles && GetTempSaveNames(i, name); i++)
			hasLevelFiles = archive->HasFile(name);
		if (!hasLevelFiles)
			return;
	}

	{
		SaveWriter saveWriter = GetSaveWriter(gSaveNumber, /*carryForward=*/true);
		saveWriter.RemoveHashEntries(GetTempSaveNames);
		saveWriter.RemoveHashEntries(GetPermSaveNames);
	}
	CompactSaveArchive(gSaveNumber);
	pfile_backup_save(gSaveNumber);
}

void pfile_update(bool forceSave)
{
	static Uint32 prevTick;

	const Uint32 tick = SDL_GetTicks();
	if (!forceSave && tick - prevTick <= 60000)
		return;

	prevTick = tick;
	// ed-3e: single player has no manual save any more, so persist the world state here.
	// ed-3e: only single player writes the world state for now (multiplayer keeps the existing save data).
	pfile_write_hero(/*writeGameData=*/true);
	sfile_write_stash();
}

namespace {

std::string GetSaveBackupPath(uint32_t saveNum)
{
	return StrCat(GetSavePath(saveNum), ".prev");
}

} // namespace

bool pfile_repair_save_if_needed(uint32_t saveNum)
{
	// Fast path: the save archive still holds a decodable game entry.
	if (auto archive = OpenSaveArchive(saveNum)) {
		if (ReadArchive(*archive, "game") != nullptr)
			return true;
	}

	// The archive is unreadable (interrupted write, crash during the save, ...). Fall
	// back to the copy written after the last successful save instead of losing the hero.
	const std::string path = GetSavePath(saveNum);
	const std::string backup = GetSaveBackupPath(saveNum);
	if (!FileExists(backup.c_str()))
		return false;
	LogError("ed-3e: save {} is unreadable, restoring {}", path, backup);
	CopyFileOverwrite(backup.c_str(), path.c_str());
	return true;
}

void pfile_backup_save(uint32_t saveNum)
{
	const std::string path = GetSavePath(saveNum);
	const std::string backup = GetSaveBackupPath(saveNum);
	if (!FileExists(path.c_str()))
		return;
	CopyFileOverwrite(path.c_str(), backup.c_str());
}


} // namespace devilution
