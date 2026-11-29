d = open(r'D:\dx-mod\Source\quests.h','rb').read()
print('crlf', d.count(b'\r\n'), 'lf', d.count(b'\n')-d.count(b'\r\n'))
