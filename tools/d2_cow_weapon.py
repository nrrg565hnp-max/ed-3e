"""Composite the Diablo II Hell Bovine weapon layer onto the body and write the CL2 files.

The Hell Bovine in Diablo II is two sprites drawn on top of each other: the body
(`ECTRLIT*`) and the halberd (`ECRH*`). The cow level only had the body so far, so the cows
carried an invisible weapon. This tool draws both layers into the same frame and then writes
them the same way `d2_cow_cl2.py` does (row order reversed, eight directions rotated to the
Diablo 1 order).

Usage:
    python d2_cow_weapon.py <dcc dir> <d1 palette> <d2 palette> <out dir> [weapon]
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import d2_cow_cl2  # noqa: E402
import d2_dcc  # noqa: E402
import validate_cl2  # noqa: E402

SPRITE_WIDTH = d2_cow_cl2.SPRITE_WIDTH


def frame_pixels(frame, box):
    """Pixels of one DCC frame together with the box they have to be drawn in."""
    return frame.pixels, box


def composite(body_pattern, weapon_pattern, frame_index, color_map):
    """Draws the weapon frame over the body frame and centres the result on the CL2 canvas."""
    body_frame = body_pattern.frames[frame_index]
    weapon_frame = None
    if weapon_pattern is not None and frame_index < len(weapon_pattern.frames):
        weapon_frame = weapon_pattern.frames[frame_index]

    boxes = [body_pattern.box]
    if weapon_frame is not None:
        boxes.append(weapon_pattern.box)
    left = min(box[0] for box in boxes)
    top = min(box[1] for box in boxes)
    right = max(box[0] + box[2] for box in boxes)
    bottom = max(box[1] + box[3] for box in boxes)
    width = right - left
    height = bottom - top

    layer = [0] * (width * height)
    for frame, box in ((body_frame, body_pattern.box), (weapon_frame, weapon_pattern.box if weapon_frame else None)):
        if frame is None or box is None:
            continue
        frame_width, frame_height = box[2], box[3]
        for y in range(frame_height):
            for x in range(frame_width):
                value = frame.pixels[y * frame_width + x]
                if value == 0:
                    continue
                layer[(box[1] - top + y) * width + (box[0] - left + x)] = value

    # Centre on the fixed canvas the engine expects.
    canvas_width = SPRITE_WIDTH
    canvas = [0] * (canvas_width * height)
    offset = max(0, (canvas_width - width) // 2)
    for y in range(height):
        for x in range(min(width, canvas_width - offset)):
            canvas[y * canvas_width + offset + x] = layer[y * width + x]
    return canvas_width, height, canvas


def main():
    if len(sys.argv) < 5:
        print(__doc__)
        return 2
    dcc_dir, d1_palette_path, d2_palette_path, out_dir = sys.argv[1:5]
    weapon = sys.argv[5] if len(sys.argv) > 5 else "HAL"
    os.makedirs(out_dir, exist_ok=True)

    d1_palette = d2_cow_cl2.load_palette(d1_palette_path)
    d2_palette = d2_cow_cl2.load_palette(d2_palette_path)
    color_map = d2_cow_cl2.build_color_map(d2_palette, d1_palette)

    for letter, suffix in d2_cow_cl2.ANIMATIONS.items():
        body_path = os.path.join(dcc_dir, "ECTRLIT" + suffix + ".dcc")
        weapon_path = os.path.join(dcc_dir, "ECRH" + weapon + suffix + ".dcc")
        if not os.path.exists(body_path):
            print("missing", body_path)
            continue
        body = d2_dcc.decode_file(body_path)
        weapon_dcc = d2_dcc.decode_file(weapon_path) if os.path.exists(weapon_path) else None
        if weapon_dcc is None:
            print("missing weapon layer", weapon_path)
        groups = []
        for direction in range(8):
            body_pattern = body["dirs"][d2_cow_cl2.DIRECTION_MAP[direction]]
            weapon_pattern = weapon_dcc["dirs"][d2_cow_cl2.DIRECTION_MAP[direction]] if weapon_dcc is not None else None
            count = len(body_pattern.frames)
            frames = [composite(body_pattern, weapon_pattern, index, color_map) for index in range(count)]
            groups.append(d2_cow_cl2.build_group(frames, color_map))
        # Diablo 1 direction d shows the Diablo 2 direction (d + 4) % 8.
        groups = d2_cow_cl2.remap_directions(groups)
        target = os.path.join(out_dir, "cow" + letter + ".cl2")
        size = d2_cow_cl2.write_and_check(target, groups)
        problems, frames, heights = validate_cl2.check(target, SPRITE_WIDTH)
        print("%-12s frames %d  height %d..%d  %d bytes" % (os.path.basename(target), count,
                                                           min(heights), max(heights), size))
    return 0


if __name__ == "__main__":
    sys.exit(main())
