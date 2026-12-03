import struct, sys
pid = int(sys.argv[1]); mode = sys.argv[2] if len(sys.argv) > 2 else 'show'
TAG = b'B68KFPU4'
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

# Expected values follow the MC68881/68882/68040 manuals; where they leave a
# detail open, they follow the WinUAE/fs-uae SoftFloat FPU (fpp_softfloat.cpp).
I, Z, N, NAN = 0x02000000, 0x04000000, 0x08000000, 0x01000000
BSUN, SNAN, OPERR, OVFL, UNFL, DZ, INEX2 = 0x8000, 0x4000, 0x2000, 0x1000, 0x0800, 0x0400, 0x0200
A_IOP, A_OVFL, A_UNFL, A_DZ, A_INEX = 0x80, 0x40, 0x20, 0x10, 0x08
INX = INEX2 | A_INEX
OPE = OPERR | A_IOP
DNAN = (0x7fff0000, 0xffffffff, 0xffffffff)      # 68k default NaN
INF, NINF = (0x7fff0000, 0, 0), (0xffff0000, 0, 0)
ZERO, NZERO = (0, 0, 0), (0x80000000, 0, 0)
ONE, MONE = (0x3fff0000, 0x80000000, 0), (0xbfff0000, 0x80000000, 0)
def q(n, neg=False): return ((0x80 if neg else 0) | (n & 0x7f)) << 16
def d(v): return (v, 0, 0)
X = None  # not checked

E = [
    ('1/0', I | DZ | A_DZ, INF),
    ('-1/0', N | I | DZ | A_DZ, NINF),
    ('0/0', NAN | OPE, DNAN),
    ('sqrt(-1)', NAN | OPE, DNAN),
    ('+inf + -inf', NAN | OPE, DNAN),
    ('0 * inf', NAN | OPE, DNAN),
    ('1/3', INX, (0x3ffd0000, 0xaaaaaaaa, 0xaaaaaaab)),
    ('2^16383*2 overflow', I | OVFL | A_OVFL | A_INEX, INF),
    ('tiny*2^-10 underflow', UNFL | INEX2 | A_UNFL | A_INEX, (0, 0x00400000, 0)),  # 68k denormal: exponent 0 is 2^-16383
    ('1/0 then 1+1: status cleared', A_DZ, (0x40000000, 0x80000000, 0)),
    ('FMOVE.X SNaN load', NAN | SNAN | A_IOP, (0x7fff0000, 0xe0000000, 0)),
    ('NaN1 + NaN2 -> dest', NAN, (0x7fff0000, 0xc0000000, 0x11111111)),
    ('1 + NaN2 -> src', NAN, (0x7fff0000, 0xc0000000, 0x22222222)),
    ('SNaN3 + NaN2 -> dest quiet', NAN | SNAN | A_IOP, (0x7fff0000, 0xc0000000, 0x33333333)),
    ('NaN1 * NaN2 -> dest', NAN, (0x7fff0000, 0xc0000000, 0x11111111)),
    ('FMOVE FPn SNaN3 -> quiet', NAN | SNAN | A_IOP, (0x7fff0000, 0xc0000000, 0x33333333)),
    ('FNEG NaN1 -> unchanged', NAN, (0x7fff0000, 0xc0000000, 0x11111111)),
    ('sin(+inf)', NAN | OPE, DNAN),
    ('e^-inf', Z, ZERO),
    ('2^+inf', I, INF),
    ('FMOVE.L 2.5 RN', INX, d(2)),
    ('FMOVE.L 3.5 RN', INX, d(4)),
    ('FMOVE.L -2.5 RN', INX, d(0xfffffffe)),
    ('FMOVE.L -2.5 RZ', INX, d(0xfffffffe)),
    ('FMOVE.L 2.5 RM', INX, d(2)),
    ('FMOVE.L 2.5 RP', INX, d(3)),
    ('FMOVE.L -2.5 RM', INX, d(0xfffffffd)),
    ('FMOVE.L 3e9', OPE, d(0x7fffffff)),
    ('FMOVE.L -3e9', OPE, d(0x80000000)),
    ('FMOVE.W 40000', OPE, d(0x7fff)),
    ('FMOVE.B 200', OPE, d(0x7f)),
    ('FMOVE.B -200', OPE, d(0x80)),
    ('FMOVE.L +inf', OPE, d(0x7fffffff)),
    ('FMOVE.L qNaN', OPE, d(0xc1234567)),
    ('FINT -0.4 RN', N | Z | INX, NZERO),
    ('FINT 2.5 RN', INX, (0x40000000, 0x80000000, 0)),
    ('FINT 2.5 RP', INX, (0x40000000, 0xc0000000, 0)),
    ('FINTRZ -2.5', N | INX, (0xc0000000, 0x80000000, 0)),
    ('1+2^-60 extended', 0, (0x3fff0000, 0x80000000, 8)),
    ('1+2^-30 single', INX, ONE),
    ('1+2^-60 double', INX, ONE),
    ('1/3 RZ', INX, (0x3ffd0000, 0xaaaaaaaa, 0xaaaaaaaa)),
    ('-1/3 RP', N | INX, (0xbffd0000, 0xaaaaaaaa, 0xaaaaaaaa)),
    ('-1/3 RM', N | INX, (0xbffd0000, 0xaaaaaaaa, 0xaaaaaaab)),
    ('1-1 RM = -0', N | Z, NZERO),
    ('FSGLMUL 2^100*2^100', 0, (0x40c70000, 0x80000000, 0)),
    ('FSGLMUL (1+2^-20)^2', INX, (0x3fff0000, 0x80001000, 0)),
    ('FSGLDIV 1/3', INX, (0x3ffd0000, 0xaaaaab00, 0)),
    ('FMOVECR pi', INX, (0x40000000, 0xc90fdaa2, 0x2168c235)),
    ('FMOVECR pi RZ', INX, (0x40000000, 0xc90fdaa2, 0x2168c234)),
    ('FMOVECR e RP', INX, (0x40000000, 0xadf85458, 0xa2bb4a9b)),
    ('FMOVECR 1e16', 0, (0x40340000, 0x8e1bc9bf, 0x04000000)),
    ('FMOVECR ln2', INX, (0x3ffe0000, 0xb17217f7, 0xd1cf79ac)),
    ('FMOVECR 0.0', Z, ZERO),
    ('FMOVECR pi single', INX, (0x40000000, 0xc90fdb00, 0)),
    ('FGETEXP 12', 0, (0x40000000, 0xc0000000, 0)),
    ('FGETMAN 12', 0, (0x3fff0000, 0xc0000000, 0)),
    ('FGETMAN -0', N | Z, NZERO),
    ('FGETEXP -0', N | Z, NZERO),
    ('FGETEXP +inf', NAN | OPE, DNAN),
    ('FGETMAN +inf', NAN | OPE, DNAN),
    ('FSCALE 2^16000 by 1000', I | OVFL | A_OVFL | A_INEX, INF),
    ('FSCALE 1 by -16500', Z | UNFL | INEX2 | A_UNFL | A_INEX, ZERO),
    ('FSCALE 1.5 by 3', 0, (0x40020000, 0xc0000000, 0)),
    ('FMOD 7,2', q(3), ONE),
    ('FREM 7,2', N | q(4), MONE),
    ('FMOD -7,2', N | q(3, True), MONE),
    ('FREM 5,2', q(2), ONE),
    ('FREM 3,2', N | q(2), MONE),
    ('FMOD 6,2', Z | q(3), ZERO),
    ('FMOD 2^80,3', q((2**80 - 1) // 3), ONE),
    ('FREM 2^80,3', q((2**80 - 1) // 3), ONE),
    ('FCMP +inf,+inf', Z, INF),
    ('FCMP -inf,-inf', N | Z, NINF),
    ('FCMP.S -inf (memory),-inf', N | Z, NINF),
    ('FCMP FP0,FP0 of +inf', Z, INF),
    ('FCMP 1,2 keeps quot+accrued', N | 0x00550000 | 0xf8, X),
    ('FTST 0 keeps quot+accrued', Z | 0x00550000 | 0xf8, X),
    ('NaN: FBGT', NAN | BSUN | A_IOP, d(0)),
    ('NaN: FBOGT', NAN, d(0)),
    ('NaN: FBEQ', NAN, d(0)),
    ('NaN: FBNE', NAN, d(1)),
    ('NaN: FBSEQ', NAN | BSUN | A_IOP, d(0)),
    ('NaN: FBNGT', NAN | BSUN | A_IOP, d(1)),
    ('NaN: FBUN', NAN, d(1)),
    ('NaN: FSGT', NAN | BSUN | A_IOP, d(0x12345600)),
    ('FPSR=N: FBLT', N, d(1)),
    ('FPSR=Z: FBEQ', Z, d(1)),
    ('FMOVE.S 1/3', INX, d(0x3eaaaaab)),
    ('FMOVE.S 2^200: exact overflow', OVFL | A_OVFL | A_INEX, d(0x7f800000)),
    ('FMOVE.D 2^-1050: exact tiny', UNFL, (0, 0x01000000, 0)),
    ('FMOVE.S SNaN', SNAN | A_IOP, d(0x7fe00000)),
    ('FMOD 1,0', NAN | OPE, DNAN),
    ('FLOGN 0', N | I | DZ | A_DZ, NINF),
    ('FCMP 1,2^-70: no INEX', 0, ONE),
    ('FMOVE.X exact denormal', UNFL, (0, 0x00400000, 0)),
    ('FMUL overflow, bits lost', I | OVFL | INEX2 | A_OVFL | A_INEX, INF),
]

n = struct.unpack('>I', blk[28:32])[0]
bad = 0
if n != len(E):
    print(f'BAD record count {n} want {len(E)}'); bad += 1
for k, (name, fpsr, res) in enumerate(E):
    r = struct.unpack('>4I', blk[32 + 16 * k:48 + 16 * k])
    got = f'{r[0]:08x}' + ('' if res is X else ' ' + ' '.join(f'{v:08x}' for v in r[1:]))
    want = f'{fpsr:08x}' + ('' if res is X else ' ' + ' '.join(f'{v:08x}' for v in res))
    ok = got == want; bad += not ok
    print(f"{'ok ' if ok else 'BAD'} {k:2d} {name:30s} got {got}" + ('' if ok else f'\n{"":37s}want {want}'))
print('bad', bad)
