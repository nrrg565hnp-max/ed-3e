import re
import sys

MAP = r'D:\dx-mod\build\ed-3e-test.map'


def load_publics(path):
    entries = []
    in_publics = False
    with open(path, 'r', errors='replace') as f:
        for line in f:
            if line.startswith('  Address         Publics by Value'):
                in_publics = True
                continue
            if not in_publics:
                continue
            if line.strip() == '' or line.startswith('  Static symbols'):
                if entries and line.strip() == '':
                    break
                continue
            m = re.match(r'\s+([0-9A-Fa-f]{4}):([0-9A-Fa-f]{8})\s+(\S+)\s+([0-9A-Fa-f]{8})', line)
            if m:
                entries.append((int(m.group(4), 16), m.group(3)))
    entries.sort()
    return entries


entries = load_publics(MAP)
print('publics:', len(entries), 'range',
      hex(entries[0][0]) if entries else '-', hex(entries[-1][0]) if entries else '-')

targets = [int(a, 16) for a in sys.argv[1:]]
for target in targets:
    best = None
    for addr, name in entries:
        if addr <= target:
            best = (addr, name)
        else:
            break
    if best is None:
        print(hex(target), '-> ?')
    else:
        print('%s -> %s (+0x%X)' % (hex(target), best[1], target - best[0]))
