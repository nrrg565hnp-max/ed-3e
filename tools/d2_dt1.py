"""Render Diablo II DT1 tiles into RGB images.

Format notes (Paul Siramy's DT1 documentation):
  file header: version 7, version 6, 260 zero bytes, number of tiles, pointer to tile headers
  tile header (96 bytes): direction, roof height, sound, animated, height (negative), width,
      zeros, orientation, main index, sub index, rarity/frame, 4 unknown bytes,
      25 sub tile flags, 7 zeros, block header pointer, block data length, block count, 12 zeros
  block header (20 bytes): x, y, 2 zeros, grid x, grid y, format, length, 2 zeros, file offset
  block data: format 1 = 3D isometric RAW (256 bytes), format 0 = RLE

Two things this module gets right that are easy to miss:
  * floors place their blocks in the bottom-up coordinate system, so the pixel row is
    `height - 1 - (blockY + y)`
  * the Diablo II act palettes are stored in BGR order
"""

import os
import struct


class Dt1:
    def __init__(self, path):
        self.data = open(path, "rb").read()
        major, minor = struct.unpack("<ii", self.data[:8])
        if (major, minor) != (7, 6):
            raise ValueError("unsupported DT1 version %d.%d" % (major, minor))
        self.num_tiles, self.body = struct.unpack("<ii", self.data[268:276])

    def tile(self, index):
        s = self.body + index * 96
        data = self.data
        height = struct.unpack("<i", data[s + 8:s + 12])[0]
        width = struct.unpack("<i", data[s + 12:s + 16])[0]
        orientation = struct.unpack("<i", data[s + 20:s + 24])[0]
        block_ptr = struct.unpack("<i", data[s + 72:s + 76])[0]
        block_count = struct.unpack("<i", data[s + 80:s + 84])[0]
        flags = data[s + 40:s + 65]
        blocks = []
        for b in range(block_count):
            bp = block_ptr + b * 20
            x, y = struct.unpack("<hh", data[bp:bp + 4])
            grid_x, grid_y = data[bp + 6], data[bp + 7]
            fmt = struct.unpack("<h", data[bp + 8:bp + 10])[0] & 0xFF
            length = struct.unpack("<i", data[bp + 10:bp + 14])[0]
            offset = struct.unpack("<i", data[bp + 16:bp + 20])[0]
            blocks.append({"x": x, "y": y, "grid_x": grid_x, "grid_y": grid_y, "format": fmt,
                           "length": length, "start": block_ptr + offset})
        return {"width": width, "height": height, "orientation": orientation, "flags": flags, "blocks": blocks}

    def render(self, index, brightness=1.0):
        """Returns (width, height, rows) where rows[y][x] is a (r, g, b) tuple or None."""
        tile = self.tile(index)
        if tile["width"] <= 0 or tile["height"] >= 0:
            return None
        width = tile["width"]
        height = -tile["height"]
        rows = [[None] * width for _ in range(height)]
        for block in tile["blocks"]:
            start = block["start"]
            length = block["length"]
            if block["format"] == 1:
                if length != 256:
                    continue
                xjump = [14, 12, 10, 8, 6, 4, 2, 0, 2, 4, 6, 8, 10, 12, 14]
                nbpix = [4, 8, 12, 16, 20, 24, 28, 32, 28, 24, 20, 16, 12, 8, 4]
                ptr = start
                for y in range(15):
                    for i in range(nbpix[y]):
                        px = block["x"] + xjump[y] + i
                        py = height - 1 - (block["y"] + y)
                        if 0 <= px < width and 0 <= py < height:
                            rows[py][px] = self.data[ptr]
                        ptr += 1
            else:
                ptr = start
                consumed = 0
                x = 0
                y = 0
                while consumed < length:
                    skip, count = self.data[ptr], self.data[ptr + 1]
                    ptr += 2
                    consumed += 2
                    if skip or count:
                        x += skip
                        for i in range(count):
                            px = block["x"] + x + i
                            py = height - 1 - (block["y"] + y)
                            if 0 <= px < width and 0 <= py < height:
                                rows[py][px] = self.data[ptr]
                            ptr += 1
                        x += count
                        consumed += count
                    else:
                        x = 0
                        y += 1
        return width, height, rows, brightness


def load_palette(path, bgr=True):
    data = open(path, "rb").read()
    if bgr:
        return [(data[i * 3 + 2], data[i * 3 + 1], data[i * 3]) for i in range(256)]
    return [(data[i * 3], data[i * 3 + 1], data[i * 3 + 2]) for i in range(256)]


def render_rgb(tile, palette, index, brightness=1.0):
    result = tile.render(index)
    if result is None:
        return None
    width, height, rows, _ = result
    image = [[None] * width for _ in range(height)]
    for y in range(height):
        for x in range(width):
            value = rows[y][x]
            if value is None:
                continue
            r, g, b = palette[value]
            image[y][x] = (min(255, int(r * brightness)), min(255, int(g * brightness)), min(255, int(b * brightness)))
    return width, height, image


def main():
    import sys
    if len(sys.argv) < 3:
        print("usage: d2_dt1.py <file.dt1> <palette.pal> [out.ppm]")
        return
    tile_path, palette_path = sys.argv[1], sys.argv[2]
    tile = Dt1(tile_path)
    palette = load_palette(palette_path)
    print(tile_path, "tiles:", tile.num_tiles)
    for index in range(min(tile.num_tiles, 8)):
        info = tile.tile(index)
        print("  tile", index, "orientation", info["orientation"], "size", info["width"], info["height"],
              "blocks", len(info["blocks"]), "formats", sorted({block["format"] for block in info["blocks"]}))


if __name__ == "__main__":
    main()
