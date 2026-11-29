import io
import os

ROOT = r'D:\dx-mod'
FILES = [
    'CMakeLists.txt',
    'Source/init.cpp',
    'Source/utils/paths.cpp',
    'Source/diablo.h',
    'Source/diablo.cpp',
    'Source/options.cpp',
    'Source/engine/assets.cpp',
    'Source/pfile.cpp',
    'Source/monster.cpp',
    'Source/items.cpp',
]

for rel in FILES:
    path = os.path.join(ROOT, rel.replace('/', '\\'))
    data = open(path, 'rb').read()
    fixed = data.replace(b'\r\n', b'\n')
    if fixed != data:
        open(path, 'wb').write(fixed)
        print('normalized', rel)
    else:
        print('unchanged ', rel)
