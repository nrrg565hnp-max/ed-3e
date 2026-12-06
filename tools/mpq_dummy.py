#!/usr/bin/env python3
"""Replace the contents of named MPQ entries with a tiny placeholder and compact the archive.

The hash table is left untouched (entry names, slots and block indices stay exactly as they are,
so every probe chain keeps working); only the block data and the offsets in the block table
change. The placeholder is a valid CEL sheet of `frames` transparent 1x1 frames, so nothing that
still loads the entry can read outside it.

Usage:
    python mpq_dummy.py <archive.mpq> <frames:name> [<frames:name> ...]

Example:
    python mpq_dummy.py devilutionx.mpq 56:data\\spelicon.cel 37:data\\spelli2.cel 1:data\\inv
"""

import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mpqpack


def dummy_cel(frames, width=1, height=1):
    # One CEL row per pixel row, bottom to top. A row of transparent pixels is a single control
    # byte of `256 - width` (CEL: controls above 0x80 mean "skip this many pixels").
    row = bytearray()
    remaining = width
    while remaining > 0:
        run = min(remaining, 127)
        row.append(256 - run)
        remaining -= run
    frame = struct.pack('<HHHI', 10, width, height, 0) + bytes(row) * height
    header = 4 + 4 * (frames + 1)
    data = bytearray(struct.pack('<I', frames))
    offset = header
    for _ in range(frames):
        data += struct.pack('<I', offset)
        offset += len(frame)
    data += struct.pack('<I', offset)
    for _ in range(frames):
        data += frame
    return bytes(data)


def find_slot(entries, name, hash_size):
    slot = mpqpack.hash_string(name, 0) % hash_size
    want = (mpqpack.hash_string(name, 1), mpqpack.hash_string(name, 2))
    for _ in range(hash_size):
        entry = entries[slot]
        if entry[3] == mpqpack.EMPTY:
            return None
        if (entry[0], entry[1]) == want:
            return slot
        slot = (slot + 1) % hash_size
    return None


def main():
    path = sys.argv[1]
    requests = sys.argv[2:]
    if not requests:
        raise SystemExit('usage: mpq_dummy.py <archive.mpq> <frames:name> ...')

    data, entries, blocks, sector_size = mpqpack.read_archive(path)
    magic, hdr_size, arc_size, version, shift, hash_pos, block_pos, hash_size, block_count = \
        struct.unpack_from('<IIIHHIIII', data[:32])

    replacements = {}
    for request in requests:
        size, _, rest = request.partition(':')
        frames, _, name = rest.partition(':')
        width, _, height = size.partition('x')
        slot = find_slot(entries, name, hash_size)
        if slot is None:
            print('not in the archive:', name)
            continue
        block_index = entries[slot][3]
        replacements[block_index] = (name, dummy_cel(int(frames), int(width), int(height)))
        print('replace', name, 'block', block_index, 'with a', frames, 'frame', size, 'placeholder')

    if not replacements:
        print('nothing to do')
        return

    # New data area: every block in its original order, with the replaced ones swapped out.
    blob = bytearray(b'\0' * 32)
    new_blocks = []
    for index, (offset, csize, fsize, flags) in enumerate(blocks):
        if index in replacements:
            _, payload = replacements[index]
            new_blocks.append((len(blob), len(payload), len(payload), mpqpack.FLAG_EXISTS))
            blob += payload
        else:
            new_blocks.append((len(blob), csize, fsize, flags))
            blob += data[offset:offset + csize]

    # The hash table is copied verbatim (same slots, same block indices).
    old_table = data[hash_pos:hash_pos + hash_size * 16]
    new_hash_pos = len(blob)
    blob += old_table

    new_block_pos = len(blob)
    flat = []
    for offset, csize, fsize, flags in new_blocks:
        flat.extend((offset, csize, fsize, flags))
    encrypted = mpqpack.encrypt_block(flat, mpqpack.hash_string('(block table)', 3))
    blob += struct.pack('<%dI' % len(encrypted), *encrypted)

    struct.pack_into('<IIIHHIIII', blob, 0, mpqpack.MPQ_SIGNATURE, 32, len(blob), 0,
                     shift, new_hash_pos, new_block_pos, hash_size, block_count)

    backup = path + '.bak'
    if not os.path.exists(backup):
        with open(backup, 'wb') as fh:
            fh.write(data)
    with open(path, 'wb') as fh:
        fh.write(blob)

    # Verify: names still resolve, every block unpacks, and the replaced ones are the placeholder.
    data2, entries2, blocks2, sector2 = mpqpack.read_archive(path)
    for request in requests:
        size, _, rest = request.partition(':')
        frames, _, name = rest.partition(':')
        width, _, height = size.partition('x')
        slot = find_slot(entries2, name, len(entries2))
        assert slot is not None, 'lost ' + name
        offset, csize, fsize, _ = blocks2[entries2[slot][3]]
        payload = data2[offset:offset + csize] if csize == fsize else mpqpack.extract(data2, blocks2[entries2[slot][3]], sector2)
        assert payload == dummy_cel(int(frames), int(width), int(height)), 'placeholder mismatch for ' + name
    for index, (offset, csize, fsize, flags) in enumerate(blocks2):
        if flags & 0x00010000:
            continue
        if csize == fsize:
            assert len(data2[offset:offset + csize]) == fsize, 'block %d broken' % index
        else:
            assert len(mpqpack.extract(data2, blocks2[index], sector2)) == fsize, 'block %d broken' % index
    print('rewrote', path, len(blob), 'bytes,', len(blocks2), 'blocks')


main()
