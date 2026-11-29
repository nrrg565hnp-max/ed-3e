"""Build the ed-3e Chinese catalogue.

Merges the upstream `Translations/zh_CN.po` with ed-3e's own additions in
`Translations/ed3e-zh_CN-extra.po` and writes a compiled `.mo`.

Usage:
    python Translations/build_zh.py [output.mo]
"""

import os
import sys

import polib

HERE = os.path.dirname(os.path.abspath(__file__))
BASE = os.path.join(HERE, 'zh_CN.po')
EXTRA = os.path.join(HERE, 'ed3e-zh_CN-extra.po')
OUT = sys.argv[1] if len(sys.argv) > 1 else os.path.join(HERE, 'zh_CN.mo')

base = polib.pofile(BASE)
extra = polib.pofile(EXTRA)

merged = 0
for entry in extra:
    existing = base.find(entry.msgid)
    if existing is None:
        base.append(polib.POEntry(msgid=entry.msgid, msgstr=entry.msgstr))
        merged += 1
        continue
    # ed-3e translations always win; also clear "fuzzy" so the entry is compiled
    if existing.msgstr != entry.msgstr or 'fuzzy' in existing.flags:
        entry_flags = [flag for flag in existing.flags if flag != 'fuzzy']
        existing.flags = entry_flags
        existing.msgstr = entry.msgstr
        merged += 1

base.save_as_mofile(OUT)
print('merged %d entries -> %s (%d total)' % (merged, OUT, len(base)))
