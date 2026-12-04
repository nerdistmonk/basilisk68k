import struct, sys
pid = int(sys.argv[1]); mode = sys.argv[2] if len(sys.argv) > 2 else 'show'
TAG = b'B68KFPU6'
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

# Expected values come from the fs-uae SoftFloat FPU (fpp_softfloat.cpp and
# softfloat/), run on the host as an oracle. fs-uae sets N from the sign of
# every result, NaNs included, and keeps the FPSR as written.
# An exact tiny FSxxx/FDxxx result is compared by its FPSR alone: fs-uae keeps
# it in an unnormalized storage form (see DN140 in fputest5.py).
N, NAN = 0x08000000, 0x01000000
SNAN, A_IOP = 0x4000, 0x80
UNFL, INEX2, INEX1, A_INEX = 0x0800, 0x0200, 0x0100, 0x08
P01 = (0x3ffb0000, 0xcccccccc, 0xcccccccd)
MQN, QN = (0xffff0000, 0xc0000000, 0), (0x7fff0000, 0xc0000000, 0)
Z3 = (0, 0, 0)

E = [
    ('FMOVE -QNaN', N | NAN, MQN),
    ('FMOVE +QNaN', NAN, QN),
    ('FMOVE -SNaN', N | NAN | SNAN | A_IOP, MQN[:1] + (0xe0000000, 0)),
    ('FADD -QNaN to 1', N | NAN, MQN),
    ('FNEG +QNaN', NAN, QN),
    ('FNEG -QNaN', N | NAN, MQN),
    ('FABS -QNaN', N | NAN, MQN),
    ('FSIN -QNaN', N | NAN, MQN),
    ('FSQRT -QNaN', N | NAN, MQN),
    ('FTST -QNaN', N | NAN, MQN),
    ('FPSR write N NaN', 0x09000000, Z3),
    ('FPSR write NaN', 0x01000000, Z3),
    ('FPSR write I', 0x02000000, Z3),
    ('FPSR write N I', 0x0a000000, Z3),
    ('FPSR write N Z', 0x0c000000, Z3),
    ('FPSR write Z', 0x04000000, Z3),
    ('FPSR write N', 0x08000000, Z3),
    ('FPSR write 0', 0, Z3),
    ('FPSR write all but cc', 0x09fffff8, Z3),
    ('FMOVE.X -SNaN to memory', SNAN | A_IOP, (0xffff0000, 0xe0000000, 0)),
    ('FMOVE.X SNaN low bit to mem', SNAN | A_IOP, (0x7fff0000, 0xc0000000, 1)),
    ('FMOVE.P -SNaN to memory', SNAN | A_IOP, (0xffff0000, 0xe0000000, 0)),
    ('FMOVE.P 0.1', INEX1 | A_INEX, P01),
    ('FMOVE.P 1.5', 0, (0x3fff0000, 0xc0000000, 0)),
    ('FADD.P 0.1 to 1', INEX1 | INEX2 | A_INEX, (0x3fff0000, 0x8ccccccc, 0xcccccccd)),
    ('FMOVE.P 0.1 RZ', INEX1 | A_INEX, P01[:2] + (0xcccccccc,)),
    ('FSMUL 2^-70*2^-70 exact tiny', UNFL, Z3),
    ('FDDIV 2^-1000/2^60 exact tiny', UNFL, Z3),
    ('FSMOVE 2^-140 exact tiny', UNFL, Z3),
]
N040 = 3

n = struct.unpack('>I', blk[28:32])[0]
bad = 0
if n != len(E):
    print(f'BAD record count {n} want {len(E)}'); bad += 1
for k, (name, fpsr, res) in enumerate(E):
    r = struct.unpack('>4I', blk[32 + 16 * k:48 + 16 * k])
    if k >= len(E) - N040 and r[0] == 0x534b4950:
        print(f'--  {k:2d} {name:30s} skipped (not a 68040)'); continue
    got = f'{r[0]:08x} ' + ' '.join(f'{v:08x}' for v in r[1:])
    want = f'{fpsr:08x} ' + ' '.join(f'{v:08x}' for v in res)
    ok = got == want; bad += not ok
    print(f"{'ok ' if ok else 'BAD'} {k:2d} {name:30s} got {got}" + ('' if ok else f'\n{"":37s}want {want}'))
print('bad', bad)
