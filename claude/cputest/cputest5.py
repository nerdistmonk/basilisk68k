import struct, sys
# cputest5.py <pid> [status|go|show]: two compiled Scc in a row after a flag reload (see cputest5.s)
pid = int(sys.argv[1]); mode = sys.argv[2] if len(sys.argv) > 2 else 'show'
TAG = b'B68KCPU5'
def find():
    with open(f'/proc/{pid}/maps') as m, open(f'/proc/{pid}/mem', 'rb', 0) as mem:
        for line in m:
            a, b = (int(x, 16) for x in line.split()[0].split('-'))
            if 'rw' not in line.split()[1] or b - a < 32 << 20: continue
            mem.seek(a); data = mem.read(b - a)
            i = data.find(TAG)
            if i >= 0: return a + i
    return None
addr = find()
if addr is None: print('none'); sys.exit(1)
with open(f'/proc/{pid}/mem', 'r+b', 0) as mem:
    mem.seek(addr); blk = mem.read(32 + 4 * 15)
    if mode == 'status': print(blk[8:12].decode('latin-1')); sys.exit(0)
    if mode == 'go': mem.seek(addr + 8); mem.write(b'GO!!'); print('go'); sys.exit(0)
R = struct.unpack('>15I', blk[32:32 + 60])
bad = 0
def chk(name, got, want):
    global bad
    bad += got != want
    print(f"{'ok ' if got == want else 'BAD'} {name:34s} got {got:#010x} want {want:#010x}")
for n, ccr in enumerate((0x08, 0x04, 0x01, 0x0d, 0x00)):
    want = (0xff0000 if ccr & 4 else 0) | (0xff00 if ccr & 8 else 0) | (0xff if ccr & 1 else 0)
    chk(f'CCR {ccr:#04x}: first call', R[3 * n], want)
    chk(f'CCR {ccr:#04x}: last call', R[3 * n + 1], want)
    chk(f'CCR {ccr:#04x}: calls that differ', R[3 * n + 2], 0)
print('bad', bad)
