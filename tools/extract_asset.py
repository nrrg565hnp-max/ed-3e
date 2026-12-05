#!/usr/bin/env python3
"""Extract one file from an MPQ archive, including encrypted and compressed entries.

Usage:
    python extract_asset.py <archive.mpq> <name-in-archive> <out.bin>

The archive reader next to the game (tools/mpqpack.py) can find blocks and decrypt
the hash/block tables, and it decompresses zlib and bzip2 sectors, but it does not
handle *encrypted files*: the sector offset table of such a file is encrypted with
the file key (the hash of the file's base name), and every sector is encrypted with
that key plus the sector index.
"""

import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mpqpack  # noqa: E402

FLAG_ENCRYPTED = 0x00010000
FLAG_SINGLE_UNIT = 0x01000000


def read_tables(path):
    data = open(path, 'rb').read()
    magic, header_size, archive_size, version, shift, ht_pos, bt_pos, ht_size, bt_count = \
        struct.unpack('<IIIHHIIII', data[:32])
    assert magic == mpqpack.MPQ_SIGNATURE, 'bad signature'
    words = list(struct.unpack('<%dI' % (ht_size * 4), data[ht_pos:ht_pos + ht_size * 16]))
    ht = mpqpack.decrypt_block(words, mpqpack.hash_string('(hash table)', 3))
    words = list(struct.unpack('<%dI' % (bt_count * 4), data[bt_pos:bt_pos + bt_count * 16]))
    bt = mpqpack.decrypt_block(words, mpqpack.hash_string('(block table)', 3))
    blocks = [tuple(bt[i * 4:(i + 1) * 4]) for i in range(bt_count)]
    return data, ht, ht_size, blocks, 512 << shift


def find_block(ht, ht_size, name):
    want = (mpqpack.hash_string(name, 1), mpqpack.hash_string(name, 2))
    slot = mpqpack.hash_string(name, 0) % ht_size
    for _ in range(ht_size):
        entry = ht[slot * 4:(slot + 1) * 4]
        if entry[3] == mpqpack.EMPTY:
            return None
        if entry[0] == want[0] and entry[1] == want[1]:
            return entry[3]
        slot = (slot + 1) % ht_size
    return None


def decrypt_words(raw, key):
    word_count = len(raw) // 4
    if word_count == 0:
        return b''
    words = list(struct.unpack('<%dI' % word_count, raw[:word_count * 4]))
    plain = mpqpack.decrypt_block(words, key)
    return struct.pack('<%dI' % word_count, *plain) + raw[word_count * 4:]


def extract_file(archive, name):
    data, ht, ht_size, blocks, sector_size = read_tables(archive)
    index = find_block(ht, ht_size, name)
    if index is None:
        raise SystemExit('not in archive: %s' % name)
    offset, csize, fsize, flags = blocks[index]
    raw = data[offset:offset + csize]
    print('block %d: csize %d fsize %d flags %#x' % (index, csize, fsize, flags))

    encrypted = bool(flags & FLAG_ENCRYPTED)
    base_name = name.split('\\')[-1]
    key = mpqpack.hash_string(base_name, 3) if encrypted else 0

    if encrypted:
        # The sector offset table is encrypted with key - 1, the sectors with key + index.
        raw = decrypt_words(raw, (key - 1) & 0xFFFFFFFF)

    if flags & FLAG_SINGLE_UNIT:
        sector_count = 1
    else:
        sector_count = (fsize + sector_size - 1) // sector_size

    if sector_count == 1 and not (flags & mpqpack.FLAG_COMPRESS):
        payload = raw
        if encrypted:
            payload = decrypt_words(raw, key)
        out = payload[:fsize]
    else:
        table_len = 4 * (sector_count + 1)
        offsets = list(struct.unpack('<%dI' % (sector_count + 1), raw[:table_len]))
        assert offsets[0] == table_len, 'sector table mismatch (%d vs %d)' % (offsets[0], table_len)
        out = bytearray()
        for i in range(sector_count):
            chunk = raw[offsets[i]:offsets[i + 1]]
            expect = min(sector_size, fsize - i * sector_size)
            if encrypted:
                chunk = decrypt_words(chunk, key + i)
            if len(chunk) == expect:
                out += chunk
                continue
            method = chunk[0]
            if method == mpqpack.COMP_ZLIB:
                import zlib
                out += zlib.decompress(chunk[1:])
            elif method == mpqpack.COMP_BZIP2:
                import bz2
                out += bz2.decompress(chunk[1:])
            else:
                raise SystemExit('unsupported compression method %#x' % method)
        out = bytes(out)

    assert len(out) == fsize, 'size mismatch: %d != %d' % (len(out), fsize)
    return out


def main():
    archive, name, out_path = sys.argv[1:4]
    payload = extract_file(archive, name)
    open(out_path, 'wb').write(payload)
    print('wrote %s (%d bytes)' % (out_path, len(payload)))


if __name__ == '__main__':
    main()
