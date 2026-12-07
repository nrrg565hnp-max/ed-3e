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
#include <cmath>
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
 * @brief Decodes the single frame of a Diablo II inventory icon.
 *
 * The inventory icons use a compact variant of DC6: a 60 byte header (version, flags, frame
 * dimensions at offsets 24 and 36, the file size and the RLE size), followed by the row RLE.
 * In the RLE `0x80` terminates a row, a control byte with the high bit set is a transparent run of
 * `control & 0x7F` pixels and anything else is a literal run of `control` palette indices.
 * Rows may end before the sprite width; the remaining pixels are transparent.
 */
bool DecodeDc6(const std::vector<uint8_t> &data, Dc6Frame &frame)
{
	if (data.size() < 64)
		return false;
	const uint32_t width = ReadLE32(&data[24]);
	const uint32_t height = ReadLE32(&data[36]);
	if (width == 0 || height == 0 || width > 300 || height > 300)
		return false;

	const uint8_t *src = &data[60];
	const uint8_t *end = data.data() + data.size();
	frame.width = static_cast<int>(width);
	frame.height = static_cast<int>(height);
	frame.pixels.assign(static_cast<size_t>(width) * height, 0);

	for (uint32_t row = 0; row < height; row++) {
		uint8_t *dst = &frame.pixels[static_cast<size_t>(row) * width];
		uint32_t x = 0;
		while (true) {
			if (src >= end)
				return false;
			const uint8_t control = *src++;
			if (control == 0x80)
				break;
			if ((control & 0x80) != 0) {
				x += control & 0x7F;
				if (x > width)
					return false;
			} else {
				const uint32_t run = control;
				if (run == 0 || x + run > width || static_cast<size_t>(end - src) < run)
					return false;
				std::memcpy(dst + x, src, run);
				src += run;
				x += run;
			}
		}
	}
	return true;
}

/** @brief Target hue (degrees) and minimum saturation of each gem, in `GemCursorGraphics` order. */
constexpr float GemTargetHue[5] = { 0.0F, 48.0F, 277.0F, 220.0F, 40.0F };
constexpr float GemTargetSaturation[5] = { 0.62F, 0.62F, 0.55F, 0.10F, 0.20F };
constexpr float RuneTargetHue = 220.0F;
constexpr float RuneTargetSaturation = 0.12F;

/** @brief The Diablo II palette the icons were painted with (`units/pal.dat`). */
const std::array<std::array<uint8_t, 3>, 256> &D2Palette()
{
	static std::array<std::array<uint8_t, 3>, 256> palette {};
	static bool loaded;
	if (!loaded) {
		loaded = true;
		std::vector<uint8_t> raw;
		if (D2DataArchive.has_value() && ReadFile(*D2DataArchive, "data\\global\\palette\\units\\pal.dat", raw) && raw.size() >= 768) {
			for (size_t i = 0; i < 256; i++)
				palette[i] = { raw[i * 3], raw[i * 3 + 1], raw[i * 3 + 2] };
		} else {
			LogError("ed-3e: Diablo II palette missing");
		}
	}
	return palette;
}

/**
 * @brief Re-colours one icon pixel: the Diablo II shading is kept, the hue becomes the gem's colour.
 *
 * The icons are painted with a palette the game colour transforms per gem type, so their own hue is
 * meaningless; the value (brightness) and saturation carry the shading, which is what we keep.
 */
uint8_t RecolorPixel(uint8_t index, float targetHue, float targetSaturation)
{
	if (index == 0)
		return 0;
	const std::array<uint8_t, 3> &source = D2Palette()[index];
	const int red = source[0];
	const int green = source[1];
	const int blue = source[2];
	const int maxChannel = std::max({ red, green, blue });
	const int minChannel = std::min({ red, green, blue });
	if (maxChannel == 0)
		return 0;
	const float value = std::min(1.0F, 0.10F + 0.90F * static_cast<float>(maxChannel) / 255.0F);
	const float saturation = std::max(targetSaturation,
	    static_cast<float>(maxChannel - minChannel) / static_cast<float>(maxChannel));

	const float chroma = value * saturation;
	const float hueSection = targetHue / 60.0F;
	const float second = chroma * (1.0F - std::abs(std::fmod(hueSection, 2.0F) - 1.0F));
	const float match = value - chroma;
	float outRed = 0;
	float outGreen = 0;
	float outBlue = 0;
	if (hueSection < 1.0F) {
		outRed = chroma;
		outGreen = second;
	} else if (hueSection < 2.0F) {
		outRed = second;
		outGreen = chroma;
	} else if (hueSection < 3.0F) {
		outGreen = chroma;
		outBlue = second;
	} else if (hueSection < 4.0F) {
		outGreen = second;
		outBlue = chroma;
	} else if (hueSection < 5.0F) {
		outRed = second;
		outBlue = chroma;
	} else {
		outRed = chroma;
		outBlue = second;
	}
	const SDL_Color color {
		static_cast<uint8_t>(std::clamp(static_cast<int>((outRed + match) * 255.0F), 0, 255)),
		static_cast<uint8_t>(std::clamp(static_cast<int>((outGreen + match) * 255.0F), 0, 255)),
		static_cast<uint8_t>(std::clamp(static_cast<int>((outBlue + match) * 255.0F), 0, 255)),
		255
	};
	return QuantizeColor(color);
}

/**
 * @brief Appends one frame to the growing CLX buffer (header and RLE rows).
 *
 * The Diablo II icon palette is not usable on its own (the icons are meant to be colour transformed
 * per gem type), so the shape of the icon is kept and its shading is re-coloured with the mod's own
 * gem colours.
 */
void AppendClxFrame(std::vector<uint8_t> &out, const Dc6Frame &frame, int colorIndex)
{
	const float hue = colorIndex < 0 ? RuneTargetHue : GemTargetHue[colorIndex];
	const float saturation = colorIndex < 0 ? RuneTargetSaturation : GemTargetSaturation[colorIndex];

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
				for (int i = 0; i < run; i++) {
					out.push_back(RecolorPixel(src[i], hue, saturation));
				}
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
		AppendClxFrame(buffer, frames[i], static_cast<int>(i) < GemCount ? static_cast<int>(i) % 5 : -1);
	}
	const auto endOffset = static_cast<uint32_t>(buffer.size());
	buffer[4 + frames.size() * 4 + 0] = static_cast<uint8_t>(endOffset & 0xFF);
	buffer[4 + frames.size() * 4 + 1] = static_cast<uint8_t>((endOffset >> 8) & 0xFF);
	buffer[4 + frames.size() * 4 + 2] = static_cast<uint8_t>((endOffset >> 16) & 0xFF);
	buffer[4 + frames.size() * 4 + 3] = static_cast<uint8_t>((endOffset >> 24) & 0xFF);

	{
		// Temporary: write the whole sheet as a PPM so the result can be inspected offline.
		constexpr int kTile = 30;
		constexpr int kColumns = 13;
		constexpr int kRows = (GemCount + RuneCountArt + kColumns - 1) / kColumns;
		std::vector<uint8_t> ppm(static_cast<size_t>(kColumns * kTile) * (kRows * kTile) * 3, 0);
		for (size_t index = 0; index < frames.size(); index++) {
			const Dc6Frame &frame = frames[index];
			const int baseX = static_cast<int>(index % kColumns) * kTile;
			const int baseY = static_cast<int>(index / kColumns) * kTile;
			for (int y = 0; y < frame.height; y++) {
				for (int x = 0; x < frame.width; x++) {
					const uint8_t paletteIndex = frame.pixels[static_cast<size_t>(y) * frame.width + x];
					if (paletteIndex == 0)
						continue;
					// Pixels are re-coloured below, so just dump the raw palette colour here.
					const std::array<uint8_t, 3> &color = D2Palette()[paletteIndex];
					const size_t target = (static_cast<size_t>(baseY + y) * (kColumns * kTile) + baseX + x) * 3;
					ppm[target] = color[0];
					ppm[target + 1] = color[1];
					ppm[target + 2] = color[2];
				}
			}
		}
		const std::string target = StrCat(paths::BasePath(), "d2sheet_preview.ppm");
		FILE *file = fopen(target.c_str(), "wb");
		if (file != nullptr) {
			fprintf(file, "P6\n%d %d\n255\n", kColumns * kTile, kRows * kTile);
			fwrite(ppm.data(), 1, ppm.size(), file);
			fclose(file);
			LogInfo(StrCat("ed-3e: wrote ", target));
		}
	}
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

	// `GetInvItemSprite` receives `_iCurs + CURSOR_FIRSTITEM`, so the cursor graphics are offset by
	// `CURSOR_FIRSTITEM` here. Gems are five qualities of ruby, topaz, amethyst, diamond and skull.
	for (int i = 0; i < GemCount; i++) {
		if (static_cast<int>(GemCursorGraphics[i]) + CURSOR_FIRSTITEM == cursId)
			return ClxSpriteList { *Sheet }[static_cast<size_t>(i)];
	}
	for (int i = 0; i < RuneCountArt; i++) {
		if (static_cast<int>(RuneCursorGraphics[i]) + CURSOR_FIRSTITEM == cursId)
			return ClxSpriteList { *Sheet }[static_cast<size_t>(GemCount + i)];
	}
	return std::nullopt;
}

} // namespace devilution
