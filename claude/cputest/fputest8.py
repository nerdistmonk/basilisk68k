import struct, sys
pid = int(sys.argv[1]); mode = sys.argv[2] if len(sys.argv) > 2 else 'show'
TAG = b'B68KFPU8'; N = 60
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
    mem.seek(addr); blk = mem.read(32 + 4 * N)
    if mode == 'status': print(blk[8:12].decode('latin-1')); sys.exit(0)
    if mode == 'go': mem.seek(addr + 8); mem.write(b'GO!!'); print('go'); sys.exit(0)
R = struct.unpack(f'>{N}I', blk[32:32 + 4 * N])
bad = 0
def chk(name, got, want):
    global bad
    ok = got == want; bad += not ok
    print(f"{'ok ' if ok else 'BAD'} {name:38s} got {got:#010x} want {want:#010x}")
def traps(base, name):
    pc, fmt, ad, insn, nxt, d5 = R[base:base + 6]
    chk(name + ' frame format', fmt, 0x201c)
    chk(name + ' stacked PC', pc, nxt)
    chk(name + ' frame address', ad, insn)
def runs_on(base, name):
    chk(name + ' no exception', R[base + 1], 0)
    chk(name + ' operand skipped', R[base + 5], 0)

traps(0, 'FTRAPT'); runs_on(6, 'FTRAPF')
traps(12, 'FTRAPT.W'); runs_on(18, 'FTRAPF.W')
traps(24, 'FTRAPT.L'); runs_on(30, 'FTRAPF.L')
traps(36, 'FTRAPEQ, Z set'); runs_on(42, 'FTRAPEQ.W, Z clear')
chk('undefined condition: line F', R[49], 0x002c)
chk('undefined condition: stacked PC', R[48], R[51])
print('bad', bad)
