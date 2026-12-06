#!/usr/bin/env python3
"""Draw ed-3e's own spell icons for the three spells the base game has no artwork for.

Warp (扭曲), Lightning Wall (闪电墙) and Ring of Fire (火环) only ever had artwork in the Hellfire
expansion. ed-3e does not ship Blizzard's sheets (the player's own DIABDAT.MPQ provides every
vanilla icon through `data/spelicon.cel`), so the three extra icons are drawn here and shipped as
their own small sheet: `data/ed3e/spellicons.clx`, six frames (three 56x56 large icons, then the
three 28x28 small ones), index 0 = transparent.

Everything is composed from polygons and arcs and mapped to the game palette
(`art_src/gems_palette.bin`, a dump of the town palette).

Usage:
    python make_spell_icons.py

Writes assets/data/ed3e/spellicons.clx and a preview (spellicons_preview.png) next to this script.
"""

import io
import math
import os
import struct

from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
OUT_DIR = os.path.join(HERE, '..', 'assets', 'data', 'ed3e')
PREVIEW = os.path.join(HERE, 'spellicons_preview.png')
PALETTE = os.path.join(HERE, 'art_src', 'gems_palette.bin')

LARGE = 56
SMALL = 28
TRANSPARENT = (255, 0, 255)

# Colours (all mapped onto the palette afterwards).
VIOLET_DARK = (44, 20, 78)
VIOLET = (96, 58, 160)
VIOLET_LIGHT = (168, 132, 232)
CYAN = (150, 226, 246)
WHITE = (250, 250, 255)

STONE_DARK = (46, 44, 42)
STONE = (96, 92, 86)
STONE_LIGHT = (158, 152, 140)
BOLT = (255, 246, 170)
BOLT_CORE = (255, 255, 255)
GLOW = (252, 214, 96)

FIRE_DARK = (108, 20, 8)
FIRE = (206, 64, 16)
FIRE_LIGHT = (250, 148, 32)
FIRE_HOT = (255, 232, 128)


def load_palette():
    raw = io.open(PALETTE, 'rb').read()
    if len(raw) != 768:
        raise SystemExit('gems_palette.bin must be 768 bytes')
    return [(raw[i * 3], raw[i * 3 + 1], raw[i * 3 + 2]) for i in range(256)]


PAL = load_palette()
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


def spiral(draw, cx, cy, size, width_scale=1.0):
    """Draws a vortex: three spiral arms and a bright core."""
    max_radius = size * 0.44
    steps = 40
    for arm in range(3):
        phase = arm * (2 * math.pi / 3)
        points = []
        for step in range(steps + 1):
            t = step / steps
            radius = max_radius * (1.0 - 0.82 * t)
            angle = phase + t * 2.2 * math.pi
            points.append((cx + radius * math.cos(angle), cy + radius * math.sin(angle)))
        draw.line(points, fill=VIOLET_DARK, width=max(2, int(5 * width_scale)))
    for arm in range(3):
        phase = arm * (2 * math.pi / 3)
        points = []
        for step in range(steps + 1):
            t = step / steps
            radius = max_radius * (1.0 - 0.82 * t)
            angle = phase + t * 2.2 * math.pi
            points.append((cx + radius * math.cos(angle), cy + radius * math.sin(angle)))
        draw.line(points, fill=VIOLET, width=max(1, int(3 * width_scale)))
    for arm in range(3):
        phase = arm * (2 * math.pi / 3) + 0.5
        points = []
        for step in range(0, steps + 1, 2):
            t = step / steps
            radius = max_radius * (1.0 - 0.82 * t)
            angle = phase + t * 2.2 * math.pi
            points.append((cx + radius * math.cos(angle), cy + radius * math.sin(angle)))
        if len(points) > 1:
            draw.line(points, fill=VIOLET_LIGHT, width=max(1, int(width_scale)))
    core = max(2.0, size * 0.06)
    draw.ellipse([cx - core, cy - core, cx + core, cy + core], fill=WHITE)
    draw.ellipse([cx - core * 2.2, cy - core * 2.2, cx + core * 2.2, cy + core * 2.2], outline=CYAN)


def lightning_wall(draw, cx, cy, size):
    """A low stone wall with three lightning bolts standing in front of it."""
    left = cx - size * 0.42
    right = cx + size * 0.42
    top = cy - size * 0.1
    bottom = cy + size * 0.44
    rows = 3
    row_height = (bottom - top) / rows
    draw.rectangle([left, top, right, bottom], fill=STONE, outline=STONE_DARK)
    for row in range(rows):
        y = top + row * row_height
        draw.line([(left, y), (right, y)], fill=STONE_DARK)
        offset = 0 if row % 2 == 0 else (right - left) / 6.0
        x = left + offset
        while x < right:
            draw.line([(x, y), (x, y + row_height)], fill=STONE_DARK)
            x += (right - left) / 3.0
    draw.line([(left, top), (right, top)], fill=STONE_LIGHT)
    # Three bolts.
    for index in range(3):
        bx = cx + (index - 1) * size * 0.24
        points = [
            (bx, cy - size * 0.42),
            (bx - size * 0.06, cy - size * 0.16),
            (bx + size * 0.03, cy - size * 0.12),
            (bx - size * 0.05, cy + size * 0.1),
            (bx + size * 0.04, cy + size * 0.16),
            (bx - size * 0.03, cy + size * 0.4),
        ]
        draw.line(points, fill=GLOW, width=max(3, int(size * 0.09)))
        draw.line(points, fill=BOLT, width=max(2, int(size * 0.05)))
        draw.line(points, fill=BOLT_CORE, width=1)


def ring_of_fire(draw, cx, cy, size):
    """A ring of flame tongues with a dark, hot core."""
    outer = size * 0.44
    inner = size * 0.2
    flames = 10
    for index in range(flames):
        angle = index * (2 * math.pi / flames)
        base_a = angle - 0.28
        base_b = angle + 0.28
        tip_r = outer * (1.0 if index % 2 == 0 else 0.82)
        base_r = outer * 0.62
        p1 = (cx + base_r * math.cos(base_a), cy + base_r * math.sin(base_a))
        p2 = (cx + base_r * math.cos(base_b), cy + base_r * math.sin(base_b))
        tip = (cx + tip_r * math.cos(angle), cy + tip_r * math.sin(angle))
        draw.polygon([p1, tip, p2], fill=FIRE, outline=FIRE_DARK)
        mid_r = (base_r + tip_r) / 2.0
        mid = (cx + mid_r * math.cos(angle), cy + mid_r * math.sin(angle))
        draw.polygon([p1, mid, p2], fill=FIRE_LIGHT)
        hot = (cx + (base_r + tip_r) * 0.55 * math.cos(angle), cy + (base_r + tip_r) * 0.55 * math.sin(angle))
        draw.line([(cx + inner * 0.9 * math.cos(angle), cy + inner * 0.9 * math.sin(angle)), hot], fill=FIRE_HOT)
    draw.ellipse([cx - outer * 0.62, cy - outer * 0.62, cx + outer * 0.62, cy + outer * 0.62], outline=FIRE_DARK)
    draw.ellipse([cx - inner, cy - inner, cx + inner, cy + inner], fill=(24, 8, 4), outline=FIRE)
    draw.ellipse([cx - inner * 0.55, cy - inner * 0.55, cx + inner * 0.55, cy + inner * 0.55], fill=FIRE_HOT)


def draw_icon(kind, size):
    image = Image.new('RGB', (size, size), TRANSPARENT)
    draw = ImageDraw.Draw(image)
    cx, cy = size / 2.0, size / 2.0
    scale = size / float(LARGE)
    if kind == 'warp':
        spiral(draw, cx, cy, size, max(0.6, scale))
    elif kind == 'lightning_wall':
        lightning_wall(draw, cx, cy, size)
    else:
        ring_of_fire(draw, cx, cy, size)
    return image


def encode_row(indices, width):
    out = bytearray()
    x = 0
    while x < width:
        value = indices[x]
        run = 0
        while x + run < width and indices[x + run] == value and run < 63:
            run += 1
        out.append(0xBF - run)  # opaque fill
        out.append(value)
        x += run
    return bytes(out)


def encode_clx(images):
    """CLX list: uint32 count, count+1 offsets, then per frame a 6 byte header + CL2 data."""
    frames = []
    for image in images:
        width, height = image.size
        px = image.load()
        body = bytearray()
        for y in reversed(range(height)):
            indices = [0] * width
            transparent = [True] * width
            for x in range(width):
                index = pal_index(px[x, y])
                indices[x] = index
                transparent[x] = index == 0
            # Encode the row as CLX runs: transparent runs below 0x80, opaque fills above.
            row = bytearray()
            x = 0
            while x < width:
                if transparent[x]:
                    run = 0
                    while x + run < width and transparent[x + run] and run < 127:
                        run += 1
                    row.append(run)
                    x += run
                else:
                    value = indices[x]
                    run = 0
                    while x + run < width and not transparent[x + run] and indices[x + run] == value and run < 63:
                        run += 1
                    row.append(0xBF - run)
                    row.append(value)
                    x += run
            body += row
        frames.append(struct.pack('<HHH', 6, width, height) + bytes(body))
    header = 4 + 4 * (len(frames) + 1)
    data = bytearray(struct.pack('<I', len(frames)))
    offset = header
    for frame in frames:
        data += struct.pack('<I', offset)
        offset += len(frame)
    data += struct.pack('<I', offset)
    for frame in frames:
        data += frame
    return bytes(data)


def main():
    kinds = ['warp', 'lightning_wall', 'ring_of_fire']
    images = [draw_icon(kind, LARGE) for kind in kinds] + [draw_icon(kind, SMALL) for kind in kinds]
    os.makedirs(OUT_DIR, exist_ok=True)
    data = encode_clx(images)
    out = os.path.join(OUT_DIR, 'spellicons.clx')
    io.open(out, 'wb').write(data)
    print('wrote', out, len(data), 'bytes,', len(images), 'frames')

    preview = Image.new('RGB', (LARGE * 3, LARGE + SMALL + 8), (24, 24, 28))
    for index, kind in enumerate(kinds):
        preview.paste(images[index], (index * LARGE, 0))
    for index, kind in enumerate(kinds):
        preview.paste(images[3 + index], (index * LARGE, LARGE + 8))
    preview = preview.resize((preview.width * 3, preview.height * 3), Image.NEAREST)
    preview.save(PREVIEW)
    print('preview:', PREVIEW)


main()
