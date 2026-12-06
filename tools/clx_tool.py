"""Decode / encode DevilutionX CLX sprites (the "CLX" list container, custom RLE).

CLX RLE (see Source/utils/clx_decode.hpp and engine/render/clx_render.cpp):
  control < 0x80            -> transparent run of `control` pixels
  0x80 <= control <= 0xBE   -> opaque fill of (0xBF - control) pixels, then 1 value byte
  control >= 0xBF           -> opaque literal of (256 - control) pixels, then that many bytes

Usage:
    python clx_tool.py decode <in.clx> <out.png> [frame]
    python clx_tool.py encode <in.png> <out.clx> <palette.bin>
"""

import io
import struct
import sys

from PIL import Image


def load_palette(path):
    raw = io.open(path, "rb").read()
    return [(raw[i * 3], raw[i * 3 + 1], raw[i * 3 + 2]) for i in range(256)]


def read_frames(data):
    count = struct.unpack_from("<I", data, 0)[0]
    offsets = [struct.unpack_from("<I", data, 4 + 4 * i)[0] for i in range(count + 1)]
    frames = []
    for index in range(count):
        frame = data[offsets[index]:offsets[index + 1]]
        header_size, width, height = struct.unpack_from("<HHH", frame, 0)
        pixels = [[0] * width for _ in range(height)]
        pos = header_size
        y = height - 1  # rows are stored bottom to top
        while y >= 0:
            x = 0
            while x < width:
                control = frame[pos]
                if control < 0x80:
                    pos += 1
                    x += control
                elif control <= 0xBE:
                    run = 0xBF - control
                    value = frame[pos + 1]
                    pos += 2
                    for i in range(run):
                        if x + i < width:
                            pixels[y][x + i] = value
                    x += run
                else:
                    run = 256 - control
                    pos += 1
                    for i in range(run):
                        if x + i < width:
                            pixels[y][x + i] = frame[pos + i]
                    pos += run
                    x += run
            y -= 1
        frames.append((width, height, pixels))
    return frames


def decode(path, out, frame_index=0):
    data = io.open(path, "rb").read()
    frames = read_frames(data)
    width, height, pixels = frames[frame_index]
    palette = load_palette(r"D:\dx-mod\tools\art_src\gems_palette.bin")
    image = Image.new("RGB", (width, height), (255, 0, 255))
    put = image.load()
    for y in range(height):
        for x in range(width):
            index = pixels[y][x]
            if index != 0:
                put[x, y] = palette[index]
    image.save(out)
    print("frames:", len(frames), "frame", frame_index, "size:", width, "x", height, "->", out)


def encode_row(indices, width):
    """Encodes one row (top-down list of palette indices, 0 = transparent) as CLX runs."""
    out = bytearray()
    x = 0
    while x < width:
        value = indices[x]
        if value == 0:
            run = 0
            while x + run < width and indices[x + run] == 0 and run < 127:
                run += 1
            out.append(run)  # control < 0x80, transparent run
            x += run
            continue
        run = 0
        while x + run < width and indices[x + run] == value and run < 63:
            run += 1
        out.append(0xBF - run)  # fill
        out.append(value)
        x += run
    return bytes(out)


def encode(png_path, out_path, palette_path):
    palette = load_palette(palette_path)
    image = Image.open(png_path).convert("RGB")
    width, height = image.size
    pixels = image.load()

    lookup = {}
    for i in range(1, 256):
        lookup[palette[i]] = i

    rows = []
    for y in range(height):
        indices = []
        for x in range(width):
            rgb = pixels[x, y]
            if rgb[0] >= 250 and rgb[1] == 0 and rgb[2] >= 250:  # magenta = transparent
                indices.append(0)
                continue
            best = None
            best_distance = 1 << 30
            for i in range(1, 256):
                p = palette[i]
                distance = (p[0] - rgb[0]) ** 2 + (p[1] - rgb[1]) ** 2 + (p[2] - rgb[2]) ** 2
                if distance < best_distance:
                    best_distance = distance
                    best = i
            indices.append(best)
        rows.append(indices)

    body = bytearray()
    for y in reversed(range(height)):  # bottom to top
        body += encode_row(rows[y], width)

    frame = struct.pack("<HHH", 6, width, height) + bytes(body)
    header_size = 4 + 4 * 2
    data = struct.pack("<I", 1) + struct.pack("<I", header_size) + struct.pack("<I", header_size + len(frame)) + frame
    io.open(out_path, "wb").write(data)
    print("wrote", out_path, len(data), "bytes,", width, "x", height)


def main():
    if sys.argv[1] == "decode":
        decode(sys.argv[2], sys.argv[3], int(sys.argv[4]) if len(sys.argv) > 4 else 0)
    elif sys.argv[1] == "encode":
        encode(sys.argv[2], sys.argv[3], sys.argv[4])


main()
