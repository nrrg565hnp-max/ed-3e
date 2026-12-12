"""Render a mapdump.bin (written by the ed-3e test build) into a PNG.

The test build dumps the current level every time it is loaded (and when F2 is pressed) into
``mapdump.bin`` next to the save files. This tool renders it with the real Diablo 1 tileset.

Usage:
    python render_mapdump.py <mapdump.bin> <data-dir> <out.png> [--scale N]

``data-dir`` must contain the extracted level data of the tileset the level uses:

    town:  town.cel town.min town.til town.sol town.pal
    l1:    l1.cel l1.min l1.til l1.sol l1.pal
    ...

Extract them from DIABDAT.MPQ with ``tools/mpq_extract_tool`` (paths like
``levels\\towndata\\town.cel``).
"""

import os
import struct
import sys

from PIL import Image, ImageDraw, ImageEnhance, ImageFont

TILE_WIDTH = 64
TILE_HEIGHT = 32
TRIANGLE_ROWS = 31
DUN_MAX = 112

LEVELTYPE_NAMES = {
    0: "town",
    1: "cathedral",
    2: "catacombs",
    3: "caves",
    4: "hell",
    5: "nest",
    6: "crypt",
}


def read_dump(path):
    data = open(path, "rb").read()
    pos = 0
    magic = data[:8]
    pos = 8
    if magic not in (b"ED3EMAP2", b"ED3EMAP3"):
        raise SystemExit("not a mapdump file")
    version = struct.unpack("<I", data[pos:pos + 4])[0]
    pos += 4
    leveltype, setlevel, setlvlnum, currlevel, width, height = struct.unpack("<BBhhhh", data[pos:pos + 10])
    pos += 10
    bounds = (0, 0, width, height)
    if version >= 3:
        bounds = struct.unpack("<hhhh", data[pos:pos + 8])
        pos += 8
    player = struct.unpack("<hhh", data[pos:pos + 6])
    pos += 6
    count = width * height
    dpiece = struct.unpack("<%dH" % count, data[pos:pos + 2 * count])
    pos += 2 * count
    dobject = struct.unpack("<%db" % count, data[pos:pos + count])
    pos += count
    dspecial = struct.unpack("<%db" % count, data[pos:pos + count])
    pos += count
    dtrans = struct.unpack("<%db" % count, data[pos:pos + count])
    pos += count
    object_count = struct.unpack("<I", data[pos:pos + 4])[0]
    pos += 4
    objects = []
    for _ in range(object_count):
        objects.append(struct.unpack("<hhhHHB", data[pos:pos + 11]))
        pos += 11
    monster_count = struct.unpack("<I", data[pos:pos + 4])[0]
    pos += 4
    monsters = []
    for _ in range(monster_count):
        monsters.append(struct.unpack("<hhhHB", data[pos:pos + 9]))
        pos += 9
    return {
        "version": version,
        "leveltype": leveltype,
        "setlevel": setlevel,
        "setlvlnum": setlvlnum,
        "currlevel": currlevel,
        "width": width,
        "height": height,
        "player": player,
        "bounds": bounds,
        "dpiece": dpiece,
        "dobject": dobject,
        "dspecial": dspecial,
        "dtrans": dtrans,
        "objects": objects,
        "monsters": monsters,
    }


def load_cel(path):
    data = open(path, "rb").read()
    count = struct.unpack("<I", data[:4])[0]
    offsets = struct.unpack("<%dI" % (count + 2), data[:4 * (count + 2)])
    return [data[offsets[i]:offsets[i + 1]] for i in range(1, count + 1)]


def decode_triangle(frame, left):
    widths = [2 * min(i + 1, TRIANGLE_ROWS - i) for i in range(TRIANGLE_ROWS)]
    pixels = []
    pos = 0
    for i in range(TRIANGLE_ROWS):
        if i % 2 == 0 and left:
            pos += 2
        width = widths[i]
        y = 30 - i
        start = (32 - width) if left else 32
        for x in range(width):
            value = frame[pos]
            pos += 1
            if value:
                pixels.append((start + x, y, value))
        if i % 2 == 0 and not left:
            pos += 2
    return pixels


class Tileset:
    def __init__(self, data_dir):
        self.cel = load_cel(os.path.join(data_dir, "town.cel"))
        self.minimum = open(os.path.join(data_dir, "town.min"), "rb").read()
        til = open(os.path.join(data_dir, "town.til"), "rb").read()
        self.megatiles = [struct.unpack("<4H", til[i * 8:(i + 1) * 8]) for i in range(len(til) // 8)]
        self.sol = open(os.path.join(data_dir, "town.sol"), "rb").read()
        pal = open(os.path.join(data_dir, "town.pal"), "rb").read()
        self.palette = [(pal[i * 3], pal[i * 3 + 1], pal[i * 3 + 2]) for i in range(256)]
        self.cache = {}

    def blocks(self, micro):
        base = micro * 32
        return struct.unpack("<16H", self.minimum[base:base + 32])

    def solid(self, micro):
        return micro < len(self.sol) and (self.sol[micro] & 0x01) != 0

    def tile_image(self, micro):
        if micro in self.cache:
            return self.cache[micro]
        image = Image.new("RGBA", (TILE_WIDTH, TILE_HEIGHT), (0, 0, 0, 0))
        pixels = image.load()
        blocks = self.blocks(micro)
        for index, left in ((14, True), (15, False)):
            frame_index = blocks[index] & 0xFFF
            if frame_index == 0 or frame_index > len(self.cel):
                continue
            frame = self.cel[frame_index - 1]
            if len(frame) != 544:
                continue
            for x, y, value in decode_triangle(frame, left):
                pixels[x, y] = self.palette[value] + (255,)
        self.cache[micro] = image
        return image


def main():
    if len(sys.argv) < 4:
        print(__doc__)
        return 2
    dump_path, data_dir, out_path = sys.argv[1:4]
    scale = 1
    if "--scale" in sys.argv:
        scale = int(sys.argv[sys.argv.index("--scale") + 1])

    dump = read_dump(dump_path)
    tileset = Tileset(data_dir)
    width, height = dump["width"], dump["height"]
    print("level type %d (%s), grid %dx%d, player %s, objects %d, monsters %d"
          % (dump["leveltype"], LEVELTYPE_NAMES.get(dump["leveltype"], "?"), width, height,
             dump["player"], len(dump["objects"]), len(dump["monsters"])))

    image_width = (width + height + 2) * 16 * scale
    image_height = (width + height + 2) * 8 * scale + 80
    canvas = Image.new("RGB", (image_width, image_height), (8, 8, 10))

    def screen(x, y):
        return ((width - 1 - x + y) * 16 * scale, (x + y) * 8 * scale + 60)

    bx0, by0, bx1, by1 = dump["bounds"]
    for y in range(by0, by1):
        for x in range(bx0, bx1):
            micro = dump["dpiece"][x * height + y]
            if micro == 0:
                continue
            tile = tileset.tile_image(micro)
            if scale != 1:
                tile = tile.resize((TILE_WIDTH * scale, TILE_HEIGHT * scale), Image.NEAREST)
            canvas.paste(tile, screen(x, y), tile)

    canvas = ImageEnhance.Brightness(canvas).enhance(2.6)
    draw = ImageDraw.Draw(canvas)
    font = ImageFont.truetype(r"C:\Windows\Fonts\msyh.ttc", 22)
    small = ImageFont.truetype(r"C:\Windows\Fonts\msyh.ttc", 15)

    for g in range(0, width, 10):
        x0, y0 = screen(g, 0)
        draw.line([(x0, y0), (x0 - height * 16 * scale, y0 + height * 8 * scale)], fill=(90, 90, 90))
    for g in range(0, height, 10):
        x0, y0 = screen(0, g)
        draw.line([(x0, y0), (x0 + width * 16 * scale, y0 + width * 8 * scale)], fill=(90, 90, 90))

    # Solid tiles get a red tint so obstacles are visible even where the art is unclear.
    overlay = Image.new("RGBA", canvas.size, (0, 0, 0, 0))
    odraw = ImageDraw.Draw(overlay)
    for y in range(by0, by1):
        for x in range(bx0, bx1):
            micro = dump["dpiece"][x * height + y]
            if micro == 0 or not tileset.solid(micro):
                continue
            sx, sy = screen(x, y)
            odraw.polygon([(sx + TILE_WIDTH * scale // 2, sy), (sx + TILE_WIDTH * scale, sy + TILE_HEIGHT * scale // 2),
                           (sx + TILE_WIDTH * scale // 2, sy + TILE_HEIGHT * scale),
                           (sx, sy + TILE_HEIGHT * scale // 2)], fill=(255, 40, 40, 40))
    canvas = Image.alpha_composite(canvas.convert("RGBA"), overlay).convert("RGB")
    draw = ImageDraw.Draw(canvas)

    px, py, _ = dump["player"]
    sx, sy = screen(px, py)
    draw.ellipse([sx - 10, sy - 6, sx + 10, sy + 14], outline=(80, 200, 255), width=3)
    for monster in dump["monsters"]:
        _, mx, my, _, _ = monster
        sx, sy = screen(mx, my)
        draw.ellipse([sx - 7, sy - 5, sx + 7, sy + 9], outline=(255, 220, 60), width=2)
    for obj in dump["objects"]:
        _, ox, oy, _, _, _ = obj
        sx, sy = screen(ox, oy)
        draw.rectangle([sx - 5, sy - 3, sx + 5, sy + 7], outline=(120, 255, 140), width=2)

    draw.text((12, 10), "奶牛关地图导出（%s）  玩家=蓝圈  怪物=黄圈  对象=绿框  红色=阻挡" % LEVELTYPE_NAMES.get(dump["leveltype"], "?"), font=font, fill=(255, 255, 255))
    draw.text((12, 36), "网格每 10 瓦片", font=small, fill=(200, 200, 200))
    canvas.save(out_path)
    print("saved", out_path, canvas.size)
    return 0


if __name__ == "__main__":
    sys.exit(main())
