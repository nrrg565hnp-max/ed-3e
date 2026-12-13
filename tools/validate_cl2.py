"""Simulate the engine's CL2 -> CLX conversion and report malformed frames.

The engine (`Source/utils/cl2_to_clx.cpp`) does not trust the per-frame height that the
CL2 header carries: it decodes control bytes until the source pointer reaches the end of the
frame, and every line must consume exactly `frameWidth` pixels. A frame whose runs overrun or
underrun a line makes the decoder walk past the end of its buffer, which corrupts the produced
sprite and can crash or corrupt the heap later. This tool mirrors that loop byte for byte
(with bounds checking) so a generated file can be verified before it is packed.

Usage: python validate_cl2.py <frame width> <file.cl2> [more.cl2 ...]
"""

import struct
import sys


def decode_frame(data, begin, end, width):
    """Mirrors Cl2ToClx for one frame. Returns (height, problems, consumed_end)."""
    problems = []
    height = 0
    src = begin + struct.unpack_from("<H", data, begin)[0]
    transparent_run_width = 0
    x_offset = 0
    while src != end:
        if not (begin <= src < end):
            problems.append("source ran out of the frame at %d (frame %d..%d)" % (src, begin, end))
            break
        remaining_width = width - x_offset
        while remaining_width > 0:
            if not (begin <= src < end):
                problems.append("line overflow: source reached the frame end at %d with %d pixels left"
                                % (src, remaining_width))
                return height, problems, src
            control = data[src]
            src += 1
            if control < 0x80:
                transparent_run_width += control
                remaining_width -= control
            elif control <= 0xBE:
                transparent_run_width = 0
                fill_width = 0xBF - control
                src += 1
                remaining_width -= fill_width
            else:
                transparent_run_width = 0
                pixel_width = 256 - control
                src += pixel_width
                remaining_width -= pixel_width
        # Every line consumes exactly `width` pixels, so the overrun calculation is trivial.
        if remaining_width < -width or remaining_width > 0:
            problems.append("line overrun %d (frame %d..%d)" % (remaining_width, begin, end))
        x_offset = 0 if remaining_width == 0 else (-remaining_width) % width
        height += 1 if remaining_width == 0 else (-remaining_width) // width + 1
    return height, problems, src


def check(path, width):
    """Returns (problems, frame count, frame heights) for one CL2 file."""
    data = open(path, "rb").read()
    size = len(data)
    if size < 8:
        return ["the file is too small to be a CL2 file"], 0, []
    maybe_num_frames = struct.unpack_from("<I", data, 0)[0]
    if maybe_num_frames * 4 + 8 > size:
        return ["the frame table does not fit in the file"], 0, []
    if struct.unpack_from("<I", data, maybe_num_frames * 4 + 4)[0] == size:
        return ["mistaken for a single group CLX file (numFrames heuristic matched)"], 0, []
    num_groups = maybe_num_frames // 4
    problems = []
    if num_groups != 8:
        problems.append("%d groups (expected 8)" % num_groups)
    total_frames = 0
    heights = []
    for group in range(num_groups):
        group_begin = struct.unpack_from("<I", data, group * 4)[0]
        if not (0 < group_begin < size):
            problems.append("group %d offset %d out of range" % (group, group_begin))
            continue
        num_frames = struct.unpack_from("<I", data, group_begin)[0]
        if num_frames > 64:
            problems.append("group %d has %d frames" % (group, num_frames))
            continue
        offsets = [struct.unpack_from("<I", data, group_begin + 4 * (i + 1))[0] for i in range(num_frames + 1)]
        if offsets != sorted(offsets):
            problems.append("group %d frame offsets are not sorted" % group)
        group_end = group_begin + offsets[-1]
        next_group = (struct.unpack_from("<I", data, (group + 1) * 4)[0]
                      if group + 1 < num_groups else size)
        if group_end != next_group:
            problems.append("group %d ends at %d, next group starts at %d"
                            % (group, group_end, next_group))
        for frame in range(num_frames):
            begin = group_begin + offsets[frame]
            end = group_begin + offsets[frame + 1]
            height, frame_problems, consumed = decode_frame(data, begin, end, width)
            total_frames += 1
            heights.append(height)
            problems.extend("group %d frame %d: %s" % (group, frame, p) for p in frame_problems)
            if consumed != end:
                problems.append("group %d frame %d: stopped at %d, frame ends at %d (%d bytes left)"
                                % (group, frame, consumed, end, end - consumed))
    return problems, total_frames, heights


def main():
    if len(sys.argv) < 3:
        print(__doc__)
        return 2
    width = int(sys.argv[1])
    failed = False
    for path in sys.argv[2:]:
        problems, total_frames, heights = check(path, width)
        if not heights:
            print("%-12s ERROR: %s" % (path.split("\\")[-1], problems[0] if problems else "no frames"))
            failed = True
            continue
        status = "ok" if not problems else "BROKEN"
        print("%-12s %-6s %3d frames  height %d..%d" % (path.split("\\")[-1], status, total_frames,
                                                       min(heights), max(heights)))
        for problem in problems[:20]:
            print("    " + problem)
        if problems:
            failed = True
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
