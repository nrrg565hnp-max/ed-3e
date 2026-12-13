"""Composite the Diablo II Hell Bovine weapon layer onto the body and write the CL2 files.

The Hell Bovine in Diablo II is two sprites drawn on top of each other: the body
(`ECTRLIT*`) and the halberd (`ECRH*`). The cow level only had the body so far, so the cows
carried an invisible weapon. This tool draws both layers into the same frame and then writes
them the same way `d2_cow_cl2.py` does (row order reversed, eight directions rotated to the
Diablo 1 order).

Both DCC files describe their frames in the same screen space (a box relative to the unit's
origin), so the halberd has to be placed at the body's position plus the difference of the two
boxes - it must not be re-centred on its own. The body keeps the exact position it has in the
body-only artwork: horizontally centred on the canvas, with its lowest row at the bottom of the
canvas, because the engine draws a monster sprite bottom-aligned on the tile it stands on.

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
TRANSPARENT = d2_cow_cl2.TRANSPARENT


def draw_layer(canvas, canvas_width, canvas_height, frame, box, left, top):
    """Draws one DCC frame at the given canvas position, clipping to the canvas."""
    frame_width, frame_height = box[2], box[3]
    for y in range(frame_height):
        canvas_y = top + y
        if canvas_y < 0 or canvas_y >= canvas_height:
            continue
        row = y * frame_width
        for x in range(frame_width):
            value = frame.pixels[row + x]
            if value == TRANSPARENT:
                continue
            canvas_x = left + x
            if canvas_x < 0 or canvas_x >= canvas_width:
                continue
            canvas[canvas_y * canvas_width + canvas_x] = value


def composite(body_pattern, weapon_pattern, frame_index):
    """Draws the weapon frame over the body frame, keeping the body exactly where it was."""
    body_frame = body_pattern.frames[frame_index]
    body_box = body_pattern.box
    weapon_frame = None
    if weapon_pattern is not None and frame_index < len(weapon_pattern.frames):
        weapon_frame = weapon_pattern.frames[frame_index]

    # The body's lowest row has to stay on the bottom of the canvas (the engine draws the
    # sprite bottom-aligned on its tile), so the halberd may only make the canvas taller by
    # adding rows *above* the body. Anything below the body is clipped.
    extra_top = 0
    if weapon_frame is not None:
        extra_top = max(0, body_box[1] - weapon_pattern.box[1])
    canvas_width = SPRITE_WIDTH
    canvas_height = body_box[3] + extra_top
    canvas = [0] * (canvas_width * canvas_height)

    body_left = (canvas_width - body_box[2]) // 2
    draw_layer(canvas, canvas_width, canvas_height, body_frame, body_box, body_left, extra_top)
    if weapon_frame is not None:
        weapon_left = body_left + (weapon_pattern.box[0] - body_box[0])
        weapon_top = extra_top + (weapon_pattern.box[1] - body_box[1])
        draw_layer(canvas, canvas_width, canvas_height, weapon_frame, weapon_pattern.box, weapon_left, weapon_top)
    return canvas_width, canvas_height, canvas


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
            frames = [composite(body_pattern, weapon_pattern, index) for index in range(count)]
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
