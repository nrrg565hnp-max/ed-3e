#include "utils/cl2_to_clx.hpp"

#include <cstdint>
#include <cstring>

#include <vector>

#include "appfat.h"
#include "utils/clx_decode.hpp"
#include "utils/clx_encode.hpp"
#include "utils/endian_read.hpp"
#include "utils/endian_write.hpp"

namespace devilution {

namespace {

/**
 * @brief Fails the load instead of reading outside the file.
 *
 * A malformed CL2 (a truncated frame, a frame offset past the end of the file) used to be walked
 * straight off the end of the buffer: the decoder loop only stops when it lands exactly on the end
 * of a frame, so an overrun or an underrun kept reading unrelated heap memory. The garbage that
 * produced was handed to the renderer as a sprite, and drawing it wrote past the back buffer.
 * Failing with a message is the only safe answer for data that cannot be interpreted.
 */
[[noreturn]] void Cl2Error(const char *reason)
{
	app_fatal(reason);
}

/** @brief True when [offset, offset + length) is inside a buffer of @p size bytes. */
[[nodiscard]] bool InBounds(size_t offset, size_t length, size_t size)
{
	return offset <= size && length <= size - offset;
}

} // namespace

uint16_t Cl2ToClx(const uint8_t *data, size_t size,
    PointerOrValue<uint16_t> widthOrWidths, std::vector<uint8_t> &clxData)
{
	// Even the smallest file has a frame count and its offsets; reading the first word of anything
	// shorter would already be an out of bounds read.
	if (size < 8)
		Cl2Error("CL2: the sprite file is too small");

	uint32_t numGroups = 1;
	const uint32_t maybeNumFrames = LoadLE32(data);
	const uint8_t *groupBegin = data;

	// If it is a number of frames, then the last frame offset will be equal to the size of the file.
	// The probe for that has to stay inside the file: a corrupt first word used to be able to point
	// the probe at arbitrary memory.
	const bool hasFrameTable = static_cast<uint64_t>(maybeNumFrames) * 4 + 8 <= size;
	if (!hasFrameTable)
		Cl2Error("CL2: the sprite frame table does not fit in the file");
	if (LoadLE32(&data[(maybeNumFrames * 4) + 4]) != size) {
		// maybeNumFrames is the address of the first group, right after
		// the list of group offsets.
		numGroups = maybeNumFrames / 4;
		clxData.resize(maybeNumFrames);
	}

	// Transient buffer for a contiguous run of non-transparent pixels.
	std::vector<uint8_t> pixels;
	pixels.reserve(4096);

	for (size_t group = 0; group < numGroups; ++group) {
		size_t groupOffset = 0;
		uint32_t numFrames;
		if (numGroups == 1) {
			numFrames = maybeNumFrames;
		} else {
			groupOffset = LoadLE32(&data[group * 4]);
			if (!InBounds(groupOffset, 8, size))
				Cl2Error("CL2: a sprite group starts outside the file");
			groupBegin = &data[groupOffset];
			numFrames = LoadLE32(groupBegin);
			if (!InBounds(groupOffset, 4 * (static_cast<uint64_t>(numFrames) + 2), size))
				Cl2Error("CL2: a sprite group frame table runs past the end of the file");
			WriteLE32(&clxData[4 * group], static_cast<uint32_t>(clxData.size()));
		}
		const size_t groupSize = (numGroups == 1 ? size : size - groupOffset);

		// CLX header: frame count, frame offset for each frame, file size
		const size_t clxDataOffset = clxData.size();
		clxData.resize(clxData.size() + (4 * (2 + static_cast<size_t>(numFrames))));
		WriteLE32(&clxData[clxDataOffset], numFrames);

		/** Read a frame offset of this group, refusing one that points outside the group. */
		const auto frameOffset = [groupBegin, groupSize](size_t offsetIndex) -> size_t {
			const uint32_t offset = LoadLE32(&groupBegin[4 * (offsetIndex + 1)]);
			if (offset > groupSize)
				Cl2Error("CL2: a sprite frame starts outside the file");
			return offset;
		};

		const uint8_t *frameEnd = &groupBegin[frameOffset(0)];
		for (size_t frame = 1; frame <= numFrames; ++frame) {
			WriteLE32(&clxData[clxDataOffset + (4 * frame)],
			    static_cast<uint32_t>(clxData.size() - clxDataOffset));

			const uint8_t *frameBegin = frameEnd;
			frameEnd = &groupBegin[frameOffset(frame)];

			const uint16_t frameWidth = widthOrWidths.HoldsPointer() ? widthOrWidths.AsPointer()[frame - 1] : widthOrWidths.AsValue();

			const size_t frameHeaderPos = clxData.size();
			clxData.resize(clxData.size() + ClxFrameHeaderSize);
			WriteLE16(&clxData[frameHeaderPos], ClxFrameHeaderSize);
			WriteLE16(&clxData[frameHeaderPos + 2], frameWidth);

			unsigned transparentRunWidth = 0;
			int_fast16_t xOffset = 0;
			size_t frameHeight = 0;
			if (frameBegin + 2 > frameEnd)
				Cl2Error("CL2: a sprite frame is shorter than its header");
			if (frameBegin + LoadLE16(frameBegin) > frameEnd)
				Cl2Error("CL2: a sprite frame header runs past the end of the frame");
			const uint8_t *src = frameBegin + LoadLE16(frameBegin);
			bool truncated = false;
			while (src < frameEnd) {
				auto remainingWidth = static_cast<int_fast16_t>(frameWidth) - xOffset;
				while (remainingWidth > 0) {
					if (src >= frameEnd) {
						// The frame ends in the middle of a line. Stop here instead of stepping
						// into whatever follows it in memory.
						truncated = true;
						break;
					}
					const uint8_t control = *src++;
					if (!IsClxOpaque(control)) {
						if (!pixels.empty()) {
							AppendClxPixelsOrFillRun(pixels.data(), pixels.size(), clxData);
							pixels.clear();
						}
						transparentRunWidth += control;
						remainingWidth -= control;
					} else if (IsClxOpaqueFill(control)) {
						AppendClxTransparentRun(transparentRunWidth, clxData);
						transparentRunWidth = 0;
						if (src >= frameEnd)
							Cl2Error("CL2: a sprite fill run has no colour byte");
						const uint8_t width = GetClxOpaqueFillWidth(control);
						const uint8_t color = *src++;
						pixels.insert(pixels.end(), width, color);
						remainingWidth -= width;
					} else {
						AppendClxTransparentRun(transparentRunWidth, clxData);
						transparentRunWidth = 0;
						const uint8_t width = GetClxOpaquePixelsWidth(control);
						if (src + width > frameEnd)
							Cl2Error("CL2: a sprite pixel run runs past the end of the frame");
						pixels.insert(pixels.end(), src, src + width);
						src += width;
						remainingWidth -= width;
					}
				}
				if (truncated)
					break;

				// In CLX, only transparent runs can continue on the next line, so end the opaque run here.
				// Otherwise, a line that ends with opaque pixels would be joined with the opaque pixels
				// that begin the next line, and the renderer would draw those past the end of this line.
				if (!pixels.empty()) {
					AppendClxPixelsOrFillRun(pixels.data(), pixels.size(), clxData);
					pixels.clear();
				}

				const auto skipSize = GetSkipSize(remainingWidth, static_cast<int_fast16_t>(frameWidth));
				xOffset = skipSize.xOffset;
				frameHeight += skipSize.wholeLines;
			}
			if (!pixels.empty()) {
				AppendClxPixelsOrFillRun(pixels.data(), pixels.size(), clxData);
				pixels.clear();
			}
			AppendClxTransparentRun(transparentRunWidth, clxData);

			WriteLE16(&clxData[frameHeaderPos + 4], static_cast<uint16_t>(frameHeight));
		}

		WriteLE32(&clxData[clxDataOffset + (4 * (1 + static_cast<size_t>(numFrames)))], static_cast<uint32_t>(clxData.size() - clxDataOffset));
	}
	return numGroups == 1 ? 0 : numGroups;
}

} // namespace devilution
