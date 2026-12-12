"""Build a Diablo 1 style tileset out of Diablo II DT1 floor art for the cow level.

The engine's level tileset is:
  cw.cel  - frame table (u32 frame count, u32 offsets[count], then the frames)
  cw.min  - per micro tile (dPiece, 64x32): 16 x LevelCelBlock (low 12 bits frame, high 3 bits type)
  cw.til  - MegaTile array: 4 micro tile indices per 2x2 dPiece block
  cw.sol  - per micro tile: 32 bit tile properties (Solid, BlockLight, ...)

A floor micro tile is two primitives (they interlock into the isometric diamond):
  block 14: LeftTriangle  (frame of 544 bytes: 31 bottom-to-top rows, widths 2..32..2,
                           left aligned, two padding bytes before every even row)
  block 15: RightTriangle (the mirror: right aligned, padding after every even row)

Usage: python d2_cow_tileset.py <dt1 dir> <palette> <out dir>
"""

import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import d2_dt1  # noqa: E402

TILE_WIDTH = 64
TILE_HEIGHT = 32
MICRO_BLOCKS = 16
LEFT_TRIANGLE = 2
RIGHT_TRIANGLE = 3

DMAXX = 40
DMAXY = 40


def triangle_widths():
    return [2 * min(i + 1, 31 - i) for i in range(31)]


def scaled_diamond(subtile, width=64, height=31):
    """Scales a 32x32 Diablo II isometric subtile into a 64x31 Diablo 1 dPiece diamond.

    `subtile` is a list of 15 rows (each 32 wide) holding palette indices or None.
    """
    # Source geometry: rows 0..14, row r spans xjump[r]..xjump[r]+nbpix[r]
    xjump = [14, 12, 10, 8, 6, 4, 2, 0, 2, 4, 6, 8, 10, 12, 14]
    nbpix = [4, 8, 12, 16, 20, 24, 28, 32, 28, 24, 20, 16, 12, 8, 4]
    dst = [[None] * width for _ in range(height)]
    for y in range(height):
        # bottom is the widest row of the diamond in an isometric view
        src_row = min(14, max(0, round(y * 14 / (height - 1))))
        row = subtile[src_row]
        src_width = nbpix[src_row]
        src_x = xjump[src_row]
        span = min(width, 4 * min(y + 1, height - y))
        left = (width - span) // 2
        for i in range(span):
            sx = src_x + int(i * src_width / span)
            if 0 <= sx < 32:
                dst[y][left + i] = row[sx]
    return dst


def load_frames(path):
    data = open(path, "rb").read()
    count = struct.unpack("<I", data[:4])[0]
    offsets = struct.unpack("<%dI" % (count + 2), data[:4 * (count + 2)])
    return [data[offsets[i]:offsets[i + 1]] for i in range(1, count + 1)]


def encode_left_triangle(diamond, template=None):
    widths = triangle_widths()
    out = bytearray(template) if template is not None else bytearray()
    pos = 0
    for i in range(31):
        if i % 2 == 0:
            if template is None:
                out += b"\x00\x00"
            else:
                pos += 2
        y = 30 - i
        width = widths[i]
        start = 32 - width
        for x in range(width):
            value = diamond[y][start + x]
            if template is not None:
                # Write over the pixel bytes of a real D1 frame, keeping its padding and size.
                out[pos] = 0 if value is None else value
                pos += 1
            else:
                out.append(0 if value is None else value)
    return bytes(out)


def encode_right_triangle(diamond, template=None):
    widths = triangle_widths()
    out = bytearray(template) if template is not None else bytearray()
    pos = 0
    for i in range(31):
        y = 30 - i
        width = widths[i]
        start = 32
        for x in range(width):
            value = diamond[y][start + x]
            if template is not None:
                out[pos] = 0 if value is None else value
                pos += 1
            else:
                out.append(0 if value is None else value)
        if i % 2 == 0:
            if template is None:
                out += b"\x00\x00"
            else:
                pos += 2
    return bytes(out)


def build_cel(frames):
    """Builds the CEL table the way the engine reads it.

    The header is `count`, `count` frame offsets and the total file size, i.e. count + 2
    uint32 values; the engine reads the size from index count + 1 to size its re-encode buffer.
    """
    count = len(frames)
    header_size = 4 * (count + 2)
    offsets = []
    pos = header_size
    body = bytearray()
    for frame in frames:
        offsets.append(pos)
        body += frame
        pos += len(frame)
    return (struct.pack("<I", count)
            + b"".join(struct.pack("<I", o) for o in offsets)
            + struct.pack("<I", pos)
            + bytes(body))


def nearest(d1_palette, color):
    best = 1
    best_distance = 1 << 30
    red, green, blue = color
    for index in range(1, 256):
        cr, cg, cb = d1_palette[index]
        distance = (cr - red) ** 2 + (cg - green) ** 2 + (cb - blue) ** 2
        if distance < best_distance:
            best_distance = distance
            best = index
            if distance == 0:
                break
    return best


def build_quantizer(d2_palette, d1_palette, brightness):
    table = [0] * 256
    for index in range(1, 256):
        red, green, blue = d2_palette[index]
        color = (min(255, int(red * brightness)), min(255, int(green * brightness)), min(255, int(blue * brightness)))
        table[index] = nearest(d1_palette, color)
    return table


def main():
    dt1_dir, palette_path, out_dir, d1_palette_path = sys.argv[1:5]
    os.makedirs(out_dir, exist_ok=True)
    palette = d2_dt1.load_palette(palette_path)
    d1_palette = [tuple(chunk) for chunk in
                  (open(d1_palette_path, "rb").read()[i * 3:i * 3 + 3] for i in range(256))]
    quantize = build_quantizer(palette, d1_palette, 2.5)

    dt1 = d2_dt1.Dt1(os.path.join(dt1_dir, "Floor.dt1"))

    # Collect the distinct isometric subtiles of the floor tiles.
    seen = {}
    # The first tiles of Floor.dt1 are the plain ground; later ones carry trees, rocks and
    # other decorations that would turn the pasture into a forest floor.
    for index in range(dt1.num_tiles):
        info = dt1.tile(index)
        if info["orientation"] != 0:
            continue
        for block in info["blocks"]:
            if block["format"] != 1 or block["length"] != 256:
                continue
            key = bytes(dt1.data[block["start"]:block["start"] + 256])
            if key in seen:
                continue
            xjump = [14, 12, 10, 8, 6, 4, 2, 0, 2, 4, 6, 8, 10, 12, 14]
            nbpix = [4, 8, 12, 16, 20, 24, 28, 32, 28, 24, 20, 16, 12, 8, 4]
            rows = [[None] * 32 for _ in range(15)]
            ptr = 0
            for y in range(15):
                for i in range(nbpix[y]):
                    rows[y][xjump[y] + i] = quantize[dt1.data[block["start"] + ptr]]
                    ptr += 1
            seen[key] = rows
    subtiles = list(seen.values())
    print("distinct subtiles:", len(subtiles))

    # Build the tile variants: use a handful of grass-looking subtiles.
    variants = subtiles[:16] + subtiles[-8:]
    border_variant = len(variants) - 1
    leftTemplate = None
    rightTemplate = None
    if len(sys.argv) > 5:
        templates = load_frames(sys.argv[5])
        leftTemplate = templates[0]
        rightTemplate = templates[1]
        print("using D1 frames as templates:", len(leftTemplate), len(rightTemplate), "bytes")
    frames = []
    diamonds = []
    for subtile in variants:
        diamond = scaled_diamond(subtile)
        diamonds.append(diamond)
        frames.append(encode_left_triangle(diamond, leftTemplate))
        frames.append(encode_right_triangle(diamond, rightTemplate))

    cel = build_cel(frames)
    with open(os.path.join(out_dir, "cw.cel"), "wb") as handle:
        handle.write(cel)

    # .min: two mega tiles worth of micro tiles, each floor = LeftTriangle + RightTriangle.
    micros = bytearray()
    for index in range(len(variants)):
        blocks = [0] * MICRO_BLOCKS
        blocks[14] = (LEFT_TRIANGLE << 12) | (2 * index + 1)
        blocks[15] = (RIGHT_TRIANGLE << 12) | (2 * index + 2)
        micros += struct.pack("<16H", *blocks)
    with open(os.path.join(out_dir, "cw.min"), "wb") as handle:
        handle.write(micros)

    # .til: each mega tile is 2x2 micro tiles.
    megatiles = bytearray()
    for index in range(len(variants)):
        mega = (index, index, index, index)
        megatiles += struct.pack("<4H", *mega)
    with open(os.path.join(out_dir, "cw.til"), "wb") as handle:
        handle.write(megatiles)

    # .sol: the border variant is solid, everything else is walkable.
    properties = bytearray()
    for index in range(len(variants)):
        properties.append(1 if index == border_variant else 0)
    with open(os.path.join(out_dir, "cw.sol"), "wb") as handle:
        handle.write(properties)

    # .dun: 40x40 mega tiles, borders are the solid tile, the rest is grass.
    solid = border_variant if len(variants) > 1 else 0
    tiles = []
    for y in range(DMAXY):
        for x in range(DMAXX):
            border = x == 0 or y == 0 or x == DMAXX - 1 or y == DMAXY - 1
            tiles.append(solid if border else 0)
    dungeon = bytearray()
    dungeon += struct.pack("<HH", DMAXX, DMAXY)
    dungeon += b"".join(struct.pack("<H", t) for t in tiles)
    # Three layers at dPiece scale, then transparency at dPiece scale.
    dungeon += b"\x00\x00" * (DMAXX * 2 * DMAXY * 2) * 3
    dungeon += struct.pack("<H", 1) * (DMAXX * 2 * DMAXY * 2)
    with open(os.path.join(out_dir, "cw.dun"), "wb") as handle:
        handle.write(dungeon)

    # A palette for the level: reuse the town palette so the quantized colours stay consistent.
    with open(os.path.join(out_dir, "cw.pal"), "wb") as handle:
        handle.write(open(d1_palette_path, "rb").read())

    print("wrote cw.cel/.min/.til/.sol/.dun/.pal to", out_dir)
    print("  cel", len(cel), "bytes,", len(frames), "frames,", len(subtiles), "subtiles")
    print("  dun", len(dungeon), "bytes")


if __name__ == "__main__":
    main()
