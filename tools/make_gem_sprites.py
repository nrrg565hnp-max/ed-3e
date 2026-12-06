#!/usr/bin/env python3
"""Build the ed-3e gem and rune inventory artwork.

The 25 gem icons (5 kinds x 5 quality tiers) and the 12 rune icons are 28x28 pixels, the size
of one inventory cell. The game draws item icons from `data/inv/objcurs.cel`, which only covers
the vanilla items of the retail game (it lives in DIABDAT.MPQ, so ed-3e must not modify it). The
engine supports a second sheet for exactly this case: `data/inv/objcurs2.cel` plus its width
list. Frame 0 of that sheet is item cursor graphic ICURS 168, so this script emits 87 frames
(covering ICURS 168..254) and only fills the ones the gem and rune items use.

The source images are JPGs with a white background; the background is flood filled away from
the border and every remaining pixel is mapped onto the closest colour of the game palette
(`gems_palette.bin`, a dump of the town palette, see the readme in this folder).

Usage:
    python make_gem_sprites.py

Writes assets/data/inv/objcurs2.cel, assets/data/inv/objcurs2-widths.txt and a preview
montage (gems_preview.png) next to this script.
"""

import io
import os
import struct

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
SRC_DIR = os.path.join(HERE, 'art_src')
OUT_DIR = os.path.join(HERE, '..', 'assets', 'data', 'inv')
PREVIEW = os.path.join(HERE, 'gems_preview.png')
PALETTE = os.path.join(SRC_DIR, 'gems_palette.bin')

CEL_SIZE = 28
ICURS_BASE = 168
FRAME_COUNT = 87
PREVIEW_COLUMNS = 6

# The item cursor graphics that no vanilla item uses, in the order the gems are listed below.
GEM_ICURS = [169, 171, 172, 174, 175, 178, 182, 185, 201, 202, 207, 208,
             211, 212, 213, 214, 215, 216, 217, 218, 220, 221, 222, 223, 224]

# One gem per entry, in the order of GEM_ICURS: the five quality tiers of each kind.
GEMS = [
    'gem_chipped_ruby', 'gem_chipped_topaz', 'gem_chipped_amethyst', 'gem_chipped_diamond', 'gem_chipped_skull',
    'gem_cracked_ruby', 'gem_cracked_topaz', 'gem_cracked_amethyst', 'gem_cracked_diamond', 'gem_cracked_skull',
    'gem_ruby', 'gem_topaz', 'gem_amethyst', 'gem_diamond', 'gem_skull',
    'gem_flawless_ruby', 'gem_flawless_topaz', 'gem_flawless_amethyst', 'gem_flawless_diamond', 'gem_flawless_skull',
    'gem_perfect_ruby', 'gem_perfect_topaz', 'gem_perfect_amethyst', 'gem_perfect_diamond', 'gem_perfect_skull',
]

# The runes take the first twelve of the reserved artwork slots (ICURS_EXTRA_1 .. ICURS_EXTRA_12).
RUNE_ICURS = [227, 228, 229, 230, 231, 232, 233, 234, 235, 236, 237, 238]

# One rune per entry, in the order of RUNE_ICURS: rune 1 (Ar) .. rune 12 (Myrren).
RUNES = [
    'rune_ar', 'rune_en', 'rune_is', 'rune_om', 'rune_vor', 'rune_ren',
    'rune_kael', 'rune_zur', 'rune_tharn', 'rune_velm', 'rune_zorak', 'rune_myrren',
]

SPRITES = list(zip(GEM_ICURS, GEMS)) + list(zip(RUNE_ICURS, RUNES))


def load_palette():
    raw = io.open(PALETTE, 'rb').read()
    if len(raw) != 768:
        raise SystemExit('gems_palette.bin must be 768 bytes')
    return [(raw[i * 3], raw[i * 3 + 1], raw[i * 3 + 2]) for i in range(256)]


def is_background(rgb):
    return min(rgb) >= 225


def nearest_index(colors, rgb):
    best = 1
    best_dist = 1 << 30
    for i in range(1, 256):
        r, g, b = colors[i]
        distance = (r - rgb[0]) ** 2 + (g - rgb[1]) ** 2 + (b - rgb[2]) ** 2
        if distance < best_dist:
            best_dist = distance
            best = i
    return best


def load_sprite(colors, name):
    image = Image.open(os.path.join(SRC_DIR, name + '.jpg')).convert('RGB')
    if image.size != (CEL_SIZE, CEL_SIZE):
        raise SystemExit('%s must be %dx%d, not %s' % (name, CEL_SIZE, CEL_SIZE, image.size))
    pixels = image.load()

    # Flood fill the white background from the border so highlights inside the sprite survive.
    transparent = [[False] * CEL_SIZE for _ in range(CEL_SIZE)]
    stack = []
    for i in range(CEL_SIZE):
        stack.extend(((i, 0), (i, CEL_SIZE - 1), (0, i), (CEL_SIZE - 1, i)))
    while stack:
        x, y = stack.pop()
        if x < 0 or y < 0 or x >= CEL_SIZE or y >= CEL_SIZE:
            continue
        if transparent[y][x] or not is_background(pixels[x, y]):
            continue
        transparent[y][x] = True
        stack.extend(((x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)))

    indices = [[0] * CEL_SIZE for _ in range(CEL_SIZE)]
    for y in range(CEL_SIZE):
        for x in range(CEL_SIZE):
            if not transparent[y][x]:
                indices[y][x] = nearest_index(colors, pixels[x, y])
    return transparent, indices


def encode_frame(width, height, transparent, indices):
    """A CEL frame: the 10 byte frame header followed by one RLE encoded line per row.

    The lines of a Diablo CEL are stored bottom to top (the first line of the frame data is the
    lowest row of the picture), so they are emitted in reverse here.
    """
    out = bytearray(struct.pack('<HHHI', 10, width, height, 0))
    for y in reversed(range(height)):
        run_start = 0
        run_transparent = transparent[y][0]
        for x in range(1, width + 1):
            is_transparent = transparent[y][x] if x < width else not run_transparent
            if x < width and is_transparent == run_transparent:
                continue
            length = x - run_start
            if length > 0:
                if run_transparent:
                    out.append(256 - length)
                else:
                    out.append(length)
                    out += bytes(indices[y][run_start:x])
            run_start = x
            run_transparent = is_transparent
    return bytes(out)


def main():
    colors = load_palette()
    empty = encode_frame(1, 1, [[True]], [[0]])

    rows = (len(SPRITES) + PREVIEW_COLUMNS - 1) // PREVIEW_COLUMNS
    preview = Image.new('RGB', ((CEL_SIZE + 6) * PREVIEW_COLUMNS, (CEL_SIZE + 6) * rows), (24, 24, 24))

    bodies = {}
    for order, (icurs, name) in enumerate(SPRITES):
        transparent, indices = load_sprite(colors, name)
        bodies[icurs - ICURS_BASE] = encode_frame(CEL_SIZE, CEL_SIZE, transparent, indices)
        tile = Image.new('RGB', (CEL_SIZE, CEL_SIZE), (24, 24, 24))
        tile_pixels = tile.load()
        for y in range(CEL_SIZE):
            for x in range(CEL_SIZE):
                if not transparent[y][x]:
                    tile_pixels[x, y] = colors[indices[y][x]]
        preview.paste(tile, ((order % PREVIEW_COLUMNS) * (CEL_SIZE + 6), (order // PREVIEW_COLUMNS) * (CEL_SIZE + 6)))

    header_size = 4 + 4 * (FRAME_COUNT + 1)
    frames = [bodies.get(frame, empty) for frame in range(FRAME_COUNT)]
    data = bytearray(struct.pack('<I', FRAME_COUNT))
    offset = header_size
    for body in frames:
        data += struct.pack('<I', offset)
        offset += len(body)
    data += struct.pack('<I', offset)
    for body in frames:
        data += body

    os.makedirs(OUT_DIR, exist_ok=True)
    io.open(os.path.join(OUT_DIR, 'objcurs2.cel'), 'wb').write(bytes(data))
    widths = ''.join('%d\r\n' % (CEL_SIZE if frame in bodies else 1) for frame in range(FRAME_COUNT))
    io.open(os.path.join(OUT_DIR, 'objcurs2-widths.txt'), 'w', encoding='ascii', newline='').write(widths)
    preview.resize((preview.width * 3, preview.height * 3), Image.NEAREST).save(PREVIEW)
    print('wrote objcurs2.cel (%d bytes, %d filled frames) and objcurs2-widths.txt' % (len(data), len(bodies)))
    print('preview:', PREVIEW)


main()
