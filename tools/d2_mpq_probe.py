"""Read the (listfile) of a Diablo II MPQ set and search it for the assets ed-3e needs.

Storm files may be compressed (zlib 0x02 / bzip2 0x10), encrypted (sector key = file key + sector
index) or both. mpqpack only decompresses, so the decryption is done here.

Usage: python d2_mpq_probe.py <d2 directory> [keyword ...]
Prints, per archive, the file names that match any keyword (case insensitive, backslash paths).
"""

import os
import struct
import sys
import zlib

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mpqpack  # noqa: E402

FLAG_ENCRYPTED = 0x00010000
FLAG_FIX_KEY = 0x00020000
FLAG_COMPRESS = 0x00000200


def decompress_chunk(chunk):
    if len(chunk) == 0:
        return b""
    method = chunk[0]
    if method == 0x02:
        return zlib.decompress(chunk[1:])
    if method == 0x10:
        import bz2
        return bz2.decompress(chunk[1:])
    raise ValueError("unsupported compression method %#x" % method)


def read_file(archive_path, name, cache):
    if archive_path not in cache:
        cache[archive_path] = mpqpack.read_archive(archive_path)
    data_all, entries, blocks, sector = cache[archive_path]
    index = mpqpack.find_block(entries, name, len(entries))
    if index is None:
        return None
    offset, csize, fsize, flags = blocks[index]
    raw = data_all[offset:offset + csize]
    key = mpqpack.hash_string(name, 3) if (flags & FLAG_ENCRYPTED) else 0
    if flags & FLAG_FIX_KEY:
        # Storm's FIX_KEY files mix the file's own offset into the key.
        key = (key + offset) & 0xFFFFFFFF
    if flags & FLAG_COMPRESS:
        count = (fsize + sector - 1) // sector
        offsets = struct.unpack("<%dI" % (count + 1), raw[:4 * (count + 1)])
        out = bytearray()
        for i in range(count):
            chunk = raw[offsets[i]:offsets[i + 1]]
            if flags & FLAG_ENCRYPTED:
                words = struct.unpack("<%dI" % (len(chunk) // 4), chunk)
                chunk = struct.pack("<%dI" % len(words),
                                    *mpqpack.decrypt_block(words, (key + i) & 0xFFFFFFFF))
            expect = min(sector, fsize - i * sector)
            out += chunk if len(chunk) == expect else decompress_chunk(chunk)
        return bytes(out)
    if flags & FLAG_ENCRYPTED:
        words = struct.unpack("<%dI" % (csize // 4), raw)
        raw = struct.pack("<%dI" % len(words), *mpqpack.decrypt_block(words, key))
    return raw


def read_listfile(archive_path, cache):
    blob = read_file(archive_path, "(listfile)", cache)
    if blob is None:
        return None
    text = blob.decode("latin-1", errors="replace")
    return [line.strip() for line in text.splitlines() if line.strip()]


def main():
    directory = sys.argv[1]
    keywords = [k.lower() for k in sys.argv[2:]] or ["gem", "rune", "cow", "bovin"]
    cache = {}
    for name in sorted(os.listdir(directory)):
        if not name.lower().endswith(".mpq"):
            continue
        path = os.path.join(directory, name)
        try:
            listfile = read_listfile(path, cache)
        except Exception as error:  # noqa: BLE001
            print("== %s: cannot read listfile (%s)" % (name, error))
            continue
        if listfile is None:
            print("== %s: no (listfile)" % name)
            continue
        matches = [entry for entry in listfile if any(k in entry.lower() for k in keywords)]
        print("== %s: %d entries, %d matches" % (name, len(listfile), len(matches)))
        for entry in matches:
            print("   ", entry)


if __name__ == "__main__":
    main()
