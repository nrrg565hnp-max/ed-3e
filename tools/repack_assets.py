#!/usr/bin/env python3
"""Rebuild devilutionx.mpq with ed-3e data changes.

The shipped devilutionx.mpq is used as the source of truth: every file listed by
the upstream asset manifest (CMake/Assets.cmake) plus the compiled translations
is extracted from it. Every file under the source tree's ``assets/txtdata``
directory then replaces the copy in the archive (that is where ed-3e edits the
game data: the removed monster, the uniform attribute caps, ...), and the result
is written to a new archive.

Usage:
    python repack_assets.py <source-tree> <in.mpq> <out.mpq>
"""

import io
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mpqpack  # noqa: E402

LANGS = ('be bg cs da de el es et fi fr he hr hu it ja ko pl pt_BR ro ru uk sv tr zh_CN zh_TW').split()


def asset_names(source_tree):
    text = io.open(os.path.join(source_tree, 'CMake', 'Assets.cmake'), encoding='utf-8').read()

    block = re.search(r'set\(devilutionx_assets\n(.*?)\)\n', text, re.S)
    if not block:
        raise SystemExit('could not find the devilutionx_assets list')
    names = [line.strip() for line in block.group(1).splitlines() if line.strip()]

    # Conditionals that apply to a normal SDL2 Windows build.
    for line in text.splitlines():
        if line.startswith('  data/inv/objcurs-widths.txt') or line.startswith('    ui_art/') and line.strip().endswith('.png'):
            name = line.strip()
            if name and ' ' not in name:
                names.append(name)

    names = list(dict.fromkeys(names))
    names += ['%s.gmo' % lang for lang in LANGS]
    return names


def data_overrides(source_tree):
    """Every txtdata file from the source tree, keyed the way the archive names them."""
    assets_root = os.path.join(source_tree, 'assets')
    data_root = os.path.join(assets_root, 'txtdata')
    overrides = {}
    for dirpath, _dirnames, filenames in os.walk(data_root):
        for filename in filenames:
            full = os.path.join(dirpath, filename)
            relative = os.path.relpath(full, assets_root).replace(os.sep, '\\')
            overrides[relative.lower()] = io.open(full, 'rb').read()
    return overrides


def main():
    source_tree, in_mpq, out_mpq = sys.argv[1:4]

    data, entries, blocks, sector = mpqpack.read_archive(in_mpq)
    hash_size = len(entries)

    files = []
    missing = []
    for name in asset_names(source_tree):
        index = mpqpack.find_block(entries, name, hash_size)
        if index is None:
            missing.append(name)
            continue
        files.append((name.replace('/', '\\'), mpqpack.extract(data, blocks[index], sector)))

    overrides = data_overrides(source_tree)
    patched = []
    replaced = []
    updated_files = []
    for name, body in files:
        override = overrides.get(name.lower())
        if override is not None:
            patched.append(name)
            if override != body:
                replaced.append(name)
            body = override
        updated_files.append((name, body))
    files = updated_files

    mpqpack.write_archive(files, out_mpq, sector, 'bzip2')

    print('files  : %d' % len(files))
    print('missing: %d %s' % (len(missing), missing[:5]))
    print('txtdata overrides: %d (changed %d)' % (len(patched), len(replaced)))
    for name in replaced:
        print('  replaced: %s' % name)
    print('output : %s (%d bytes)' % (out_mpq, os.path.getsize(out_mpq)))

    # Re-read and compare every entry against what we intended to write.
    data2, entries2, blocks2, sector2 = mpqpack.read_archive(out_mpq)
    for name, body in files:
        index = mpqpack.find_block(entries2, name, len(entries2))
        if index is None:
            raise SystemExit('verify: %s missing' % name)
        if mpqpack.extract(data2, blocks2[index], sector2) != body:
            raise SystemExit('verify: %s differs' % name)
    print('verify : OK (%d entries round-trip)' % len(files))


if __name__ == '__main__':
    main()
