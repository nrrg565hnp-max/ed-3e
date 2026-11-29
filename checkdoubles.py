import subprocess
files = subprocess.run(['git','show','--name-only','--pretty=format:','HEAD'], capture_output=True, text=True).stdout.split()
files = [f for f in files if f.endswith(('.cpp','.hpp','.h'))]
for f in files:
    data = open(f,'rb').read()
    lines = data.count(b'\n')
    blanks = data.count(b'\r\n\r\n')
    print(f, 'lines', lines, 'blank-pairs', blanks)
