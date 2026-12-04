import struct, sys
pid = int(sys.argv[1]); mode = sys.argv[2] if len(sys.argv) > 2 else 'show'
TAG = b'B68KCPU4'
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
    mem.seek(addr); blk = mem.read(32 + 4 * 20)
    if mode == 'status': print(blk[8:12].decode('latin-1')); sys.exit(0)
    if mode == 'go': mem.seek(addr + 8); mem.write(b'GO!!'); print('go'); sys.exit(0)
R = struct.unpack('>20I', blk[32:32 + 80])
s = lambda v: v - (1 << 32) if v & 0x80000000 else v
c40 = R[19] == 4
bad = 0
def chk(name, got, want):
    global bad
    bad += got != want
    print(f"{'ok ' if got == want else 'BAD'} {name:34s} got {got:#010x} want {want:#010x}")
# Expected values are what fs-uae does (Exception_normal, non-MMU mode).
fsz, f3 = (12, 0x200c) if c40 else (92, 0xb00c)
print('CPU', '68040' if c40 else '68030')
for base, n, under, usz in ((0, 'TRAP #9', 0x00a4, 8), (10, 'DIVU by zero', 0x2014, 12)):
    chk(f'{n}: ran the odd address', R[base + 8], 0)
    chk(f'{n}: address error format', R[base], f3)
    chk(f'{n}: stacked PC - next', s(R[base + 1]), 0)
    chk(f'{n}: A7 change', s(R[base + 2]) & 0xffffffff, (-(usz + fsz)) & 0xffffffff)
    chk(f'{n}: fault address - vector', s(R[base + 3]) & 0xffffffff, (-1 if c40 else 0) & 0xffffffff)
    chk(f'{n}: stacked SR (S, mask)', R[base + 4] & 0xff00, 0x2700)
    if not c40: chk(f'{n}: SSW', R[base + 5], 0x65)
    chk(f'{n}: frame underneath', R[base + 6], under)
    chk(f'{n}: PC underneath - next', s(R[base + 7]), 0)
print('bad', bad)
