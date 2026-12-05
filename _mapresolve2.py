import re
import sys

MAP = r'D:\dx-mod\build\ed-3e-test.map'


def load_publics(path):
    entries = []
    in_publics = False
    with open(path, 'r', errors='replace') as f:
        for line in f:
            if 'Publics by Value' in line:
                in_publics = True
                continue
            if not in_publics:
                continue
            m = re.match(r'\s+([0-9A-Fa-f]{4}):([0-9A-Fa-f]{8})\s+(\S+)\s+([0-9A-Fa-f]{16})', line)
            if m:
                va = int(m.group(4), 16)
                if va != 0:
                    entries.append((va, m.group(3)))
    entries.sort()
    return entries


entries = load_publics(MAP)
print('publics:', len(entries), hex(entries[0][0]), '->', hex(entries[-1][0]))

base = 0x140000000
print('assumed image base:', hex(base))

for arg in sys.argv[1:]:
    rva = int(arg, 16)
    target = base + rva
    best = None
    for addr, name in entries:
        if addr <= target:
            best = (addr, name)
        else:
            break
    if best is None:
        print(hex(rva), '-> ?')
    else:
        print('rva %s -> %s (+0x%X)' % (hex(rva), best[1], target - best[0]))
