p = r'D:\dx-mod\Source\loadsave.cpp'
data = open(p,'rb').read()
before = data.count(b'\r\n\r\n')
data = data.replace(b'\r\n\r\n', b'\r\n')
open(p,'wb').write(data)
print('collapsed', before, '-> lines', data.count(b'\n'))
