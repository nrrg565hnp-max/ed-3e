import bisect
import re
import sys

MAP = r'D:\dx-mod\build\ed-3e-test.map'
BASE = 0x140000000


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
                if va >= BASE:
                    entries.append((va - BASE, m.group(3)))
    entries.sort()
    return entries


entries = load_publics(MAP)
addrs = [a for a, _ in entries]
print('symbols:', len(entries), 'range', hex(addrs[0]), '-', hex(addrs[-1]))

for arg in sys.argv[1:]:
    rva = int(arg, 16)
    i = bisect.bisect_right(addrs, rva) - 1
    print('----', hex(rva))
    for j in range(max(0, i - 2), min(len(entries), i + 3)):
        print('   %s  rva %s%s' % (entries[j][1], hex(entries[j][0]), ' <==' if j == i else ''))
