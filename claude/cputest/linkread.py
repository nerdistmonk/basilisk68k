# linkread.py: the run.sh reader protocol for the 'B68KLINK' tests.
# <reader.py> PID           print the results
# <reader.py> PID status    print the status word (DON1 when the test is done)
# <reader.py> PID go        let the app exit
import sys


def results(size):
    """Return the size bytes of results; handle 'status' and 'go' here."""
    pid = int(sys.argv[1])
    mode = sys.argv[2] if len(sys.argv) > 2 else 'show'
    with open(f'/proc/{pid}/maps') as maps, open(f'/proc/{pid}/mem', 'r+b', 0) as mem:
        for line in maps:
            a, b = (int(x, 16) for x in line.split()[0].split('-'))
            if 'rw' not in line.split()[1] or b - a < 32 << 20:
                continue
            mem.seek(a)
            data = mem.read(b - a)
            i = data.find(b'B68KLINK')
            if i < 0:
                continue
            if mode == 'status':
                print(data[i + 8:i + 12].decode('latin-1'))
            elif mode == 'go':
                mem.seek(a + i + 8)
                mem.write(b'GO!!')
            else:
                return data[i + 12:i + 12 + size]
            sys.exit(0)
    sys.exit('no results: the test did not start')
