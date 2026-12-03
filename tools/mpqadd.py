#!/usr/bin/env python3
"""Append new files to an existing MPQ archive without touching the other entries.

Names in an MPQ are only recoverable if the archive carries a readable (listfile), which ours
does not, so a rebuild from a file list is impossible. This tool therefore keeps every existing
block and hash entry exactly where it is, appends the new blocks and inserts the new hash entries
with standard linear probing. The hash table is not resized: the stored entries only carry the
verification hashes (name hash B / file key), not the slot hash, so rehashing them is impossible -
which is fine as long as the table still has room.

Usage:
    python mpqadd.py <archive.mpq> <name=path> [<name=path> ...] <out.mpq>
"""

import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mpqpack  # noqa: E402


def main():
    args = sys.argv[1:]
    if len(args) < 3:
        raise SystemExit(__doc__)
    archive, out_path = args[0], args[-1]
    pairs = [arg.split('=', 1) for arg in args[1:-1]]

    data = open(archive, 'rb').read()
    magic, header_size, archive_size, version, shift, ht_pos, bt_pos, ht_size, bt_count = \
        struct.unpack('<IIIHHIIII', data[:32])
    assert magic == mpqpack.MPQ_SIGNATURE and version == 0 and header_size == 32
    sector_size = 512 << shift

    ht_words = list(struct.unpack('<%dI' % (ht_size * 4), data[ht_pos:ht_pos + ht_size * 16]))
    ht_plain = mpqpack.decrypt_block(ht_words, mpqpack.hash_string('(hash table)', 3))
    bt_words = list(struct.unpack('<%dI' % (bt_count * 4), data[bt_pos:bt_pos + bt_count * 16]))
    bt_plain = mpqpack.decrypt_block(bt_words, mpqpack.hash_string('(block table)', 3))
    blocks = [tuple(bt_plain[i * 4:(i + 1) * 4]) for i in range(bt_count)]
    raw_blocks = [data[off:off + csize] for off, csize, _, _ in blocks]
    assert len(blocks) + len(pairs) <= ht_size, 'hash table is full, cannot append'

    # Append the new blocks after the existing ones.
    out = bytearray(b'\0' * 32)
    new_blocks = []
    for index, (_, csize, fsize, flags) in enumerate(blocks):
        new_blocks.append((len(out), csize, fsize, flags))
        out += raw_blocks[index]

    table = [tuple(ht_plain[i * 4:(i + 1) * 4]) for i in range(ht_size)]
    for name, path in pairs:
        payload = open(path, 'rb').read()
        block_payload, _ = mpqpack.build_block(payload, sector_size, 'bzip2')
        block_index = len(new_blocks)
        new_blocks.append((len(out), len(block_payload), len(payload), 0x80000200))
        out += block_payload

        slot = mpqpack.hash_string(name, 0) % ht_size
        while table[slot][3] != mpqpack.EMPTY:
            slot = (slot + 1) % ht_size
        table[slot] = (mpqpack.hash_string(name, 1), mpqpack.hash_string(name, 2), 0, block_index)
        print('add     : %-50s %d bytes -> block %d (slot %d)' % (name, len(payload), block_index, slot))

    flat_hash = [word for entry in table for word in entry]
    new_ht_pos = len(out)
    out += struct.pack('<%dI' % len(flat_hash),
                       *mpqpack.encrypt_block(flat_hash, mpqpack.hash_string('(hash table)', 3)))
    new_bt_pos = len(out)
    flat_block = [word for block in new_blocks for word in block]
    out += struct.pack('<%dI' % len(flat_block),
                       *mpqpack.encrypt_block(flat_block, mpqpack.hash_string('(block table)', 3)))
    struct.pack_into('<IIIHHIIII', out, 0, mpqpack.MPQ_SIGNATURE, 32, len(out), 0,
                     shift, new_ht_pos, new_bt_pos, ht_size, len(new_blocks))
    open(out_path, 'wb').write(out)

    # Verify: reopen, every block still extracts and the added names resolve.
    data2, entries2, blocks2, sector2 = mpqpack.read_archive(out_path)
    assert len(blocks2) == len(new_blocks)
    for index, (_, _, fsize, flags) in enumerate(blocks2):
        if flags & 0x00010000:
            continue
        got = mpqpack.extract(data2, blocks2[index], sector2)
        assert len(got) == fsize, (index, len(got), fsize)
    for name, path in pairs:
        index = mpqpack.find_block(entries2, name, len(entries2))
        assert index is not None, 'added file not found: ' + name
        payload = open(path, 'rb').read()
        assert mpqpack.extract(data2, blocks2[index], sector2) == payload, 'payload mismatch: ' + name
    # A few existing names must still be found.
    for name in [r'txtdata\items\itemdat.tsv', r'data\inv\objcurs-widths.txt', 'zh_CN.gmo']:
        assert mpqpack.find_block(entries2, name, len(entries2)) is not None, 'lost ' + name
    print('blocks  : %d -> %d (hash table %d slots)' % (bt_count, len(new_blocks), ht_size))
    print('output  : %s (%d bytes, was %d)' % (out_path, len(out), len(data)))


if __name__ == '__main__':
    main()
