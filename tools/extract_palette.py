#!/usr/bin/env python3
"""Extract a raw file (e.g. a .pal palette) from an MPQ archive.

Usage:
    python extract_palette.py <archive.mpq> <name-in-archive> <out.bin>

Reuses the archive reader that already lives next to the game (tools/mpqpack.py)
but skips its "archive size matches the header" check, because the shipped
archives are patched and therefore longer than the size recorded in the header.
"""

import os
import struct
import sys

sys.path.insert(0, r'D:\桌面\工作区\devilutionx\tools')
import mpqpack  # noqa: E402


def main():
    archive, name, out_path = sys.argv[1:4]
    data = open(archive, 'rb').read()
    magic, hdr_size, arc_size, version, shift, hash_pos, block_pos, hash_size, block_count = \
        struct.unpack('<IIIHHIIII', data[:32])
    assert magic == mpqpack.MPQ_SIGNATURE, 'bad signature'
    assert hdr_size == 32, 'unexpected header size'
    if arc_size != len(data):
        print('note: header says %d bytes, file is %d (patched archive)' % (arc_size, len(data)))

    words = list(struct.unpack('<%dI' % (hash_size * 4), data[hash_pos:hash_pos + hash_size * 16]))
    hash_table = mpqpack.decrypt_block(words, mpqpack.hash_string('(hash table)', 3))
    words = list(struct.unpack('<%dI' % (block_count * 4), data[block_pos:block_pos + block_count * 16]))
    block_table = mpqpack.decrypt_block(words, mpqpack.hash_string('(block table)', 3))
    entries = [tuple(hash_table[i * 4:(i + 1) * 4]) for i in range(hash_size)]
    blocks = [tuple(block_table[i * 4:(i + 1) * 4]) for i in range(block_count)]

    index = mpqpack.find_block(entries, name, hash_size)
    if index is None:
        raise SystemExit('not found in archive: %s' % name)
    payload = mpqpack.extract(data, blocks[index], 512 << shift)
    open(out_path, 'wb').write(payload)
    print('%s: %d bytes -> %s' % (name, len(payload), out_path))


if __name__ == '__main__':
    main()
