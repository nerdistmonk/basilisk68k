import struct, sys
# cputest6.py <pid> [status|go|show]: V must survive the JIT's Z-flag fix-up (see cputest6.s)
pid = int(sys.argv[1]); mode = sys.argv[2] if len(sys.argv) > 2 else 'show'
TAG = b'B68KCPU6'
# Keep in step with the cases table in cputest6.s: name, CCR in, D1, D2
CASES = [('addx.b', 0x04, 0x01, 0x7f), ('addx.b', 0x04, 0x80, 0x80), ('addx.b', 0x00, 0x80, 0x80),
         ('addx.b', 0x04, 0x01, 0x01), ('addx.b', 0x14, 0x00, 0x7f), ('addx.w', 0x04, 0x0001, 0x7fff),
         ('addx.l', 0x04, 0x00000001, 0x7fffffff), ('subx.b', 0x04, 0x01, 0x80), ('negx.b', 0x04, 0x00, 0x80),
         ('btst #0', 0x02, 0x00, 0x00), ('btst #0', 0x1b, 0x00, 0x01), ('btst d1', 0x0a, 0x00, 0x00),
         ('bchg d1', 0x02, 0x00, 0x00)]
X, N, Z, V, C = 0x10, 0x08, 0x04, 0x02, 0x01

def model(op, ccr, d1, d2):
    """68k result: (D2, CCR) after op."""
    if op.startswith('b'):
        bit = 0 if op.endswith('#0') else d1 & 31
        ccr = (ccr & ~Z) | (0 if d2 >> bit & 1 else Z)
        return (d2 ^ (1 << bit) if op.startswith('bchg') else d2), ccr
    bits = {'b': 8, 'w': 16, 'l': 32}[op[-1]]; mask = (1 << bits) - 1; msb = 1 << (bits - 1)
    x = 1 if ccr & X else 0
    s, d = (d2, 0) if op.startswith('negx') else (d1, d2)
    s &= mask; d &= mask
    if op.startswith('addx'):
        r = (d + s + x) & mask; c = d + s + x > mask
        v = (s & msb) == (d & msb) and (r & msb) != (s & msb)
    else:
        r = (d - s - x) & mask; c = s + x > d
        v = (s & msb) != (d & msb) and (r & msb) != (d & msb)
    out = (X | C if c else 0) | (N if r & msb else 0) | (V if v else 0) | (ccr & Z if r == 0 else 0)
    return (d2 & ~mask) | r, out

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
    mem.seek(addr); blk = mem.read(32 + 20 * len(CASES))
    if mode == 'status': print(blk[8:12].decode('latin-1')); sys.exit(0)
    if mode == 'go': mem.seek(addr + 8); mem.write(b'GO!!'); print('go'); sys.exit(0)
R = struct.unpack(f'>{5 * len(CASES)}I', blk[32:])
bad = 0
def chk(name, got, want):
    global bad
    bad += got != want
    print(f"{'ok ' if got == want else 'BAD'} {name:44s} got {got:#010x} want {want:#010x}")
for n, (op, ccr, d1, d2) in enumerate(CASES):
    wd2, wccr = model(op, ccr, d1, d2)
    name = f'{op} ccr {ccr:#04x} d1 {d1:#x} d2 {d2:#x}'
    chk(f'{name}: first D2', R[5 * n], wd2)
    chk(f'{name}: first CCR', R[5 * n + 1], wccr)
    chk(f'{name}: last D2', R[5 * n + 2], wd2)
    chk(f'{name}: last CCR', R[5 * n + 3], wccr)
    chk(f'{name}: calls that differ', R[5 * n + 4], 0)
print('bad', bad)
