"""Measures the outline size the engine would compute for every frame of a CL2 file.

`RenderClxOutline` (Source/engine/render/clx_render.cpp) collects a sprite's outline into
`OutlinePixels = StaticVector<PointOf<uint8_t>, 4096>`. `StaticVector::emplace_back` only asserts
on overflow and assert is compiled out of the release build, so a sprite with more than 4096
outline pixels writes past that static array (which then corrupts the neighbouring globals: the
cached size and the sprite pointer, i.e. the drawing code starts writing pixels at garbage
coordinates).

The outline of a frame is a subset of its boundary pixels plus the run endpoints, and both counts
are printed here, so a frame can be checked against the 4096 capacity without reimplementing the
whole walk.

Usage: python cl2_outline_size.py <frame width> <file.cl2> [more.cl2 ...]
"""

import struct
import sys

CAPACITY = 4096


def decode_frame(data, begin, end, width):
    """Decodes one CL2 frame into rows of colour indexes, mirroring the engine's decoder."""
    rows = []
    src = begin + struct.unpack_from("<H", data, begin)[0]
    line = []
    remaining = width
    while src < end and len(rows) < CAPACITY:
        control = data[src]
        if control < 0x80:
            src += 1
            line.extend([0] * control)
            remaining -= control
        elif control <= 0xBE:
            src += 2
            line.extend([1] * (0xBF - control))
            remaining -= 0xBF - control
        else:
            count = 256 - control
            line.extend(data[src + 1:src + 1 + count])
            src += 1 + count
            remaining -= count
        while remaining <= 0:
            rows.append(line[:width])
            line = line[width:] if remaining < 0 else []
            remaining += width
    return rows


def measure(rows, width):
    """Returns (boundary pixels, run endpoints) of a frame."""
    solid = [[value != 0 for value in row] + [False] for row in rows]
    height = len(rows)
    boundary = 0
    endpoints = 0
    for y in range(height):
        row = solid[y]
        above = solid[y - 1] if y > 0 else [False] * (width + 1)
        below = solid[y + 1] if y + 1 < height else [False] * (width + 1)
        x = 0
        while x < width:
            if not row[x]:
                x += 1
                continue
            begin = x
            while x < width and row[x]:
                x += 1
            endpoints += 2
            for i in range(begin, x):
                if i == begin or i == x - 1 or not row[i - 1] or not row[i + 1] or not above[i] or not below[i]:
                    boundary += 1
    return boundary, endpoints


def check(path, width):
    data = open(path, "rb").read()
    num_groups = struct.unpack_from("<I", data, 0)[0] // 4
    frames = 0
    heights = []
    worst_boundary = 0
    worst_total = 0
    worst_frame = None
    for group in range(num_groups):
        group_begin = struct.unpack_from("<I", data, group * 4)[0]
        num_frames = struct.unpack_from("<I", data, group_begin)[0]
        offsets = [struct.unpack_from("<I", data, group_begin + 4 * (i + 1))[0] for i in range(num_frames + 1)]
        for frame in range(num_frames):
            begin = group_begin + offsets[frame]
            end = group_begin + offsets[frame + 1]
            rows = decode_frame(data, begin, end, width)
            boundary, endpoints = measure(rows, width)
            heights.append(len(rows))
            frames += 1
            if boundary + endpoints > worst_total:
                worst_total = boundary + endpoints
                worst_boundary = boundary
                worst_frame = (group, frame, len(rows))
    return frames, heights, worst_boundary, worst_total, worst_frame


def main():
    if len(sys.argv) < 3:
        print(__doc__)
        return 2
    width = int(sys.argv[1])
    failed = False
    for path in sys.argv[2:]:
        frames, heights, boundary, total, worst = check(path, width)
        status = "OVERFLOW" if total > CAPACITY else "ok"
        if total > CAPACITY:
            failed = True
        print("%-12s %-8s %3d frames  height %3d..%3d  outline <= %5d (boundary %5d, group %d frame %d height %d)"
              % (path.split("\\")[-1], status, frames, min(heights), max(heights), total, boundary,
                 worst[0], worst[1], worst[2]))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
