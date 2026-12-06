"""Build the smith's combine ("合成") panel artwork.

The panel imitates the Horadric Cube window: a dark stone frame with gold trim and an inner
3 columns x 4 rows grid of item cells, plus a button strip along the bottom.

The cells are 28 x 28 pixels on a 29 pixel pitch, exactly like the Diablo inventory, so an item
drawn in the grid keeps its real inventory footprint (a dagger is 1 x 3, a suit of armour 2 x 3,
and so on).

Colors are taken from the game's own panels (the stash panel uses the same stone/gold tones):

    stone        89, 89, 89
    stone light 135,126, 84
    gold        152,139, 93
    dark         30, 30, 30
    darkest      17, 17, 17
    black        12, 12, 12

Usage:
    python make_cube_panel.py

Writes assets/data/cube.clx and a 3x preview (cube_preview.png) next to this script.
"""

import os
import struct

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
OUT_DIR = os.path.join(HERE, '..', 'assets', 'data')
PREVIEW = os.path.join(HERE, 'cube_preview.png')

WIDTH = 126
HEIGHT = 172

# Diablo inventory cells: 28 px, one pixel gap between them.
CELL = 28
PITCH = 29
COLS = 3
ROWS = 4
GRID_LEFT = 20
GRID_TOP = 14
BUTTON_W = 86
BUTTON_H = 22
BUTTON_TOP = GRID_TOP + ROWS * PITCH - 1 + 10

STONE = (89, 89, 89)
STONE_LIGHT = (135, 126, 84)
GOLD = (152, 139, 93)
DARK = (30, 30, 30)
DARKEST = (17, 17, 17)
BLACK = (12, 12, 12)


def draw_panel():
    image = Image.new('RGB', (WIDTH, HEIGHT), DARKEST)
    pixels = image.load()

    def put(x, y, color):
        if 0 <= x < WIDTH and 0 <= y < HEIGHT:
            pixels[x, y] = color

    def fill(x, y, w, h, color):
        for yy in range(y, y + h):
            for xx in range(x, x + w):
                put(xx, yy, color)

    # outer black outline
    fill(0, 0, WIDTH, HEIGHT, BLACK)
    # stone frame
    fill(1, 1, WIDTH - 2, HEIGHT - 2, STONE)
    # frame bevel: light on the top/left, dark on the bottom/right
    fill(1, 1, WIDTH - 2, 1, STONE_LIGHT)
    fill(1, 1, 1, HEIGHT - 2, STONE_LIGHT)
    fill(1, HEIGHT - 2, WIDTH - 2, 1, DARK)
    fill(WIDTH - 2, 1, 1, HEIGHT - 2, DARK)
    # gold trim line, 2 pixels, inside the stone frame
    for x in range(4, WIDTH - 4):
        put(x, 4, GOLD)
        put(x, 5, GOLD)
        put(x, HEIGHT - 6, GOLD)
        put(x, HEIGHT - 5, GOLD)
    for y in range(4, HEIGHT - 4):
        put(4, y, GOLD)
        put(5, y, GOLD)
        put(WIDTH - 6, y, GOLD)
        put(WIDTH - 5, y, GOLD)
    # inner recessed area
    fill(6, 6, WIDTH - 12, HEIGHT - 12, DARKEST)
    fill(6, 6, WIDTH - 12, 1, DARK)  # recess shadow at the top
    fill(6, 6, 1, HEIGHT - 12, DARK)

    # corner studs
    for (cx, cy) in [(2, 2), (WIDTH - 3, 2), (2, HEIGHT - 3), (WIDTH - 3, HEIGHT - 3)]:
        put(cx, cy, GOLD)
        put(cx - 1, cy, GOLD)
        put(cx + 1, cy, GOLD)
        put(cx, cy - 1, GOLD)
        put(cx, cy + 1, GOLD)

    # item cells: 28 x 28 like the inventory, one pixel between them
    for row in range(ROWS):
        for col in range(COLS):
            x = GRID_LEFT + col * PITCH
            y = GRID_TOP + row * PITCH
            fill(x, y, CELL, CELL, DARKEST)
            fill(x, y, CELL, 1, STONE)  # top highlight
            fill(x, y, 1, CELL, STONE)  # left highlight
            fill(x, y + CELL - 1, CELL, 1, BLACK)  # bottom shadow
            fill(x + CELL - 1, y, 1, CELL, BLACK)  # right shadow
            fill(x + 1, y + 1, CELL - 2, 1, DARK)
            fill(x + 1, y + 1, 1, CELL - 2, DARK)

    # button
    bx = GRID_LEFT
    fill(bx, BUTTON_TOP, BUTTON_W, BUTTON_H, STONE)
    fill(bx, BUTTON_TOP, BUTTON_W, 1, STONE_LIGHT)
    fill(bx, BUTTON_TOP, 1, BUTTON_H, STONE_LIGHT)
    fill(bx, BUTTON_TOP + BUTTON_H - 1, BUTTON_W, 1, BLACK)
    fill(bx + BUTTON_W - 1, BUTTON_TOP, 1, BUTTON_H, BLACK)
    fill(bx + 2, BUTTON_TOP + 2, BUTTON_W - 4, BUTTON_H - 4, DARK)
    return image


def encode(png, palette_path, out_path):
    palette = []
    raw = open(palette_path, 'rb').read()
    for i in range(256):
        palette.append((raw[i * 3], raw[i * 3 + 1], raw[i * 3 + 2]))

    image = Image.open(png).convert('RGB')
    width, height = image.size
    px = image.load()
    rows = []
    for y in range(height):
        indices = []
        for x in range(width):
            rgb = px[x, y]
            best = 1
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
    for y in reversed(range(height)):
        indices = rows[y]
        x = 0
        while x < width:
            value = indices[x]
            run = 0
            while x + run < width and indices[x + run] == value and run < 63:
                run += 1
            body.append(0xBF - run)  # opaque fill
            body.append(value)
            x += run

    frame = struct.pack('<HHH', 6, width, height) + bytes(body)
    header = 4 + 4 * 2
    data = struct.pack('<I', 1) + struct.pack('<I', header) + struct.pack('<I', header + len(frame)) + frame
    open(out_path, 'wb').write(data)
    print('wrote', out_path, len(data), 'bytes', width, 'x', height)


def main():
    image = draw_panel()
    png = os.path.join(HERE, 'cube_panel_src.png')
    image.save(png)
    encode(png, os.path.join(HERE, 'art_src', 'gems_palette.bin'), os.path.join(OUT_DIR, 'cube.clx'))
    preview = image.resize((image.width * 3, image.height * 3), Image.NEAREST)
    preview.save(PREVIEW)
    print('preview:', PREVIEW)


main()
