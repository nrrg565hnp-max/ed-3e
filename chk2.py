import subprocess
for ref in ['HEAD~1','HEAD']:
    d = subprocess.run(['git','show',f'{ref}:Source/quests.h'], capture_output=True).stdout
    print(ref, 'crlf', d.count(b'\r\n'), 'lf-only', d.count(b'\n')-d.count(b'\r\n'))
