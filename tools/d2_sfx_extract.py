"""Extract Diablo II sound files (IMA ADPCM, MPQ compression 0x40/0x80) as PCM WAV.

MPQ sound files are stored as an IMA ADPCM WAV, compressed with Storm's ADPCM (0x40 mono,
0x80 stereo). The MPQ key for a FIX_KEY encrypted file is
`(hash(basename, FILE_KEY) + blockOffset) ^ fileSize` (see mpqfs' mpq_crypto.c).

Usage: python d2_sfx_extract.py <archive.mpq> <name> <out.wav>
"""

import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mpqpack  # noqa: E402

FLAG_COMPRESS = 0x00000200
FLAG_ENCRYPTED = 0x00010000
FLAG_FIX_KEY = 0x00020000

IMA_INDEX_TABLE = [-1, -1, -1, -1, 2, 4, 6, 8, -1, -1, -1, -1, 2, 4, 6, 8]
IMA_STEP_TABLE = [
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31,
    34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143,
    157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658,
    724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024,
    3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899,
    15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767,
]


def file_key(name, offset, file_size, adjust):
    base = name.split("\\")[-1]
    key = mpqpack.hash_string(base, 3)
    if adjust:
        key = ((key + offset) ^ file_size) & 0xFFFFFFFF
    return key


def decrypt_sector(chunk, key):
    words = struct.unpack("<%dI" % (len(chunk) // 4), chunk[:len(chunk) // 4 * 4])
    plain = struct.pack("<%dI" % len(words), *mpqpack.decrypt_block(words, key))
    return plain + chunk[len(chunk) // 4 * 4:]


def read_adpcm(archive_path, name):
    data, entries, blocks, sector = mpqpack.read_archive(archive_path)
    index = mpqpack.find_block(entries, name, len(entries))
    if index is None:
        raise FileNotFoundError(name)
    offset, csize, fsize, flags = blocks[index]
    raw = data[offset:offset + csize]
    if not flags & FLAG_COMPRESS:
        raise ValueError("file is not compressed")
    encrypted = bool(flags & FLAG_ENCRYPTED)
    key = file_key(name, offset, fsize, bool(flags & FLAG_FIX_KEY)) if encrypted else 0

    count = (fsize + sector - 1) // sector
    table_len = 4 * (count + 1)
    offsets = struct.unpack("<%dI" % (count + 1), raw[:table_len])
    parts = []
    for i in range(count):
        chunk = raw[offsets[i]:offsets[i + 1]]
        if encrypted:
            chunk = decrypt_sector(chunk, (key + i) & 0xFFFFFFFF)
        method = chunk[0]
        if method not in (0x40, 0x80):
            raise ValueError("unexpected compression method %#x" % method)
        parts.append(chunk[1:])
    return b"".join(parts)


def ima_decode(data, channels):
    # Parse a RIFF/WAVE with IMA ADPCM (format tag 0x11).
    if data[:4] != b"RIFF":
        raise ValueError("not a WAV: %r" % data[:8])
    pos = 12
    fmt = None
    payload = None
    while pos + 8 <= len(data):
        chunk_id = data[pos:pos + 4]
        size = struct.unpack("<I", data[pos + 4:pos + 8])[0]
        body = data[pos + 8:pos + 8 + size]
        if chunk_id == b"fmt ":
            fmt = struct.unpack("<HHIIHH", body[:16])
        elif chunk_id == b"data":
            payload = body
        pos += 8 + size + (size & 1)
    if fmt is None or payload is None:
        raise ValueError("no fmt/data chunk")
    format_tag, channel_count, sample_rate, _, block_align, bits = fmt
    if format_tag != 0x11:
        raise ValueError("unexpected fmt tag %#x" % format_tag)
    samples_per_block = (block_align - 4 * channel_count) * 2 // channel_count + 1
    out = bytearray()
    for block_start in range(0, len(payload), block_align):
        block = payload[block_start:block_start + block_align]
        if len(block) < block_align:
            break
        predictors = []
        indexes = []
        for ch in range(channel_count):
            predictor, index_byte, _ = struct.unpack("<hBB", block[ch * 4:ch * 4 + 4])
            predictors.append(predictor)
            indexes.append(index_byte)
        samples = [[predictor] for predictor in predictors]
        pos = 4 * channel_count
        for _ in range(samples_per_block - 1):
            if pos >= len(block):
                break
            byte = block[pos]
            pos += 1
            for nibble in (byte & 0xF, byte >> 4):
                for ch in range(channel_count):
                    step = IMA_STEP_TABLE[indexes[ch]]
                    diff = step >> 3
                    if nibble & 1:
                        diff += step >> 2
                    if nibble & 2:
                        diff += step >> 1
                    if nibble & 4:
                        diff += step
                    if nibble & 8:
                        predictors[ch] -= diff
                    else:
                        predictors[ch] += diff
                    predictors[ch] = max(-32768, min(32767, predictors[ch]))
                    indexes[ch] = max(0, min(88, indexes[ch] + IMA_INDEX_TABLE[nibble]))
                    samples[ch].append(predictors[ch])
        for i in range(len(samples[0])):
            for ch in range(channel_count):
                out += struct.pack("<h", samples[ch][i])
    return channel_count, sample_rate, bytes(out)


def write_wav(path, channels, sample_rate, pcm):
    byte_rate = sample_rate * channels * 2
    with open(path, "wb") as handle:
        handle.write(b"RIFF")
        handle.write(struct.pack("<I", 36 + len(pcm)))
        handle.write(b"WAVEfmt ")
        handle.write(struct.pack("<IHHIIHH", 16, 1, channels, sample_rate, byte_rate, channels * 2, 16))
        handle.write(b"data")
        handle.write(struct.pack("<I", len(pcm)))
        handle.write(pcm)


def main():
    archive, name, out = sys.argv[1:4]
    wav = read_adpcm(archive, name)
    channels, rate, pcm = ima_decode(wav, 1)
    write_wav(out, channels, rate, pcm)
    print("%s -> %s (%d Hz, %d ch, %d bytes PCM, %.2fs)" % (
        name, out, rate, channels, len(pcm), len(pcm) / (rate * channels * 2)))


if __name__ == "__main__":
    main()
