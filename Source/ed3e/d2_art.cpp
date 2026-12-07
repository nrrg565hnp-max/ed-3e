/**
 * @file d2_art.cpp
 *
 * ed-3e: reads the Diablo II gem and rune inventory graphics out of the player's own
 * `d2data.mpq` / `d2exp.mpq` and converts them to CLX sprites at runtime.
 */
#include "ed3e/d2_art.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <expected>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "engine/palette.h"
#include "mpq/mpq_reader.hpp"
#include "tables/itemdat.h"
#include "utils/file_util.h"
#include "utils/log.hpp"
#include "utils/paths.h"
#include "utils/str_cat.hpp"

namespace devilution {
namespace {

/** @brief Diablo II inventory art: five quality letters per colour. */
/** @brief Our five gem colours, in `GemCursorGraphics` order, and their Diablo II art names. */
constexpr const char *GemArtName[5][5] = {
	// ruby, topaz, amethyst, diamond
	{ "invgsra", "invgsrb", "invgsrc", "invgsrd", "invgsre" },
	{ "invgsya", "invgsyb", "invgsyc", "invgsyd", "invgsye" },
	{ "invgsva", "invgsvb", "invgsvc", "invgsvd", "invgsve" },
	{ "invgswa", "invgswb", "invgswc", "invgswd", "invgswe" },
	{ "invskc", "invskf", "invskl", "invsku", "invskz" },
};

/** @brief The twelve runes in table order, matching the first twelve Diablo II runes. */
constexpr const char *RuneArtName[12] = {
	"invrEl", "invrEld", "invrTir", "invrNef", "invrEth", "invrIth",
	"invrTal", "invrRal", "invrOrt", "invrThul", "invrAmn", "invrSol",
};

constexpr int GemCount = 25;
constexpr int RuneCountArt = 12;

std::optional<MpqArchive> D2DataArchive;
std::optional<MpqArchive> D2ExpArchive;
bool TriedArchives;
std::optional<OwnedClxSpriteList> Sheet;
bool SheetTried;

/** @brief The directories the game looks for its MPQ archives in (base path, prefs, config). */
std::vector<std::string> SearchPaths()
{
	std::vector<std::string> paths { paths::BasePath(), paths::PrefPath(), paths::ConfigPath() };
	paths.erase(std::unique(paths.begin(), paths.end()), paths.end());
	return paths;
}

std::optional<MpqArchive> OpenArchive(const char *name)
{
	for (const std::string &dir : SearchPaths()) {
		const std::string path = StrCat(dir, name);
		if (!FileExists(path))
			continue;
		std::expected<MpqArchive, std::string> archive = MpqArchive::Open(path.c_str());
		if (!archive.has_value()) {
			LogError(StrCat("ed-3e: cannot open ", path, ": ", archive.error()));
			continue;
		}
		return *std::move(archive);
	}
	return std::nullopt;
}

bool ReadFile(MpqArchive &archive, const char *name, std::vector<uint8_t> &out)
{
	std::size_t size = 0;
	int32_t error = 0;
	std::unique_ptr<std::byte[]> bytes = archive.ReadFile(name, size, error);
	if (bytes == nullptr || size == 0) {
		LogError(StrCat("ed-3e: cannot read ", name, " (error ", error, ")"));
		return false;
	}
	out.assign(reinterpret_cast<const uint8_t *>(bytes.get()), reinterpret_cast<const uint8_t *>(bytes.get()) + size);
	return true;
}

/** @brief Nearest Diablo 1 palette entry for one Diablo II colour, ignoring the transparent slot. */
uint8_t QuantizeColor(const SDL_Color &color)
{
	uint8_t best = 1;
	int bestDistance = 0x7FFFFFFF;
	for (int i = 1; i < 256; i++) {
		const SDL_Color &candidate = logical_palette[i];
		const int dr = static_cast<int>(candidate.r) - color.r;
		const int dg = static_cast<int>(candidate.g) - color.g;
		const int db = static_cast<int>(candidate.b) - color.b;
		const int distance = dr * dr + dg * dg + db * db;
		if (distance < bestDistance) {
			bestDistance = distance;
			best = static_cast<uint8_t>(i);
			if (distance == 0)
				break;
		}
	}
	return best;
}

std::array<uint8_t, 256> &PaletteMap()
{
	static std::array<uint8_t, 256> map;
	static bool built;
	if (!built) {
		built = true;
		std::vector<uint8_t> raw;
		if (D2DataArchive.has_value() && ReadFile(*D2DataArchive, "data\\global\\palette\\units\\pal.dat", raw) && raw.size() >= 768) {
			for (int i = 0; i < 256; i++) {
				const SDL_Color color { raw[static_cast<size_t>(i) * 3], raw[static_cast<size_t>(i) * 3 + 1], raw[static_cast<size_t>(i) * 3 + 2], 255 };
				map[static_cast<size_t>(i)] = i == 0 ? 0 : QuantizeColor(color);
			}
		} else {
			LogError("ed-3e: Diablo II palette missing, using the identity map");
			for (int i = 0; i < 256; i++)
				map[static_cast<size_t>(i)] = static_cast<uint8_t>(i);
		}
	}
	return map;
}

struct Dc6Frame {
	int width = 0;
	int height = 0;
	/** Palette indices, row major, 0 = transparent. */
	std::vector<uint8_t> pixels;
};

uint32_t ReadLE32(const uint8_t *data)
{
	return static_cast<uint32_t>(data[0]) | (static_cast<uint32_t>(data[1]) << 8) | (static_cast<uint32_t>(data[2]) << 16)
	    | (static_cast<uint32_t>(data[3]) << 24);
}

/**
 * @brief Decodes the first frame of a Diablo II DC6 image.
 *
 * Layout: a 16 byte header (version, flags, directions, frames per direction), one 32 bit offset per
 * direction, `framesPerDir` 32 bit frame offsets per direction, then the frame header (flip, width,
 * height, offsetX, offsetY and 12 more bytes) followed by the row RLE.
 */
bool DecodeDc6(const std::vector<uint8_t> &data, Dc6Frame &frame)
{
	if (data.size() < 32)
		return false;
	const uint32_t directions = ReadLE32(&data[8]);
	const uint32_t framesPerDirection = ReadLE32(&data[12]);
	if (directions == 0 || directions > 8 || framesPerDirection == 0 || framesPerDirection > 64)
		return false;
	const size_t directionOffsetPos = 16;
	if (directionOffsetPos + 4 > data.size())
		return false;
	const uint32_t directionOffset = ReadLE32(&data[directionOffsetPos]);
	if (directionOffset + 4 > data.size())
		return false;
	const uint32_t frameOffset = ReadLE32(&data[directionOffset]);
	if (frameOffset + 32 > data.size())
		return false;

	const uint8_t *header = &data[frameOffset];
	const uint32_t width = ReadLE32(header + 4);
	const uint32_t height = ReadLE32(header + 8);
	if (width == 0 || height == 0 || width > 300 || height > 300)
		return false;

	const uint8_t *src = header + 32;
	const uint8_t *end = data.data() + data.size();
	frame.width = static_cast<int>(width);
	frame.height = static_cast<int>(height);
	frame.pixels.assign(static_cast<size_t>(width) * height, 0);

	for (uint32_t row = 0; row < height; row++) {
		uint8_t *dst = &frame.pixels[static_cast<size_t>(row) * width];
		uint32_t remaining = width;
		while (remaining > 0) {
			if (src >= end)
				return false;
			const uint8_t control = *src++;
			if ((control & 0x80) != 0) {
				const uint32_t run = control & 0x7F;
				if (run == 0 || run > remaining)
					return false;
				dst += run;
				remaining -= run;
			} else {
				const uint32_t run = control;
				if (run == 0 || run > remaining || static_cast<size_t>(end - src) < run)
					return false;
				std::memcpy(dst, src, run);
				src += run;
				dst += run;
				remaining -= run;
			}
		}
	}
	return true;
}

/** @brief Appends one frame to the growing CLX buffer (header and RLE rows). */
void AppendClxFrame(std::vector<uint8_t> &out, const Dc6Frame &frame, const std::array<uint8_t, 256> &map)
{
	const auto offset = static_cast<uint32_t>(out.size());
	out.resize(out.size() + 6);
	out[offset] = 6;
	out[offset + 1] = 0;
	out[offset + 2] = static_cast<uint8_t>(frame.width & 0xFF);
	out[offset + 3] = static_cast<uint8_t>(frame.width >> 8);
	out[offset + 4] = static_cast<uint8_t>(frame.height & 0xFF);
	out[offset + 5] = static_cast<uint8_t>(frame.height >> 8);

	for (int row = 0; row < frame.height; row++) {
		const uint8_t *src = &frame.pixels[static_cast<size_t>(row) * frame.width];
		int remaining = frame.width;
		while (remaining > 0) {
			if (*src == 0) {
				int run = 0;
				while (run < remaining && run < 0x7F && src[run] == 0)
					run++;
				out.push_back(static_cast<uint8_t>(run));
				src += run;
				remaining -= run;
			} else {
				int run = 0;
				while (run < remaining && run < 65 && src[run] != 0)
					run++;
				out.push_back(static_cast<uint8_t>(256 - run));
				for (int i = 0; i < run; i++)
					out.push_back(map[src[i]]);
				src += run;
				remaining -= run;
			}
		}
	}
}

/** @brief Builds the whole sheet: 25 gems followed by 12 runes. */
bool BuildSheet()
{
	std::vector<std::vector<uint8_t>> files(static_cast<size_t>(GemCount + RuneCountArt));
	for (int i = 0; i < GemCount; i++) {
		const int tier = i / 5;
		const int color = i % 5;
		const char *name = GemArtName[color][tier];
		const std::string path = StrCat("data\\global\\items\\", name, ".dc6");
		if (!ReadFile(*D2DataArchive, path.c_str(), files[static_cast<size_t>(i)])) {
			LogInfo(StrCat("ed-3e: Diablo II gem art missing: ", path));
			return false;
		}
	}
	for (int i = 0; i < RuneCountArt; i++) {
		const std::string path = StrCat("data\\global\\items\\", RuneArtName[i], ".dc6");
		if (!ReadFile(*D2ExpArchive, path.c_str(), files[static_cast<size_t>(GemCount + i)])) {
			LogInfo(StrCat("ed-3e: Diablo II rune art missing: ", path));
			return false;
		}
	}

	const std::array<uint8_t, 256> &map = PaletteMap();
	std::vector<Dc6Frame> frames(files.size());
	for (size_t i = 0; i < files.size(); i++) {
		if (!DecodeDc6(files[i], frames[i])) {
			// The Diablo II 1.14 item icons do not follow the monster DC6 layout yet, so the mod
			// keeps its own artwork until the conversion is finished.
			LogInfo("ed-3e: Diablo II item icons found but not convertible yet, using the mod's artwork");
			return false;
		}
	}

	// Layout: count, offsets, frames.
	std::vector<uint8_t> buffer;
	const auto count = static_cast<uint32_t>(frames.size());
	buffer.resize(4 + 4 * (frames.size() + 1), 0);
	buffer[0] = static_cast<uint8_t>(count & 0xFF);
	buffer[1] = static_cast<uint8_t>((count >> 8) & 0xFF);
	buffer[2] = static_cast<uint8_t>((count >> 16) & 0xFF);
	buffer[3] = static_cast<uint8_t>((count >> 24) & 0xFF);
	for (size_t i = 0; i < frames.size(); i++) {
		const auto offset = static_cast<uint32_t>(buffer.size());
		buffer[4 + i * 4 + 0] = static_cast<uint8_t>(offset & 0xFF);
		buffer[4 + i * 4 + 1] = static_cast<uint8_t>((offset >> 8) & 0xFF);
		buffer[4 + i * 4 + 2] = static_cast<uint8_t>((offset >> 16) & 0xFF);
		buffer[4 + i * 4 + 3] = static_cast<uint8_t>((offset >> 24) & 0xFF);
		AppendClxFrame(buffer, frames[i], map);
	}
	const auto endOffset = static_cast<uint32_t>(buffer.size());
	buffer[4 + frames.size() * 4 + 0] = static_cast<uint8_t>(endOffset & 0xFF);
	buffer[4 + frames.size() * 4 + 1] = static_cast<uint8_t>((endOffset >> 8) & 0xFF);
	buffer[4 + frames.size() * 4 + 2] = static_cast<uint8_t>((endOffset >> 16) & 0xFF);
	buffer[4 + frames.size() * 4 + 3] = static_cast<uint8_t>((endOffset >> 24) & 0xFF);

	auto owned = std::make_unique<uint8_t[]>(buffer.size());
	std::memcpy(owned.get(), buffer.data(), buffer.size());
	Sheet.emplace(std::move(owned));
	return true;
}

bool EnsureArchives()
{
	if (TriedArchives)
		return D2DataArchive.has_value() && D2ExpArchive.has_value();
	TriedArchives = true;
	D2DataArchive = OpenArchive("d2data.mpq");
	D2ExpArchive = OpenArchive("d2exp.mpq");
	if (!D2DataArchive.has_value() || !D2ExpArchive.has_value()) {
		LogInfo("ed-3e: d2data.mpq/d2exp.mpq not found, using the mod's own gem and rune art");
		D2DataArchive.reset();
		D2ExpArchive.reset();
		return false;
	}
	if (!D2DataArchive->HasFile("data\\global\\items\\invgsva.dc6") || !D2ExpArchive->HasFile("data\\global\\items\\invrEl.dc6")) {
		LogError("ed-3e: the Diablo II archives do not hold the item art");
		D2DataArchive.reset();
		D2ExpArchive.reset();
		return false;
	}
	LogInfo("ed-3e: Diablo II item art found, gems and runes use the Diablo II artwork");
	return true;
}

bool EnsureSheet()
{
	if (SheetTried)
		return Sheet.has_value();
	SheetTried = true;
	if (!EnsureArchives())
		return false;
	if (!BuildSheet()) {
		Sheet.reset();
		return false;
	}
	LogInfo(StrCat("ed-3e: Diablo II item art ready (", Sheet->numSprites(), " sprites)"));
	return true;
}

} // namespace

bool Ed3eD2ItemArtAvailable()
{
	return EnsureSheet();
}

int Ed3eD2ItemSpriteCount()
{
	if (!EnsureSheet())
		return 0;
	return static_cast<int>(Sheet->numSprites());
}

std::optional<ClxSprite> Ed3eD2ItemSprite(int cursId)
{
	if (!EnsureSheet())
		return std::nullopt;

	// Gems: `GemCursorGraphics` order is five qualities of ruby, topaz, amethyst, diamond, skull.
	for (int i = 0; i < GemCount; i++) {
		if (static_cast<int>(GemCursorGraphics[i]) == cursId)
			return ClxSpriteList { *Sheet }[static_cast<size_t>(i)];
	}
	for (int i = 0; i < RuneCountArt; i++) {
		if (static_cast<int>(RuneCursorGraphics[i]) == cursId)
			return ClxSpriteList { *Sheet }[static_cast<size_t>(GemCount + i)];
	}
	return std::nullopt;
}

} // namespace devilution
