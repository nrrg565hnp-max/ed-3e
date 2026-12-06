#!/usr/bin/env python3
"""Build devilutionx.mpq from the ed-3e source tree.

The archive only ever contains what ed-3e itself adds on top of the retail game: the txtdata
tables, the Chinese translation, the mod's own panel artwork and its own spell icon sheet. Every
vanilla asset (including the original spell icon sheets) is left to the player's own DIABDAT.MPQ,
which is also why nothing taken from the retail game or from Hellfire / Diablo II may end up here.

Usage:
    python make_archive.py <devilutionx.mpq>

The previous archive is kept as <devilutionx.mpq>.bak.
"""

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import mpqpack

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
MPQFILES = os.path.join(ROOT, 'assets', 'mpqfiles')
TXTData = os.path.join(ROOT, 'assets', 'txtdata')
DATA = os.path.join(ROOT, 'assets', 'data')
UI_ART = os.path.join(ROOT, 'assets', 'ui_art')
TRANSLATIONS = os.path.join(ROOT, 'Translations')

# Files under assets/txtdata that are documentation, not game data.
SKIP_TXTDATA = {
    'Readme.md',
    'classes\\README.md',
    'sound\\effects-unused.tsv',
    'text\\textdat-unused.tsv',
}


def collect():
    files = []
    names = set()

    def add(name, path):
        if name in names:
            return
        with open(path, 'rb') as handle:
            files.append((name, handle.read()))
        names.add(name)

    for dirpath, _, filenames in os.walk(TXTData):
        for filename in sorted(filenames):
            full = os.path.join(dirpath, filename)
            rel = os.path.relpath(full, TXTData).replace('/', '\\')
            if rel in SKIP_TXTDATA:
                continue
            add('txtdata\\' + rel, full)

    add('zh_CN.gmo', os.path.join(TRANSLATIONS, 'zh_CN.mo'))

    for dirpath, _, filenames in os.walk(MPQFILES):
        for filename in sorted(filenames):
            full = os.path.join(dirpath, filename)
            rel = os.path.relpath(full, MPQFILES).replace('/', '\\')
            add(rel, full)

    for dirpath, _, filenames in os.walk(DATA):
        for filename in sorted(filenames):
            full = os.path.join(dirpath, filename)
            rel = os.path.relpath(full, DATA).replace('/', '\\')
            add('data\\' + rel, full)

    for dirpath, _, filenames in os.walk(UI_ART):
        for filename in sorted(filenames):
            full = os.path.join(dirpath, filename)
            rel = os.path.relpath(full, UI_ART).replace('/', '\\')
            add('ui_art\\' + rel, full)

    return files


def main():
    if len(sys.argv) != 2:
        raise SystemExit('usage: make_archive.py <devilutionx.mpq>')
    out_path = sys.argv[1]
    files = collect()
    if os.path.exists(out_path):
        backup = out_path + '.bak'
        if not os.path.exists(backup):
            with open(out_path, 'rb') as src, open(backup, 'wb') as dst:
                dst.write(src.read())
    mpqpack.write_archive(files, out_path, 4096, 'zlib')
    print('wrote', out_path, 'with', len(files), 'files')

    data, entries, blocks, sector = mpqpack.read_archive(out_path)
    for name, _ in files:
        assert mpqpack.find_block(entries, name, len(entries)) is not None, 'lost ' + name
    for name in ['data\\spelicon.cel', 'data\\spelli2.cel', 'data\\inv']:
        assert mpqpack.find_block(entries, name, len(entries)) is None, 'must not ship ' + name
    for index, (_, _, fsize, flags) in enumerate(blocks):
        if flags & 0x00010000:
            continue
        assert len(mpqpack.extract(data, blocks[index], sector)) == fsize
    print('verified:', len(blocks), 'blocks,', len(data), 'bytes')


main()
