"""Decode Diablo II DCC animations into palette-indexed frames.

The format is the one implemented by OpenDiablo2:
  header: signature 0x74, version, directions, framesPerDirection, 1, totalSizeCoded,
          directions * int32 direction offsets (in 8 byte units)
  direction: outSize, 2 bit compression flags, 7 nibbles (bit widths of the per frame fields),
          frame headers, bit stream sizes, 256 bit palette map, then five bit streams
The frames themselves are stored in 4x4 cells with either equal-cell repeats, single colour
fills or per pixel palette indices.

Usage: python d2_dcc.py <file.dcc> [--dump out.txt] [--png out.png]
"""

import os
import struct
import sys


class BitMuncher:
    def __init__(self, data, offset=0):
        self.data = data
        self.offset = offset

    def bit(self):
        value = (self.data[self.offset // 8] >> (self.offset % 8)) & 1
        self.offset += 1
        return value

    def bits(self, count):
        if count == 0:
            return 0
        value = 0
        for i in range(count):
            value |= self.bit() << i
        return value

    def signed(self, count):
        if count == 0:
            return 0
        value = self.bits(count)
        if count == 1:
            return -value
        if value & (1 << (count - 1)) == 0:
            return value
        return value - (1 << count)

    def skip(self, count):
        self.offset += count

    def byte(self):
        return self.bits(8)

    def u32(self):
        return self.bits(32)

    def i32(self):
        value = self.bits(32)
        return value - (1 << 32) if value & 0x80000000 else value


CRAZY_BIT_TABLE = [0, 1, 2, 4, 6, 8, 10, 12, 14, 16, 20, 24, 26, 28, 30, 32]
CELLS_PER_ROW = 4


class Frame:
    def __init__(self):
        self.width = 0
        self.height = 0
        self.x_offset = 0
        self.y_offset = 0
        self.box_left = 0
        self.box_top = 0
        self.box_right = 0
        self.box_bottom = 0
        self.horizontal_cells = 0
        self.vertical_cells = 0
        self.cells = []
        self.pixels = None


class Direction:
    def __init__(self):
        self.out_size = 0
        self.compression_flags = 0
        self.variable_bits = 0
        self.width_bits = 0
        self.height_bits = 0
        self.x_offset_bits = 0
        self.y_offset_bits = 0
        self.optional_bits = 0
        self.coded_bits = 0
        self.equal_cells_size = 0
        self.pixel_mask_size = 0
        self.encoding_type_size = 0
        self.raw_pixel_size = 0
        self.frames = []
        self.palette = [0] * 256
        self.box = (0, 0, 0, 0)
        self.cells = []
        self.pixel_data = None
        self.pixel_buffer = []
        self.horizontal_cells = 0
        self.vertical_cells = 0


def decode_frame_header(bits, direction):
    bits.skip(direction.variable_bits)
    frame = Frame()
    frame.width = bits.bits(direction.width_bits)
    frame.height = bits.bits(direction.height_bits)
    frame.x_offset = bits.signed(direction.x_offset_bits)
    frame.y_offset = bits.signed(direction.y_offset_bits)
    bits.bits(direction.optional_bits)
    bits.bits(direction.coded_bits)
    bottom_up = bits.bit() == 1
    if bottom_up:
        raise ValueError("bottom up frames are not supported")
    frame.box_left = frame.x_offset
    frame.box_top = frame.y_offset - frame.height + 1
    frame.box_right = frame.box_left + frame.width
    frame.box_bottom = frame.box_top + frame.height
    return frame


def calculate_cells(direction):
    width = direction.box[2]
    height = direction.box[3]
    direction.horizontal_cells = 1 + (width - 1) // CELLS_PER_ROW
    direction.vertical_cells = 1 + (height - 1) // CELLS_PER_ROW
    widths = [CELLS_PER_ROW] * (direction.horizontal_cells - 1)
    widths.append(width - CELLS_PER_ROW * (direction.horizontal_cells - 1))
    heights = [CELLS_PER_ROW] * (direction.vertical_cells - 1)
    heights.append(height - CELLS_PER_ROW * (direction.vertical_cells - 1))
    direction.cells = []
    y_offset = 0
    for y in range(direction.vertical_cells):
        x_offset = 0
        for x in range(direction.horizontal_cells):
            direction.cells.append((x_offset, y_offset, widths[x], heights[y]))
            x_offset += CELLS_PER_ROW
        y_offset += CELLS_PER_ROW


def recalculate_cells(frame, direction):
    w = 4 - ((frame.box_left - direction.box[0]) % 4)
    if frame.width - w <= 1:
        frame.horizontal_cells = 1
    else:
        tmp = frame.width - w - 1
        frame.horizontal_cells = 2 + tmp // 4
        if tmp % 4 == 0:
            frame.horizontal_cells -= 1

    h = 4 - ((frame.box_top - direction.box[1]) % 4)
    if frame.height - h <= 1:
        frame.vertical_cells = 1
    else:
        tmp = frame.height - h - 1
        frame.vertical_cells = 2 + tmp // 4
        if tmp % 4 == 0:
            frame.vertical_cells -= 1

    widths = []
    if frame.horizontal_cells == 1:
        widths = [frame.width]
    else:
        widths = [w] + [4] * (frame.horizontal_cells - 2)
        widths.append(frame.width - w - 4 * (frame.horizontal_cells - 2))

    heights = []
    if frame.vertical_cells == 1:
        heights = [frame.height]
    else:
        heights = [h] + [4] * (frame.vertical_cells - 2)
        heights.append(frame.height - h - 4 * (frame.vertical_cells - 2))

    frame.cells = []
    offset_y = frame.box_top - direction.box[1]
    for y in range(frame.vertical_cells):
        offset_x = frame.box_left - direction.box[0]
        for x in range(frame.horizontal_cells):
            frame.cells.append((offset_x, offset_y, widths[x], heights[y]))
            offset_x += widths[x]
        offset_y += heights[y]


def fill_pixel_buffer(direction, pcd, ec, pm, et, rp):
    pixel_mask_lookup = [0, 1, 1, 2, 1, 2, 2, 3, 1, 2, 2, 3, 2, 3, 3, 4]
    cell_buffer = [None] * (direction.horizontal_cells * direction.vertical_cells)
    direction.pixel_buffer = []
    frame_index = -1
    for frame in direction.frames:
        frame_index += 1
        origin_x = (frame.box_left - direction.box[0]) // CELLS_PER_ROW
        origin_y = (frame.box_top - direction.box[1]) // CELLS_PER_ROW
        for cell_y in range(frame.vertical_cells):
            current_y = cell_y + origin_y
            for cell_x in range(frame.horizontal_cells):
                current = origin_x + cell_x + current_y * direction.horizontal_cells
                skip_cell = False
                if cell_buffer[current] is not None:
                    if direction.equal_cells_size > 0 and ec.bit() == 1:
                        skip_cell = True
                    else:
                        pixel_mask = pm.bits(4)
                else:
                    pixel_mask = 0x0F
                if skip_cell:
                    continue

                pixel_stack = [0, 0, 0, 0]
                last_pixel = 0
                number_of_bits = pixel_mask_lookup[pixel_mask]
                encoding_type = 0
                if number_of_bits != 0 and direction.encoding_type_size > 0:
                    encoding_type = et.bit()
                decoded = 0
                for i in range(number_of_bits):
                    if encoding_type != 0:
                        pixel_stack[i] = rp.bits(8)
                    else:
                        pixel_stack[i] = last_pixel
                        displacement = pcd.bits(4)
                        pixel_stack[i] += displacement
                        while displacement == 15:
                            displacement = pcd.bits(4)
                            pixel_stack[i] += displacement
                    if pixel_stack[i] == last_pixel:
                        pixel_stack[i] = 0
                        break
                    last_pixel = pixel_stack[i]
                    decoded += 1

                old = cell_buffer[current]
                index = -1
                entry = [0, 0, 0, 0]
                current_index = decoded - 1
                for i in range(4):
                    if pixel_mask & (1 << i):
                        if current_index >= 0:
                            entry[i] = pixel_stack[current_index] & 0xFF
                            current_index -= 1
                        else:
                            entry[i] = 0
                    else:
                        entry[i] = old[i] if old is not None else 0
                direction.pixel_buffer.append({"frame": frame_index, "cell": cell_x + cell_y * frame.horizontal_cells, "value": entry})
                cell_buffer[current] = entry

    # Palette entry indices to actual palette entries.
    for entry in direction.pixel_buffer:
        entry["value"] = [direction.palette[v] for v in entry["value"]]


def generate_frames(direction, pcd):
    width, height = direction.box[2], direction.box[3]
    direction.pixel_data = [0] * (width * height)
    pb_index = 0
    state = [(-1, -1, 0, 0) for _ in direction.cells]
    frame_index = -1
    for frame in direction.frames:
        frame_index += 1
        frame.pixels = [0] * (width * height)
        for cell_index, cell in enumerate(frame.cells):
            x_off, y_off, cw, ch = cell
            cell_x = x_off // CELLS_PER_ROW
            cell_y = y_off // CELLS_PER_ROW
            buffer_cell = cell_x + cell_y * direction.horizontal_cells
            last_w, last_h, last_x, last_y = state[buffer_cell]
            if pb_index >= len(direction.pixel_buffer) or direction.pixel_buffer[pb_index]["frame"] != frame_index or direction.pixel_buffer[pb_index]["cell"] != cell_index:
                if cw != last_w or ch != last_h:
                    for y in range(ch):
                        for x in range(cw):
                            direction.pixel_data[(x + x_off) + (y + y_off) * width] = 0
                else:
                    for y in range(ch):
                        for x in range(cw):
                            direction.pixel_data[(x + x_off) + (y + y_off) * width] = direction.pixel_data[(x + last_x) + (y + last_y) * width]
                for y in range(ch):
                    for x in range(cw):
                        frame.pixels[(x + x_off) + (y + y_off) * width] = direction.pixel_data[(x + x_off) + (y + y_off) * width]
            else:
                entry = direction.pixel_buffer[pb_index]
                values = entry["value"]
                if values[0] == values[1]:
                    for y in range(ch):
                        for x in range(cw):
                            direction.pixel_data[(x + x_off) + (y + y_off) * width] = values[0]
                else:
                    bits_to_read = 1 if values[1] == values[2] else 2
                    for y in range(ch):
                        for x in range(cw):
                            index = pcd.bits(bits_to_read)
                            direction.pixel_data[(x + x_off) + (y + y_off) * width] = values[index]
                for y in range(ch):
                    for x in range(cw):
                        frame.pixels[(x + x_off) + (y + y_off) * width] = direction.pixel_data[(x + x_off) + (y + y_off) * width]
                pb_index += 1
            state[buffer_cell] = (cw, ch, x_off, y_off)


def decode_direction(data, offset, frames_per_direction):
    bits = BitMuncher(data, offset)
    direction = Direction()
    direction.out_size = bits.u32()
    direction.compression_flags = bits.bits(2)
    direction.variable_bits = CRAZY_BIT_TABLE[bits.bits(4)]
    direction.width_bits = CRAZY_BIT_TABLE[bits.bits(4)]
    direction.height_bits = CRAZY_BIT_TABLE[bits.bits(4)]
    direction.x_offset_bits = CRAZY_BIT_TABLE[bits.bits(4)]
    direction.y_offset_bits = CRAZY_BIT_TABLE[bits.bits(4)]
    direction.optional_bits = CRAZY_BIT_TABLE[bits.bits(4)]
    direction.coded_bits = CRAZY_BIT_TABLE[bits.bits(4)]
    for _ in range(frames_per_direction):
        direction.frames.append(decode_frame_header(bits, direction))

    left = min(frame.box_left for frame in direction.frames)
    top = min(frame.box_top for frame in direction.frames)
    right = max(frame.box_right for frame in direction.frames)
    bottom = max(frame.box_bottom for frame in direction.frames)
    direction.box = (left, top, right - left, bottom - top)
    if direction.optional_bits > 0:
        raise ValueError("optional data bits are not supported")

    if direction.compression_flags & 0x2:
        direction.equal_cells_size = bits.bits(20)
    direction.pixel_mask_size = bits.bits(20)
    if direction.compression_flags & 0x1:
        direction.encoding_type_size = bits.bits(20)
        direction.raw_pixel_size = bits.bits(20)

    palette = []
    for i in range(256):
        if bits.bit() != 0:
            palette.append(i)
    direction.palette = palette + [0] * (256 - len(palette))

    equal_cells = BitMuncher(data, bits.offset)
    bits.skip(direction.equal_cells_size)
    pixel_mask = BitMuncher(data, bits.offset)
    bits.skip(direction.pixel_mask_size)
    encoding_type = BitMuncher(data, bits.offset)
    bits.skip(direction.encoding_type_size)
    raw_pixels = BitMuncher(data, bits.offset)
    bits.skip(direction.raw_pixel_size)
    pixel_codes = BitMuncher(data, bits.offset)

    calculate_cells(direction)
    for frame in direction.frames:
        recalculate_cells(frame, direction)
    fill_pixel_buffer(direction, pixel_codes, equal_cells, pixel_mask, encoding_type, raw_pixels)
    generate_frames(direction, pixel_codes)
    return direction


def decode_file(path):
    data = open(path, "rb").read()
    bits = BitMuncher(data, 0)
    signature = bits.byte()
    if signature != 0x74:
        raise ValueError("not a DCC file: signature %#x" % signature)
    version = bits.byte()
    directions = bits.byte()
    frames = bits.i32()
    if bits.i32() != 1:
        raise ValueError("unexpected DCC flag")
    bits.i32()  # total size coded
    offsets = [bits.i32() for _ in range(directions)]
    result = []
    for offset in offsets:
        result.append(decode_direction(data, offset * 8, frames))
    return {"version": version, "directions": directions, "frames": frames, "dirs": result}


def main():
    path = sys.argv[1]
    dcc = decode_file(path)
    print("version", dcc["version"], "directions", dcc["directions"], "frames per direction", dcc["frames"])
    for index, direction in enumerate(dcc["dirs"]):
        box = direction.box
        print("  dir", index, "box", box, "frames", len(direction.frames),
              "frame sizes", [(f.width, f.height) for f in direction.frames])


if __name__ == "__main__":
    main()
