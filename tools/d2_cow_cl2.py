"""Convert decoded Diablo II DCC animations into Diablo 1 monster CL2 files.

CL2 (one file per animation) layout used by this mod's engine:
  u32 group offset [8]                (one group per direction, relative to file start)
  per group: u32 numFrames, u32 frame offsets (relative to the group, numFrames+1 entries)
  per frame: u16 header size (6), u16 unused, u16 height, then CLX style RLE rows

Every frame is a canvas of the monster's sprite width; colours are quantized from the Diablo II
palette to the Diablo 1 palette extracted from DIABDAT.MPQ.

Usage: python d2_cow_cl2.py <dcc dir> <d1 palette> <d2 palette> <out dir>
"""

import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import d2_dcc  # noqa: E402

# Canvas width of every cow frame. Diablo 1 centres a monster sprite on its tile with
# `CalculateSpriteTileCenterX(width)`, so the canvas width is free as long as every animation of
# the monster uses the same one (the engine decodes the files with `monsterData.width`). 256 is
# wide enough for the halberd the cows carry: at 128 the weapon swings would be cut in half.
SPRITE_WIDTH = 256
TRANSPARENT = 0

# Animation letter -> DCC file name suffix (neutral / walk / attack1 / get hit / death).
ANIMATIONS = {
    "n": "NUHTH",
    "w": "WLHTH",
    "a": "A1HTH",
    "h": "GHHTH",
    "d": "DTHTH",
}

# Diablo II direction order to Diablo 1 direction order (both use 8 slices, but D1 starts at south
# and walks clockwise; D2 starts at south-west-ish). Kept as an identity map until checked in game.
DIRECTION_MAP = [0, 1, 2, 3, 4, 5, 6, 7]


def load_palette(path):
    data = open(path, "rb").read()
    return [(data[i * 3], data[i * 3 + 1], data[i * 3 + 2]) for i in range(256)]


def nearest(palette, color):
    best = 1
    best_distance = 1 << 30
    red, green, blue = color
    for index in range(1, 256):
        cr, cg, cb = palette[index]
        distance = (cr - red) ** 2 + (cg - green) ** 2 + (cb - blue) ** 2
        if distance < best_distance:
            best_distance = distance
            best = index
            if distance == 0:
                break
    return best


def build_color_map(d2_palette, d1_palette):
    table = [0] * 256
    for index in range(1, 256):
        table[index] = nearest(d1_palette, d2_palette[index])
    return table


def encode_rows(pixels, width, height):
    out = bytearray()
    # Diablo II frames are stored bottom-up while Diablo 1 sprites are top-down, so the rows
    # have to be written in reverse order or the monster is drawn upside down.
    for row in reversed(range(height)):
        line = pixels[row * width:(row + 1) * width]
        x = 0
        while x < width:
            if line[x] == TRANSPARENT:
                run = 0
                while run < width - x and run < 127 and line[x + run] == TRANSPARENT:
                    run += 1
                out.append(run)
            else:
                run = 0
                while run < width - x and run < 65 and line[x + run] != TRANSPARENT:
                    run += 1
                out.append(256 - run)
                out.extend(line[x:x + run])
            x += run
    return bytes(out)


def build_group(frames, color_map):
    """frames: list of (width, height, pixels). Returns the group bytes."""
    encoded = []
    for width, height, pixels in frames:
        mapped = [color_map[value] if value != 0 else 0 for value in pixels]
        rows = encode_rows(mapped, width, height)
        header = struct.pack("<HHH", 6, width, height)
        encoded.append(header + rows)

    count = len(encoded)
    offsets = [4 + 4 * (count + 1)]
    for frame in encoded:
        offsets.append(offsets[-1] + len(frame))
    group = struct.pack("<I", count) + b"".join(struct.pack("<I", offsets[i]) for i in range(count + 1))
    group += b"".join(encoded)
    return group


def place(frame, color_map):
    """Centres a decoded DCC frame on the fixed width canvas."""
    box_width = frame["box"][2]
    height = frame["box"][3]
    pixels = frame["pixels"]
    canvas = [0] * (SPRITE_WIDTH * height)
    left = max(0, (SPRITE_WIDTH - box_width) // 2)
    for y in range(height):
        for x in range(box_width):
            value = pixels[y * box_width + x]
            if value == 0:
                continue
            canvas[y * SPRITE_WIDTH + left + x] = value
    return SPRITE_WIDTH, height, canvas


def remap_directions(groups):
    """Diablo II numbers its 8 directions differently from Diablo 1.

    Without this the monsters walk backwards: Diablo 1 direction `d` has to show the
    Diablo II direction `(d + 4) % 8`.
    """
    return [groups[(i + 4) % len(groups)] for i in range(len(groups))]


def write_cl2(path, groups):
    header = b"".join(struct.pack("<I", 0) for _ in range(8))
    body = bytearray()
    offsets = []
    for group in groups:
        offsets.append(len(header) + len(body))
        body.extend(group)
    header = b"".join(struct.pack("<I", value) for value in offsets)
    with open(path, "wb") as handle:
        handle.write(header + bytes(body))


def write_and_check(path, groups):
    """Writes the CL2 and refuses to leave a broken file behind.

    The engine decodes a frame until it reaches the frame's end, so a frame whose runs do not add up
    to `width` pixels per line makes it read past the sprite data; the garbage that produces is
    drawn as pixels outside the back buffer. A malformed file is therefore deleted instead of
    written.
    """
    import validate_cl2  # noqa: E402  (local import keeps the module importable on its own)

    write_cl2(path, groups)
    problems, frames, heights = validate_cl2.check(path, SPRITE_WIDTH)
    if problems:
        os.remove(path)
        raise SystemExit("refusing to write a broken CL2 (%s): %s" % (path, problems[0]))
    return os.path.getsize(path)


def main():
    dcc_dir, d1_palette_path, d2_palette_path, out_dir = sys.argv[1:5]
    os.makedirs(out_dir, exist_ok=True)
    d1_palette = load_palette(d1_palette_path)
    d2_palette = load_palette(d2_palette_path)
    color_map = build_color_map(d2_palette, d1_palette)

    for letter, suffix in ANIMATIONS.items():
        path = os.path.join(dcc_dir, "ECTRLIT" + suffix + ".dcc")
        if not os.path.exists(path):
            print("missing", path)
            continue
        dcc = d2_dcc.decode_file(path)
        groups = []
        for direction in range(8):
            pattern = dcc["dirs"][DIRECTION_MAP[direction]]
            frames = [place({"box": pattern.box, "pixels": frame.pixels}, color_map) for frame in pattern.frames]
            groups.append(build_group(frames, color_map))
        target = os.path.join(out_dir, "cow" + letter + ".cl2")
        write_cl2(target, groups)
        total = write_and_check(target, groups)
        print("%-12s %-10s frames %s  %d bytes" % (os.path.basename(target), letter, [len(g["dirs"][0].frames) for g in [dcc]], total))


if __name__ == "__main__":
    main()
