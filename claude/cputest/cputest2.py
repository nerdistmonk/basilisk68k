import re, struct, sys
pid = int(sys.argv[1]); mode = sys.argv[2] if len(sys.argv) > 2 else 'show'
TAG = b'B68KCPU2'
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
    mem.seek(addr); blk = mem.read(32 + 4 * 70)
    if mode == 'status': print(blk[8:12].decode('latin-1')); sys.exit(0)
    if mode == 'go': mem.seek(addr + 8); mem.write(b'GO!!'); print('go'); sys.exit(0)
R = struct.unpack('>70I', blk[32:32 + 280])
bad = 0
def chk(name, got, want):
    global bad
    bad += got != want
    print(f"{'ok ' if got == want else 'BAD'} {name:34s} got {got:#010x} want {want:#010x}")
# Expected values are what fs-uae does (non-MMU mode).
c40 = R[0] == 0
print('CPU', '68040' if c40 else '68030')
chk('PMOVE TC,(A1) exception', R[1], 0x2c if c40 else 0)
if c40: chk('CACR write/read back', R[3], R[2])
else: chk('CACR ED bit read back', R[3] & 0x100, 0x100)
chk('CAAR write exception', R[4], 0x10 if c40 else 0)
chk('CAAR read back', R[5], 0 if c40 else 0x12345678)
chk('CAAR read exception', R[6], 0x10 if c40 else 0)
chk('PTESTR (A1) exception', R[7], 0 if c40 else 0x10)
if c40: chk('MMUSR page after PTESTR', R[8] & 0xfffff000, R[9] & 0xfffff000)
chk('PFLUSHA user mode exception', R[10], 0x20 if c40 else 0x2c)
chk('PFLUSHA user mode ran', R[11], 0)
for i, f in enumerate((3, 4, 7, 9)):
    ok = (f != 9) if c40 else (f == 9)
    chk(f'RTE format {f} exception', R[12 + i], 0 if ok else 0x38)
chk('F520 exception', R[16], 0x2c)
chk('F520 stacked PC - insn', R[17], 0)
chk('PMOVE user mode exception', R[18], 0x2c if c40 else 0x20)
chk('PMOVE TT0 read back', R[19], 0 if c40 else 0x00ff8107)
print('bad', bad)
