#!/usr/bin/env python3
"""Minimal MPQ (format v0) writer for DevilutionX mods.

Usage:
    python mpqpack.py <src_dir> <out.mpq> [--compress zlib|bzip2|none]
                      [--sector-size 4096] [--no-listfile]

Layout mirrors what smpq produces for mods/hf.mpq: MPQ v0 header (32 bytes),
per-file sector tables, compressed sectors prefixed with a method byte,
encrypted hash/block tables, and a plain-text (listfile).

The archive is re-opened and every entry is extracted again to verify the
result (byte-identical to the source files) unless --no-verify is given.
"""

import argparse
import hashlib
import os
import struct
import sys
import zlib

MPQ_SIGNATURE = 0x1A51504D
EMPTY = 0xFFFFFFFF
FLAG_EXISTS = 0x80000000
FLAG_COMPRESS = 0x00000200
COMP_ZLIB = 0x02
COMP_BZIP2 = 0x10


def _build_crypt_table():
    table = [0] * 0x500
    seed = 0x00100001
    for i in range(0x100):
        idx = i
        for _ in range(5):
            seed = (seed * 125 + 3) % 0x2AAAAB
            hi = (seed & 0xFFFF) << 0x10
            seed = (seed * 125 + 3) % 0x2AAAAB
            lo = seed & 0xFFFF
            table[idx] = (hi | lo) & 0xFFFFFFFF
            idx += 0x100
    return table


CT = _build_crypt_table()


def hash_string(text, hash_type):
    h1 = 0x7FED7FED
    h2 = 0xEEEEEEEE
    for ch in text.upper().encode('ascii'):
        if ch == 0x2F:  # '/'
            ch = 0x5C  # '\'
        h1 = (CT[(hash_type << 8) + ch] ^ (h1 + h2)) & 0xFFFFFFFF
        h2 = (ch + h1 + h2 + (h2 << 5) + 3) & 0xFFFFFFFF
    return h1


def _crypt(words, key, encrypt):
    """Storm's table cipher.

    Encrypting updates the seed from the plaintext input, decrypting updates it
    from the plaintext output; that asymmetry is what makes the two inverse.
    """
    out = []
    seed = 0xEEEEEEEE
    for word in words:
        seed = (seed + CT[0x400 + (key & 0xFF)]) & 0xFFFFFFFF
        value = word ^ ((key + seed) & 0xFFFFFFFF)
        key = ((((~key) & 0xFFFF) << 0x15) + 0x11111111 | (key >> 0x0B)) & 0xFFFFFFFF
        seed = ((word if encrypt else value) + seed + (seed << 5) + 3) & 0xFFFFFFFF
        out.append(value)
    return out


def encrypt_block(words, key):
    return _crypt(words, key, True)


def decrypt_block(words, key):
    return _crypt(words, key, False)


def collect_files(src_dir):
    files = []
    for root, dirs, names in os.walk(src_dir):
        dirs.sort()
        for name in sorted(names):
            path = os.path.join(root, name)
            rel = os.path.relpath(path, src_dir).replace(os.sep, '\\')
            with open(path, 'rb') as fh:
                files.append((rel, fh.read()))
    files.sort(key=lambda item: item[0].lower())
    return files


def build_block(raw, sector_size, method):
    sector_count = max(1, (len(raw) + sector_size - 1) // sector_size)
    table_len = 4 * (sector_count + 1)
    payloads = []
    tried = 0
    for i in range(sector_count):
        chunk = raw[i * sector_size:(i + 1) * sector_size]
        payload = chunk
        if method == 'zlib':
            packed = zlib.compress(chunk, 9)
            if len(packed) < len(chunk):
                payload = bytes([COMP_ZLIB]) + packed
                tried += 1
        elif method == 'bzip2':
            import bz2
            packed = bz2.compress(chunk, 9)
            if len(packed) < len(chunk):
                payload = bytes([COMP_BZIP2]) + packed
                tried += 1
        payloads.append(payload)
    offsets = [table_len]
    for payload in payloads:
        offsets.append(offsets[-1] + len(payload))
    block = struct.pack('<%dI' % (sector_count + 1), *offsets) + b''.join(payloads)
    return block, len(payloads)


def next_pow2(value):
    size = 16
    while size < value:
        size <<= 1
    return size


def write_archive(files, out_path, sector_size, method):
    shift = (sector_size // 512).bit_length() - 1
    assert (512 << shift) == sector_size and 3 <= shift <= 15

    names = [name for name, _ in files]
    if names:
        listfile = ('\r\n'.join(names) + '\r\n').encode('ascii')
        files = list(files) + [('(listfile)', listfile)]

    blob = bytearray(b'\0' * 32)
    blocks = []
    for name, raw in files:
        block, _ = build_block(raw, sector_size, method)
        blocks.append({
            'name': name,
            'offset': len(blob),
            'csize': len(block),
            'fsize': len(raw),
            'flags': (FLAG_EXISTS | FLAG_COMPRESS) & 0xFFFFFFFF,
        })
        blob += block

    hash_size = next_pow2(max(16, 2 * len(blocks)))
    hash_pos = len(blob)
    table = [(EMPTY, EMPTY, EMPTY, EMPTY)] * hash_size
    table = list(table)
    for index, block in enumerate(blocks):
        slot = hash_string(block['name'], 0) % hash_size
        while table[slot][3] != EMPTY:
            slot = (slot + 1) % hash_size
        # [hash A, hash B, locale|platform, block index]
        table[slot] = (hash_string(block['name'], 1), hash_string(block['name'], 2),
                       0, index)

    flat = [word for entry in table for word in entry]
    encrypted = encrypt_block(flat, hash_string('(hash table)', 3))
    blob += struct.pack('<%dI' % len(encrypted), *encrypted)

    block_pos = len(blob)
    flat = []
    for block in blocks:
        flat.extend((block['offset'], block['csize'], block['fsize'], block['flags']))
    encrypted = encrypt_block(flat, hash_string('(block table)', 3))
    blob += struct.pack('<%dI' % len(encrypted), *encrypted)

    struct.pack_into('<IIIHHIIII', blob, 0, MPQ_SIGNATURE, 32, len(blob), 0,
                     shift, hash_pos, block_pos, hash_size, len(blocks))

    with open(out_path, 'wb') as fh:
        fh.write(blob)
    return blocks


def read_archive(path):
    data = open(path, 'rb').read()
    magic, hdr_size, arc_size, version, shift, hash_pos, block_pos, hash_size, block_count = \
        struct.unpack('<IIIHHIIII', data[:32])
    assert magic == MPQ_SIGNATURE, 'bad signature'
    assert version == 0, 'mpqfs only accepts format version 0'
    assert hdr_size == 32
    assert arc_size == len(data), 'archive size mismatch'
    assert hash_size & (hash_size - 1) == 0 and hash_size >= block_count

    words = list(struct.unpack('<%dI' % (hash_size * 4),
                               data[hash_pos:hash_pos + hash_size * 16]))
    hash_table = decrypt_block(words, hash_string('(hash table)', 3))
    words = list(struct.unpack('<%dI' % (block_count * 4),
                               data[block_pos:block_pos + block_count * 16]))
    block_table = decrypt_block(words, hash_string('(block table)', 3))
    entries = [tuple(hash_table[i * 4:(i + 1) * 4]) for i in range(hash_size)]
    blocks = [tuple(block_table[i * 4:(i + 1) * 4]) for i in range(block_count)]
    return data, entries, blocks, 512 << shift


def find_block(entries, name, hash_size):
    slot = hash_string(name, 0) % hash_size
    want = (hash_string(name, 1), hash_string(name, 2))
    for _ in range(hash_size):
        entry = entries[slot]
        if entry[3] == EMPTY:
            return None
        if entry[3] != EMPTY and (entry[0], entry[1]) == want:
            return entry[3]
        slot = (slot + 1) % hash_size
    return None


def extract(data, block, sector_size):
    offset, csize, fsize, flags = block
    assert flags & FLAG_EXISTS, 'missing EXISTS flag'
    raw = data[offset:offset + csize]
    sector_count = (fsize + sector_size - 1) // sector_size
    table_len = 4 * (sector_count + 1)
    offsets = struct.unpack('<%dI' % (sector_count + 1), raw[:table_len])
    assert offsets[0] == table_len, 'sector table must start at its own length'
    out = bytearray()
    for i in range(sector_count):
        chunk = raw[offsets[i]:offsets[i + 1]]
        expect = min(sector_size, fsize - i * sector_size)
        if len(chunk) == expect:
            out += chunk
            continue
        method = chunk[0]
        if method == COMP_ZLIB:
            out += zlib.decompress(chunk[1:])
        elif method == COMP_BZIP2:
            import bz2
            out += bz2.decompress(chunk[1:])
        else:
            raise ValueError('unsupported compression method %#x' % method)
    assert len(out) == fsize, 'size mismatch while extracting'
    return bytes(out)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('src')
    parser.add_argument('out')
    parser.add_argument('--compress', choices=['zlib', 'bzip2', 'none'], default='zlib')
    parser.add_argument('--sector-size', type=int, default=4096)
    parser.add_argument('--no-verify', action='store_true')
    args = parser.parse_args()

    files = collect_files(args.src)
    if not files:
        sys.exit('no files in %s' % args.src)

    os.makedirs(os.path.dirname(os.path.abspath(args.out)) or '.', exist_ok=True)
    blocks = write_archive(files, args.out, args.sector_size, args.compress)

    print('packed %d files -> %s (%d bytes)' % (len(blocks), args.out, os.path.getsize(args.out)))
    for block in blocks:
        print('  %-46s %8d -> %8d' % (block['name'], block['fsize'], block['csize']))

    if args.no_verify:
        return

    data, entries, block_table, sector_size = read_archive(args.out)
    hash_size = len(entries)
    for name, raw in files:
        index = find_block(entries, name, hash_size)
        assert index is not None, 'cannot look up %s' % name
        got = extract(data, block_table[index], sector_size)
        assert hashlib.sha256(got).digest() == hashlib.sha256(raw).digest(), 'content mismatch: %s' % name
    print('verify: OK (%d/%d entries round-trip byte-identical)' % (len(files), len(files)))


if __name__ == '__main__':
    main()
