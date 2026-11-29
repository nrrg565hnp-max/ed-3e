import subprocess, os
files = subprocess.run(['git','diff','--name-only','c60833a','HEAD'], capture_output=True, text=True).stdout.split()
fixed = []
for f in files:
    if not f.endswith(('.cpp','.hpp','.h','.txt','.md')):
        continue
    if not os.path.exists(f):
        continue
    base = subprocess.run(['git','show',f'c60833a:{f}'], capture_output=True).stdout
    cur = open(f,'rb').read()
    if not base:
        continue
    base_lf_only = base.count(b'\n') - base.count(b'\r\n')
    base_crlf = base.count(b'\r\n')
    cur_lf_only = cur.count(b'\n') - cur.count(b'\r\n')
    cur_crlf = cur.count(b'\r\n')
    if base_crlf == 0 and base_lf_only > 0 and cur_crlf > 0:
        new = cur.replace(b'\r\n', b'\n')
        open(f,'wb').write(new)
        fixed.append(f)
print('converted to LF:', fixed)
