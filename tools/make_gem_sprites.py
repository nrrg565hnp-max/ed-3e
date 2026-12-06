#!/usr/bin/env python3
"""Build the ed-3e gem and rune inventory artwork - drawn from scratch, no ripped art.

The 25 gem icons (5 kinds x 5 quality tiers) and the 12 rune icons are 28x28 pixels, the size of
one inventory cell. The game draws item icons from `data/inv/objcurs.cel`, which only covers the
vanilla items of the retail game (it lives in DIABDAT.MPQ, so ed-3e must not modify it). The
engine supports a second sheet for exactly this case: `data/inv/objcurs2.cel` plus its width
list. Frame 0 of that sheet is item cursor graphic ICURS 168, so this script emits 87 frames
(covering ICURS 168..254) and only fills the ones the gem and rune items use.

Everything here is original pixel art composed from polygons and the game palette
(`gems_palette.bin`, a dump of the town palette): a faceted stone per gem kind, scaled and
detailed by quality tier, and a carved stone tablet with a glyph per rune.

Usage:
    python make_gem_sprites.py

Writes assets/data/inv/objcurs2.cel, assets/data/inv/objcurs2-widths.txt and a preview
montage (gems_preview.png) next to this script.
"""

import io
import math
import os
import struct

from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
SRC_DIR = os.path.join(HERE, 'art_src')
OUT_DIR = os.path.join(HERE, '..', 'assets', 'data', 'inv')
PREVIEW = os.path.join(HERE, 'gems_preview.png')
PALETTE = os.path.join(SRC_DIR, 'gems_palette.bin')

CEL_SIZE = 28
ICURS_BASE = 168
FRAME_COUNT = 87
PREVIEW_COLUMNS = 6
TRANSPARENT = (255, 0, 255)

# The item cursor graphics that no vanilla item uses, in the order the gems are listed below.
GEM_ICURS = [169, 171, 172, 174, 175, 178, 182, 185, 201, 202, 207, 208,
             211, 212, 213, 214, 215, 216, 217, 218, 220, 221, 222, 223, 224]

# The runes take the first twelve of the reserved artwork slots (ICURS_EXTRA_1 .. ICURS_EXTRA_12).
RUNE_ICURS = [227, 228, 229, 230, 231, 232, 233, 234, 235, 236, 237, 238]

# Per gem kind: (outline, dark facet, mid facet, light facet, sparkle). All of them are plain
# colours that map cleanly onto the game palette.
GEM_COLORS = {
    'ruby': ((60, 6, 8), (120, 12, 18), (185, 28, 30), (235, 90, 80), (255, 190, 180)),
    'topaz': ((62, 44, 6), (130, 92, 12), (196, 150, 26), (240, 208, 70), (255, 248, 180)),
    'amethyst': ((44, 14, 58), (92, 32, 116), (146, 66, 172), (198, 128, 222), (240, 205, 250)),
    'diamond': ((34, 52, 66), (78, 112, 134), (140, 176, 198), (198, 224, 238), (255, 255, 255)),
    'skull': ((52, 48, 40), (120, 114, 98), (172, 166, 146), (216, 210, 190), (250, 246, 232)),
}

GEM_KINDS = ['ruby', 'topaz', 'amethyst', 'diamond', 'skull']
GEM_TIERS = ['chipped', 'cracked', 'normal', 'flawless', 'perfect']
TIER_DIAMETER = {0: 13, 1: 16, 2: 19, 3: 22, 4: 25}

# One Rune glyph per rune: a list of polylines in a 0..1 square (x right, y down).
RUNE_GLYPHS = [
    # 1 Ar
    [[(0.5, 0.05), (0.5, 0.95)], [(0.2, 0.35), (0.5, 0.05), (0.8, 0.35)]],
    # 2 En
    [[(0.15, 0.9), (0.15, 0.1), (0.5, 0.45), (0.85, 0.1), (0.85, 0.9), (0.15, 0.9)]],
    # 3 Is
    [[(0.5, 0.05), (0.5, 0.7)], [(0.3, 0.95), (0.5, 0.7), (0.7, 0.95)]],
    # 4 Om
    [[(0.2, 0.2), (0.8, 0.2)], [(0.5, 0.2), (0.5, 0.85)], [(0.3, 0.62), (0.5, 0.85), (0.7, 0.62)]],
    # 5 Vor
    [[(0.12, 0.15), (0.5, 0.15)], [(0.5, 0.15), (0.5, 0.85)], [(0.5, 0.38), (0.85, 0.38), (0.85, 0.85)]],
    # 6 Ren
    [[(0.5, 0.05), (0.85, 0.35), (0.5, 0.65), (0.15, 0.35), (0.5, 0.05)]],
    # 7 Kael
    [[(0.2, 0.1), (0.2, 0.9)], [(0.2, 0.5), (0.8, 0.1)], [(0.2, 0.5), (0.8, 0.9)]],
    # 8 Zur
    [[(0.15, 0.15), (0.85, 0.15)], [(0.15, 0.5), (0.85, 0.5)], [(0.15, 0.85), (0.85, 0.85)],
     [(0.5, 0.15), (0.5, 0.85)]],
    # 9 Tharn
    [[(0.5, 0.05), (0.5, 0.95)], [(0.18, 0.35), (0.82, 0.35)], [(0.18, 0.62), (0.82, 0.62)]],
    # 10 Velm
    [[(0.15, 0.85), (0.15, 0.15), (0.85, 0.15)], [(0.85, 0.15), (0.85, 0.85), (0.15, 0.85)],
     [(0.35, 0.5), (0.65, 0.5)]],
    # 11 Zorak
    [[(0.15, 0.1), (0.85, 0.9)], [(0.85, 0.1), (0.15, 0.9)], [(0.5, 0.2), (0.8, 0.5), (0.5, 0.8), (0.2, 0.5), (0.5, 0.2)]],
    # 12 Myrren
    [[(0.5, 0.05), (0.85, 0.5), (0.5, 0.95), (0.15, 0.5), (0.5, 0.05)], [(0.5, 0.3), (0.5, 0.7)]],
]

# Rune tablet colours per tier (four runes each).
RUNE_TIER_COLORS = {
    0: ((46, 30, 20), (104, 62, 34), (168, 88, 44), (226, 140, 70)),   # copper
    1: ((34, 38, 44), (96, 104, 116), (158, 168, 180), (222, 230, 240)),  # silver
    2: ((48, 38, 12), (116, 92, 20), (186, 150, 40), (246, 214, 96)),  # gold
}


def load_palette():
    raw = io.open(PALETTE, 'rb').read()
    if len(raw) != 768:
        raise SystemExit('gems_palette.bin must be 768 bytes')
    return [(raw[i * 3], raw[i * 3 + 1], raw[i * 3 + 2]) for i in range(256)]


PAL = load_palette()
# Lookup cache: nearest palette index for a colour (1..255, 0 stays transparent).
_CACHE = {}


def pal_index(rgb):
    if rgb[0] >= 250 and rgb[1] == 0 and rgb[2] >= 250:
        return 0
    key = (rgb[0] >> 2, rgb[1] >> 2, rgb[2] >> 2)
    hit = _CACHE.get(key)
    if hit is not None:
        return hit
    best = 1
    best_distance = 1 << 30
    for i in range(1, 256):
        p = PAL[i]
        distance = (p[0] - rgb[0]) ** 2 + (p[1] - rgb[1]) ** 2 + (p[2] - rgb[2]) ** 2
        if distance < best_distance:
            best_distance = distance
            best = i
    _CACHE[key] = best
    return best


def octagon(cx, cy, radius, jitter=0):
    points = []
    for i in range(8):
        angle = math.pi / 8 + i * math.pi / 4
        length = radius + (jitter if i % 2 == 0 else -jitter)
        points.append((cx + length * math.cos(angle), cy + length * math.sin(angle)))
    return points


def draw_gem(kind, tier):
    image = Image.new('RGB', (CEL_SIZE, CEL_SIZE), TRANSPARENT)
    draw = ImageDraw.Draw(image)
    outline, dark, mid, light, sparkle = GEM_COLORS[kind]
    diameter = TIER_DIAMETER[tier]
    radius = diameter / 2.0
    cx, cy = CEL_SIZE / 2.0, CEL_SIZE / 2.0 + 0.5
    jitter = 1.6 if tier == 0 else 0.0

    if kind == 'skull':
        # A little skull: cranium, jaw, two sockets, a nose and teeth.
        r = radius
        draw.ellipse([cx - r, cy - r * 1.05, cx + r, cy + r * 0.55], fill=mid, outline=outline)
        draw.ellipse([cx - r * 0.62, cy - r * 0.98, cx + r * 0.62, cy - r * 0.1], fill=light)
        jaw = r * 0.72
        draw.rectangle([cx - jaw, cy + r * 0.35, cx + jaw, cy + r * 0.95], fill=mid, outline=outline)
        eye = max(1.4, r * 0.3)
        draw.ellipse([cx - r * 0.55 - eye, cy - r * 0.3 - eye, cx - r * 0.55 + eye, cy - r * 0.3 + eye], fill=outline)
        draw.ellipse([cx + r * 0.55 - eye, cy - r * 0.3 - eye, cx + r * 0.55 + eye, cy - r * 0.3 + eye], fill=outline)
        draw.polygon([(cx, cy + r * 0.05), (cx - r * 0.18, cy + r * 0.32), (cx + r * 0.18, cy + r * 0.32)], fill=outline)
        for i in range(-2, 3):
            x = cx + i * r * 0.3
            draw.line([(x, cy + r * 0.42), (x, cy + r * 0.9)], fill=outline)
        return image

    stone = octagon(cx, cy, radius, jitter)
    draw.polygon(stone, fill=mid, outline=outline)
    # Table (the flat top facet) and the two side facets.
    table = octagon(cx - radius * 0.12, cy - radius * 0.16, radius * 0.55, 0)
    draw.polygon(table, fill=light, outline=outline)
    draw.polygon([stone[5], stone[6], stone[7], (cx, cy + radius * 0.2)], fill=dark, outline=outline)
    draw.polygon([stone[1], stone[2], (cx + radius * 0.85, cy + radius * 0.3)], fill=dark, outline=outline)
    # Highlight on the upper left.
    draw.line([(cx - radius * 0.5, cy - radius * 0.55), (cx - radius * 0.15, cy - radius * 0.75)], fill=sparkle)
    if tier == 1:
        # A crack running down the stone (the "cracked" tier).
        draw.line([(cx + radius * 0.35, cy - radius * 0.7), (cx + radius * 0.05, cy - radius * 0.1),
                   (cx + radius * 0.25, cy + radius * 0.35), (cx + radius * 0.05, cy + radius * 0.8)], fill=outline)
    if tier >= 3:
        draw.line([(cx - radius * 0.75, cy + radius * 0.2), (cx - radius * 0.45, cy + radius * 0.55)], fill=sparkle)
    if tier == 4:
        # Small four point star sparkle on the table.
        sx, sy, s = cx - radius * 0.1, cy - radius * 0.2, radius * 0.3
        draw.line([(sx - s, sy), (sx + s, sy)], fill=sparkle)
        draw.line([(sx, sy - s), (sx, sy + s)], fill=sparkle)
    return image


def draw_rune(index):
    image = Image.new('RGB', (CEL_SIZE, CEL_SIZE), TRANSPARENT)
    draw = ImageDraw.Draw(image)
    tier = index // 4
    outline, dark, mid, light = RUNE_TIER_COLORS[tier]
    # Stone tablet.
    left, top, right, bottom = 4, 2, 24, 26
    draw.rectangle([left, top, right, bottom], fill=mid, outline=outline)
    draw.line([(left + 1, top + 1), (right - 1, top + 1)], fill=light)
    draw.line([(left + 1, top + 1), (left + 1, bottom - 1)], fill=light)
    draw.line([(left + 1, bottom - 1), (right - 1, bottom - 1)], fill=dark)
    draw.line([(right - 1, top + 1), (right - 1, bottom - 1)], fill=dark)
    draw.rectangle([left + 3, top + 3, right - 3, bottom - 3], fill=dark)
    # Glyph.
    glyph = RUNE_GLYPHS[index]
    gx, gy, gw, gh = left + 4, top + 4, right - left - 8, bottom - top - 8

    def to_px(point):
        return (gx + point[0] * gw, gy + point[1] * gh)

    for polyline in glyph:
        points = [to_px(p) for p in polyline]
        if len(points) > 1:
            draw.line(points, fill=outline, width=3)
    for polyline in glyph:
        points = [to_px(p) for p in polyline]
        if len(points) > 1:
            draw.line(points, fill=light, width=1)
    return image


def encode_frame(width, height, transparent, indices):
    """A CEL frame: the 10 byte frame header followed by one RLE encoded line per row.

    The lines of a Diablo CEL are stored bottom to top (the first line of the frame data is the
    bottom line of the image).
    """
    body = bytearray()
    for y in range(height - 1, -1, -1):
        x = 0
        while x < width:
            if transparent[y][x]:
                run = 0
                while x + run < width and transparent[y][x + run] and run < 127:
                    run += 1
                body.append(256 - run)
                x += run
            else:
                run = 0
                while x + run < width and not transparent[y][x + run] and run < 127:
                    run += 1
                body.append(run)
                for i in range(run):
                    body.append(indices[y][x + i])
                x += run
    header = struct.pack('<HHHI', 10, width, height, 0)
    return header + bytes(body)


def image_to_cel(image):
    width, height = image.size
    px = image.load()
    indices = [[0] * width for _ in range(height)]
    transparent = [[True] * width for _ in range(height)]
    for y in range(height):
        for x in range(width):
            index = pal_index(px[x, y])
            indices[y][x] = index
            transparent[y][x] = index == 0
    return encode_frame(width, height, transparent, indices)


def main():
    sprites = [('gem_%s_%s' % (tier, kind), draw_gem(kind, tier))
               for tier in range(5) for kind in GEM_KINDS]
    sprites += [('rune_%02d' % (index + 1), draw_rune(index)) for index in range(12)]

    bodies = {}
    empty = encode_frame(1, 1, [[True]], [[0]])
    for order, (name, image) in enumerate(sprites):
        if order < 25:
            icurs = GEM_ICURS[order]
        else:
            icurs = RUNE_ICURS[order - 25]
        bodies[icurs - ICURS_BASE] = image_to_cel(image)

    frames = [bodies.get(frame, empty) for frame in range(FRAME_COUNT)]
    header_size = 4 + 4 * (FRAME_COUNT + 1)
    data = bytearray(struct.pack('<I', FRAME_COUNT))
    offset = header_size
    for frame in frames:
        data += struct.pack('<I', offset)
        offset += len(frame)
    data += struct.pack('<I', offset)
    for frame in frames:
        data += frame

    out_cel = os.path.join(OUT_DIR, 'objcurs2.cel')
    out_widths = os.path.join(OUT_DIR, 'objcurs2-widths.txt')
    io.open(out_cel, 'wb').write(bytes(data))
    # The width list is a text file (one decimal width per frame), like the engine's own lists.
    lines = []
    for icurs in range(ICURS_BASE, ICURS_BASE + FRAME_COUNT):
        frame = icurs - ICURS_BASE
        lines.append('1' if frame not in bodies else str(CEL_SIZE))
    io.open(out_widths, 'w', encoding='ascii', newline='\r\n').write('\r\n'.join(lines) + '\r\n')
    print('wrote', out_cel, len(data), 'bytes,', FRAME_COUNT, 'frames')
    print('wrote', out_widths, len('\r\n'.join(lines)), 'bytes')

    # Preview montage: 5 columns of gems, then the runes.
    columns = PREVIEW_COLUMNS
    rows = (len(sprites) + columns - 1) // columns
    preview = Image.new('RGB', (columns * CEL_SIZE, rows * CEL_SIZE), (24, 24, 28))
    for order, (name, image) in enumerate(sprites):
        preview.paste(image, ((order % columns) * CEL_SIZE, (order // columns) * CEL_SIZE))
    preview = preview.resize((preview.width * 4, preview.height * 4), Image.NEAREST)
    preview.save(PREVIEW)
    print('preview:', PREVIEW)


main()
