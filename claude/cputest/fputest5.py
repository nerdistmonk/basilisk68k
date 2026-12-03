import struct, sys
pid = int(sys.argv[1]); mode = sys.argv[2] if len(sys.argv) > 2 else 'show'
TAG = b'B68KFPU5'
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
# softfloat/), run on the host as an oracle.
I, Z, N, NAN = 0x02000000, 0x04000000, 0x08000000, 0x01000000
OVFL, UNFL, INEX2 = 0x1000, 0x0800, 0x0200
A_OVFL, A_UNFL, A_INEX = 0x40, 0x20, 0x08
INX = INEX2 | A_INEX
EOVF = I | OVFL | A_OVFL | A_INEX            # exact overflow to infinity
EUNF = UNFL | INEX2 | A_UNFL | A_INEX
INF, ZERO = (0x7fff0000, 0, 0), (0, 0, 0)
def q(n, neg=False): return ((0x80 if neg else 0) | (n & 0x7f)) << 16
def d(v, w=0): return (v, w, 0)
DN140 = (0x3f810000, 0x00020000, 0)   # 2^-140 as fs-uae leaves it: single minimum exponent, unnormalized

E = [
    ('FSIN 1 S RN', INX, (0x3ffe0000, 0xd76aa400, 0)),
    ('FSIN 1 S RP', INX, (0x3ffe0000, 0xd76aa500, 0)),
    ('FCOS 1 D RZ', INX, (0x3ffe0000, 0x8a51407d, 0xa8345800)),
    ('FETOX 1 S RP', INX, (0x40000000, 0xadf85500, 0)),
    ('FLOGN 2 S RZ', INX, (0x3ffe0000, 0xb1721700, 0)),
    ('FATAN 1 S RM', INX, (0x3ffe0000, 0xc90fda00, 0)),
    ('FTWOTOX .5 D RZ', INX, (0x3fff0000, 0xb504f333, 0xf9de6000)),
    ('FTENTOX .5 S RZ', INX, (0x40000000, 0xca62c100, 0)),
    ('FLOG2 3 S RP', INX, (0x3fff0000, 0xcae00e00, 0)),
    ('FTAN 1 D RM', INX, (0x3fff0000, 0xc75922e5, 0xf71d2800)),
    ('FSINCOS 1 S RP sin', INX, (0x3ffe0000, 0xd76aa500, 0)),
    ('FSINCOS 1 S RP cos', INX, (0x3ffe0000, 0x8a514100, 0)),
    ('FSINCOS 1 D RZ sin', INX, (0x3ffe0000, 0xd76aa478, 0x48677000)),
    ('FSINCOS 1 D RZ cos', INX, (0x3ffe0000, 0x8a51407d, 0xa8345800)),
    ('FMOD 1/3,2 S RN', INX, (0x3ffd0000, 0xaaaaab00, 0)),
    ('FREM 7/3,2 D RZ', q(1) | INX, (0x3ffd0000, 0xaaaaaaaa, 0xaaaaa800)),
    ('FREM -7/3,2 S RM', N | q(1, True) | INX, (0xbffd0000, 0xaaaaab00, 0)),
    ('FMOD 7/3,2 S RP', q(1) | INX, (0x3ffd0000, 0xaaaaab00, 0)),
    ('FSCALE 1/3 by 2 S RP', INX, (0x3fff0000, 0xaaaaab00, 0)),
    ('FSGLDIV 1/3 RZ', INX, (0x3ffd0000, 0xaaaaaa00, 0)),
    ('FSGLDIV -1/3 RM', N | INX, (0xbffd0000, 0xaaaaab00, 0)),
    ('FSGLDIV -1/3 RP', N | INX, (0xbffd0000, 0xaaaaaa00, 0)),
    ('FSGLMUL (1+2^-20)^2 RP', INX, (0x3fff0000, 0x80001100, 0)),
    ('FSGLMUL (1+2^-20)^2 RZ', INX, (0x3fff0000, 0x80001000, 0)),
    ('FMOVE.S 1/3 RZ', INX, d(0x3eaaaaaa)),
    ('FMOVE.S 1/3 RP', INX, d(0x3eaaaaab)),
    ('FMOVE.S -1/3 RM', INX, d(0xbeaaaaab)),
    ('FMOVE.S -1/3 RZ', INX, d(0xbeaaaaaa)),
    ('FMOVE.D 1/3 RZ', INX, d(0x3fd55555, 0x55555555)),
    ('FMOVE.D 1/3 RP', INX, d(0x3fd55555, 0x55555556)),
    ('FMOVE.D -1/3 RM', INX, d(0xbfd55555, 0x55555556)),
    ('FMOVE.S 2^200 RZ', OVFL | A_OVFL | A_INEX, d(0x7f7fffff)),
    ('FMOVE.S -2^200 RP', OVFL | A_OVFL | A_INEX, d(0xff7fffff)),
    ('FMOVE.S 1/3 to Dn RP', INX, d(0x3eaaaaab)),
    ('FMUL 2^100*2^100 S', EOVF, INF),
    ('FMUL 2^-100*2^-100 S', Z | EUNF, ZERO),
    ('FMUL 2^600*2^600 D', EOVF, INF),
    ('FMOVE (1+2^-20)2^-140 S', EUNF, DN140),
    ('FMUL S denormal, one rounding', EUNF, d(0x00400001)),
    ('FDIV S denormal, one rounding', EUNF, d(0x00400001)),
    ('FADD S denormal, one rounding', EUNF, d(0x00400001)),
    ('FMUL D denormal, one rounding', EUNF, d(0x00080000, 1)),
    ('FDIV D denormal, one rounding', EUNF, d(0x00080000, 1)),
    ('FADD D denormal, one rounding', EUNF, d(0x00080000, 1)),
    ('FSMOVE 1/3', INX, (0x3ffd0000, 0xaaaaab00, 0)),
    ('FSMOVE 1/3 RZ', INX, (0x3ffd0000, 0xaaaaaa00, 0)),
    ('FDMOVE 1/3 RP', INX, (0x3ffd0000, 0xaaaaaaaa, 0xaaaab000)),
    ('FDMOVE -1/3 RM', N | INX, (0xbffd0000, 0xaaaaaaaa, 0xaaaab000)),
    ('FDMOVE 1/3 FPCR S RP', INX, (0x3ffd0000, 0xaaaaaaaa, 0xaaaab000)),
    ('FSADD 1+2^-24,2^-70', INX, (0x3fff0000, 0x80000100, 0)),
    ('FDADD 1+2^-53,2^-70', INX, (0x3fff0000, 0x80000000, 0x00000800)),
    ('FSSUB 1/3-1 RP', N | INX, (0xbffe0000, 0xaaaaaa00, 0)),
    ('FDDIV 1/3 RZ', INX, (0x3ffd0000, 0xaaaaaaaa, 0xaaaaa800)),
    ('FSDIV -1/3 RM', N | INX, (0xbffd0000, 0xaaaaab00, 0)),
    ('FSSQRT 2 RP', INX, (0x3fff0000, 0xb504f400, 0)),
    ('FDSQRT 2 RZ', INX, (0x3fff0000, 0xb504f333, 0xf9de6000)),
    ('FSMUL 1/3*3 RP', INX, (0x3fff0000, 0x80000100, 0)),
    ('FDMUL 1/3*1/3 RM', INX, (0x3ffb0000, 0xe38e38e3, 0x8e38e000)),
    ('FSABS -1/3 RZ', INX, (0x3ffd0000, 0xaaaaaa00, 0)),
    ('FDNEG 1/3 RM', N | INX, (0xbffd0000, 0xaaaaaaaa, 0xaaaab000)),
    ('FSMUL 2^100*2^100', EOVF, INF),
    ('FSMOVE (1+2^-20)2^-140', EUNF, DN140),
]
N040 = 18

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
