# powread.py <pid> [status|go]: read powtest.s results from guest memory (or its status, or tell it to go).
import struct, sys
pid = int(sys.argv[1]); mode = sys.argv[2] if len(sys.argv) > 2 else 'show'
TAG = b'B68KPOW1'
def find():
    with open(f'/proc/{pid}/maps') as m, open(f'/proc/{pid}/mem', 'rb', 0) as mem:
        for line in m:
            a, b = (int(x, 16) for x in line.split()[0].split('-'))
            if 'rw' not in line.split()[1] or b - a < 32 << 20: continue
            mem.seek(a); data = mem.read(b - a)
            i = data.find(TAG)
            if i >= 0: return a + i
addr = find()
if addr is None: print('none'); sys.exit(1)
with open(f'/proc/{pid}/mem', 'r+b', 0) as mem:
    mem.seek(addr); blk = mem.read(2048)
    if mode == 'status': print(blk[8:12].decode('latin-1')); sys.exit(0)
    if mode == 'go': mem.seek(addr + 8); mem.write(b'GO!!'); print('go'); sys.exit(0)
for i, nm in enumerate(['-0 ^ 0', '+0 ^ 0', '-0 ^ -0', '1 ^ 0', '2 ^ 3', '+0 ^ -1']):
    r = blk[32 + 16 * i:][:16]
    print(f'{nm:10s} fpsr {r[:4].hex()}  result {r[4:6].hex()} {r[6:14].hex()}')
