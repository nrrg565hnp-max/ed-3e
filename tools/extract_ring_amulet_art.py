"""Extract the ring and amulet inventory icons from the shipped objcurs.cel.

The sheet is a Diablo 1 CEL: a frame count, one offset per frame plus an end offset, and each
frame is RLE rows (control < 0x80 -> that many opaque palette bytes follow; control >= 0x80 ->
(256 - control) transparent pixels). The width of every frame is not in the file, it comes from the
widths list next to the game data.

Usage:
    python tools/extract_ring_amulet_art.py [build-dir]

The objcurs.cel and the palette are read from the build directory (tools/dump_mpq_file.c pulls
them out of DIABDAT.MPQ, because the shipped CELs are PKWARE imploded and mpqpack.py cannot read
them).
"""

import os
import struct
import sys

from PIL import Image, ImageDraw, ImageFont

BUILD = sys.argv[1] if len(sys.argv) > 1 else r"D:\dx-mod\build"
CEL = os.path.join(BUILD, "objcurs.cel")
WIDTHS = r"D:\dx-mod\assets\data\inv\objcurs-widths.txt"
PALETTE = os.path.join(BUILD, "town.pal")
OUT_DIR = os.path.join(BUILD, "ring_amulet_art")

# item_cursor_graphic -> enum name, item name, kind. The sprite index in objcurs.cel is
# `cursor + CURSOR_FIRSTITEM - 1` because GetInvItemSprite() indexes the sheet from one.
CURSOR_FIRSTITEM = 12
SPRITES = [
    (8, "THE_BLEEDER", "The Bleeder", "unique ring"),
    (9, "BRAMBLE", "Bramble", "unique ring"),
    (10, "RING_OF_TRUTH", "Ring of Truth", "unique ring"),
    (11, "RING_OF_REGHA", "Ring of Regha", "unique ring"),
    (12, "RING", "Ring", "magic ring"),
    (13, "RING_OF_ENGAGEMENT", "Ring of Engagement", "unique ring"),
    (14, "CONSTRICTING_RING", "Constricting Ring", "unique ring"),
    (18, "EMPYREAN_BAND", "Empyrean Band", "unique ring"),
    (44, "OPTIC_AMULET", "Optic Amulet", "unique amulet"),
    (45, "AMULET", "Amulet", "magic amulet"),
]


def read_widths(path):
    with open(path, "r", encoding="utf-8") as f:
        return [int(value) for value in f.read().split()]


def read_palette(path):
    raw = open(path, "rb").read()
    return [(raw[i * 3], raw[i * 3 + 1], raw[i * 3 + 2]) for i in range(256)]


def decode_frames(data, widths):
    count = struct.unpack_from("<I", data, 0)[0]
    offsets = [struct.unpack_from("<I", data, 4 + 4 * i)[0] for i in range(count + 1)]
    frames = []
    for index in range(count):
        frame = data[offsets[index]:offsets[index + 1]]
        width = widths[index]
        pos = 0
        if struct.unpack_from("<H", frame, 0)[0] == 10:
            pos = 10
        rows = []
        while pos < len(frame):
            row = [None] * width
            x = 0
            while x < width:
                control = frame[pos]
                pos += 1
                if control >= 0x80:
                    x += 256 - control  # transparent pixels
                else:
                    for i in range(control):
                        row[x + i] = frame[pos + i]
                    pos += control
                    x += control
            rows.append(row)
        # The CEL stream stores the rows bottom to top (the CLX decoder in clx_tool.py flips them
        # the same way), so the PNG has to be assembled from the last row first.
        rows.reverse()
        frames.append(rows)
    return frames


def render(rows, palette):
    height = len(rows)
    width = len(rows[0]) if height else 0
    image = Image.new("RGBA", (width, height), (0, 0, 0, 0))
    pixels = image.load()
    for y, row in enumerate(rows):
        for x, value in enumerate(row):
            if value is None:
                continue
            r, g, b = palette[value]
            pixels[x, y] = (r, g, b, 255)
    return image


def load_font(size):
    for name in ("msyh.ttc", "segoeui.ttf", "arial.ttf"):
        path = os.path.join(r"C:\Windows\Fonts", name)
        if os.path.exists(path):
            try:
                return ImageFont.truetype(path, size)
            except OSError:
                continue
    return ImageFont.load_default()


def main():
    widths = read_widths(WIDTHS)
    palette = read_palette(PALETTE)
    data = open(CEL, "rb").read()
    frames = decode_frames(data, widths)

    os.makedirs(OUT_DIR, exist_ok=True)
    one_x_dir = os.path.join(OUT_DIR, "1x")
    os.makedirs(one_x_dir, exist_ok=True)

    scale = 4
    rendered = []
    for cursor, enum_name, item_name, kind in SPRITES:
        index = cursor + CURSOR_FIRSTITEM - 1
        if index >= len(frames):
            print(f"missing sprite {index} for {enum_name}")
            continue
        image = render(frames[index], palette)
        rendered.append((enum_name, item_name, kind, index, image))
        stem = f"{index:03d}_{enum_name.lower()}"
        image.save(os.path.join(one_x_dir, stem + ".png"))
        image.resize((image.width * scale, image.height * scale), Image.NEAREST).save(
            os.path.join(OUT_DIR, stem + ".png"))
        print(f"{enum_name:18s} #{index:3d} {item_name:20s} {kind:13s} {image.width}x{image.height}")

    columns = 5
    rows = (len(rendered) + columns - 1) // columns
    cell_width = 250
    cell_height = 28 * scale + 52
    sheet = Image.new("RGBA", (columns * cell_width, rows * cell_height), (24, 24, 28, 255))
    draw = ImageDraw.Draw(sheet)
    title_font = load_font(13)
    small_font = load_font(11)
    for cell, (enum_name, item_name, kind, index, image) in enumerate(rendered):
        cx = (cell % columns) * cell_width
        cy = (cell // columns) * cell_height
        draw.rectangle([cx + 1, cy + 1, cx + cell_width - 2, cy + cell_height - 2], outline=(70, 70, 80, 255))
        big = image.resize((image.width * scale, image.height * scale), Image.NEAREST)
        sheet.alpha_composite(big, (cx + (cell_width - big.width) // 2, cy + 8))
        draw.text((cx + 8, cy + cell_height - 42), f"{item_name} ({kind})", fill=(235, 226, 205, 255), font=title_font)
        draw.text((cx + 8, cy + cell_height - 24), f"{enum_name}  #{index}", fill=(150, 152, 165, 255), font=small_font)

    sheet_path = os.path.join(OUT_DIR, "0_ring_amulet_sheet.png")
    sheet.save(sheet_path)
    print("sheet ->", sheet_path)


if __name__ == "__main__":
    main()
