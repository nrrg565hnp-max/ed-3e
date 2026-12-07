"""Extract a file out of a Diablo II MPQ by name (handles compression and encryption).

Usage: python d2_extract.py <archive.mpq> <name-in-archive> [out.txt]
"""

import os
import struct
import sys
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mpqpack  # noqa: E402

FLAG_COMPRESS = 0x00000200
FLAG_ENCRYPTED = 0x00010000
FLAG_FIX_KEY = 0x00020000


def decompress_chunk(chunk):
    method = chunk[0]
    if method == 0x02:
        return zlib.decompress(chunk[1:])
    if method == 0x10:
        import bz2
        return bz2.decompress(chunk[1:])
    raise ValueError("unsupported compression %#x" % method)


def read_file(archive, name):
    data_all, entries, blocks, sector = mpqpack.read_archive(archive)
    index = mpqpack.find_block(entries, name, len(entries))
    if index is None:
        return None
    offset, csize, fsize, flags = blocks[index]
    raw = data_all[offset:offset + csize]
    key = mpqpack.hash_string(name, 3) if (flags & FLAG_ENCRYPTED) else 0
    if flags & FLAG_FIX_KEY:
        key = (key + offset) & 0xFFFFFFFF
    if flags & FLAG_COMPRESS:
        count = (fsize + sector - 1) // sector
        offsets = struct.unpack("<%dI" % (count + 1), raw[:4 * (count + 1)])
        out = bytearray()
        for i in range(count):
            chunk = raw[offsets[i]:offsets[i + 1]]
            if flags & FLAG_ENCRYPTED:
                words = struct.unpack("<%dI" % (len(chunk) // 4), chunk[:len(chunk) // 4 * 4])
                dec = mpqpack.decrypt_block(words, (key + i) & 0xFFFFFFFF)
                chunk = struct.pack("<%dI" % len(dec), *dec) + chunk[len(chunk) // 4 * 4:]
            expect = min(sector, fsize - i * sector)
            out += chunk if len(chunk) == expect else decompress_chunk(chunk)
        return bytes(out)
    if flags & FLAG_ENCRYPTED:
        words = struct.unpack("<%dI" % (csize // 4), raw)
        return struct.pack("<%dI" % len(words), *mpqpack.decrypt_block(words, key))
    return raw


def main():
    archive, name = sys.argv[1], sys.argv[2]
    blob = read_file(archive, name)
    if blob is None:
        print("not found:", name)
        return 1
    if len(sys.argv) > 3:
        with open(sys.argv[3], "wb") as handle:
            handle.write(blob)
        print("wrote", sys.argv[3], len(blob), "bytes")
    else:
        sys.stdout.buffer.write(blob)
    return 0


if __name__ == "__main__":
    sys.exit(main())
