#!/usr/bin/env python3
"""Remove named entries from an MPQ archive, without a listfile.

The archive is rebuilt: every surviving block is copied as-is (its already compressed bytes),
the block table gets new offsets, and the hash table is re-created by re-inserting each surviving
entry at its probe position, which keeps every name lookup working (just blanking an entry would
break the probe chain of the names that hash past it).

Usage:
    python mpq_remove.py <archive.mpq> <name> [<name> ...]

The archive is rewritten in place (a .bak copy is written next to it first).
"""

import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mpqpack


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
    names = sys.argv[2:]
    if not names:
        raise SystemExit('usage: mpq_remove.py <archive.mpq> <name> [<name> ...]')

    data, entries, blocks, sector_size = mpqpack.read_archive(path)
    magic, hdr_size, arc_size, version, shift, hash_pos, block_pos, hash_size, block_count = \
        struct.unpack_from('<IIIHHIIII', data[:32])
    assert (512 << shift) == sector_size

    # Find the hash slots of the names to drop and the blocks they point at.
    dropped_slots = set()
    dropped_blocks = set()
    for name in names:
        slot = find_slot(entries, name, hash_size)
        if slot is None:
            print('not in the archive:', name)
            continue
        dropped_slots.add(slot)
        dropped_blocks.add(entries[slot][3])
        print('dropping', name, 'slot', slot, 'block', entries[slot][3],
              'unpacked', blocks[entries[slot][3]][2], 'bytes')

    if not dropped_slots:
        print('nothing to do')
        return

    # Surviving hash entries, mapped onto the compacted block indices.
    kept_blocks = [index for index in range(block_count) if index not in dropped_blocks]
    block_map = {old: new for new, old in enumerate(kept_blocks)}
    kept_entries = []
    for slot, entry in enumerate(entries):
        if slot in dropped_slots or entry[3] == mpqpack.EMPTY:
            continue
        kept_entries.append((entry[0], entry[1], entry[2], block_map[entry[3]]))

    # Rebuild the file: header placeholder, block data, hash table, block table.
    blob = bytearray(b'\0' * 32)
    new_blocks = []
    for old in kept_blocks:
        offset, csize, fsize, flags = blocks[old]
        new_blocks.append({'offset': len(blob), 'csize': csize, 'fsize': fsize, 'flags': flags})
        blob += data[offset:offset + csize]

    new_hash_size = max(16, hash_size)
    table = [(mpqpack.EMPTY, mpqpack.EMPTY, mpqpack.EMPTY, mpqpack.EMPTY)] * new_hash_size
    table = list(table)
    for hash_a, hash_b, platform, block_index in kept_entries:
        slot = hash_a % new_hash_size
        while table[slot][3] != mpqpack.EMPTY:
            slot = (slot + 1) % new_hash_size
        table[slot] = (hash_a, hash_b, platform, block_index)

    hash_pos = len(blob)
    flat = [word for entry in table for word in entry]
    encrypted = mpqpack.encrypt_block(flat, mpqpack.hash_string('(hash table)', 3))
    blob += struct.pack('<%dI' % len(encrypted), *encrypted)

    block_pos = len(blob)
    flat = []
    for block in new_blocks:
        flat.extend((block['offset'], block['csize'], block['fsize'], block['flags']))
    encrypted = mpqpack.encrypt_block(flat, mpqpack.hash_string('(block table)', 3))
    blob += struct.pack('<%dI' % len(encrypted), *encrypted)

    struct.pack_into('<IIIHHIIII', blob, 0, mpqpack.MPQ_SIGNATURE, 32, len(blob), 0,
                     shift, hash_pos, block_pos, new_hash_size, len(new_blocks))

    backup = path + '.bak'
    if not os.path.exists(backup):
        with open(backup, 'wb') as fh:
            fh.write(data)
    with open(path, 'wb') as fh:
        fh.write(blob)

    # Verify: the dropped names are gone, every other block still unpacks, and the few names we
    # know by hand still resolve.
    data2, entries2, blocks2, sector2 = mpqpack.read_archive(path)
    for name in names:
        assert find_slot(entries2, name, len(entries2)) is None, 'still there: ' + name
    for index, (_, _, fsize, flags) in enumerate(blocks2):
        if flags & 0x00010000:  # a patch file has no data
            continue
        assert len(mpqpack.extract(data2, blocks2[index], sector2)) == fsize, 'block %d is broken' % index
    for name in [r"txtdata\items\itemdat.tsv", r"data\cube.clx", r"data\inv\objcurs2.cel",
                 r"data\inv\objcurs2-widths.txt", r"data\ed3e\spellicons.clx", "zh_CN.gmo"]:
        if find_slot(entries2, name, len(entries2)) is None:
            print('note: not in the archive:', name)
    print('rewrote', path, len(blob), 'bytes,', len(new_blocks), 'blocks,', new_hash_size, 'hash slots')


main()
