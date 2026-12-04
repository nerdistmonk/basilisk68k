import struct, sys
from fractions import Fraction as F
pid = int(sys.argv[1]); mode = sys.argv[2] if len(sys.argv) > 2 else 'show'
TAG = b'B68KFPU2'; N = 80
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
def chk3(name, s, want):
    for i in range(3): chk(f'{name} w{i+1}', R[s + i], want[i])

def rne(q):                      # round a positive Fraction to nearest integer, ties to even
    n, r = divmod(q.numerator, q.denominator)
    if 2 * r > q.denominator or (2 * r == q.denominator and n & 1): n += 1
    return n
def packed(x, k):                # Motorola bindec rules (FPSP bindec.S A6, A13, A15)
    w1 = 0x80000000 if x < 0 else 0; a = abs(x); operr = False
    e = 0
    while F(10) ** (e + 1) <= a: e += 1
    while F(10) ** e > a: e -= 1
    if k > 0:
        L = min(k, 17); operr = k > 17
    else:
        L = max(1, min(e + 1 - k, 17))
    d = rne(a / F(10) ** (e - L + 1))
    if d == 10 ** L: d //= 10; e += 1
    s = str(d)
    w1 |= int(s[0]); frac = s[1:].ljust(16, '0')
    w2 = int(frac[:8], 16); w3 = int(frac[8:], 16)
    if e < 0: w1 |= 0x40000000; e = -e
    if e > 999: w1 |= (e // 1000) << 12; operr = True; e %= 1000
    w1 |= int(f'{e:03d}', 16) << 16
    return (w1, w2, w3), operr
def ext(x):                      # nearest 68881 extended (normal range)
    s = 0x80000000 if x < 0 else 0; a = abs(x)
    e = 0
    while F(2) ** (e + 1) <= a: e += 1
    while F(2) ** e > a: e -= 1
    m = rne(a / F(2) ** (e - 63))
    if m == 1 << 64: m >>= 1; e += 1
    return (s | (e + 16383) << 16, m >> 32, m & 0xffffffff)

pc, fmt, ad, insn, nxt = R[0:5]
chk('TRAPV stacked PC', pc, nxt); chk('TRAPV frame format', fmt, 0x201c); chk('TRAPV frame address', ad, insn)
def roxr(v, n, bits, x):
    for _ in range(n): v, x = (v >> 1) | (x << (bits - 1)), v & 1
    return v, x
def roxl(v, n, bits, x):
    for _ in range(n): v, x = ((v << 1) | x) & ((1 << bits) - 1), v >> (bits - 1)
    return v, x
def ccr(v, x, bits): return (x << 4) | ((v >> (bits - 1)) << 3) | ((v == 0) << 2) | x
v, x = roxr(0x87654321, 32, 32, 1); chk('ROXR.L #32 value', R[5], v); chk('ROXR.L #32 CCR', R[6], ccr(v, x, 32))
v, x = roxl(0x87654321, 32, 32, 1); chk('ROXL.L #32 value', R[7], v); chk('ROXL.L #32 CCR', R[8], ccr(v, x, 32))
v, x = roxr(0x8765, 16, 16, 1); chk('ROXR.W #16 value', R[9], 0x12340000 | v); chk('ROXR.W #16 CCR', R[10], ccr(v, x, 16))
chk('0/0 FPSR NaN bit', R[11] & 0x01000000, 0x01000000)
chk('FMOVEM NaN (lsw 0) FPSR NaN bit', R[12] & 0x01000000, 0x01000000)
chk('FMOVEM -0 load: 1/x FPSR N,I', R[13] & 0x0f000000, 0x0a000000)
chk('FMOVEM +0 junk FPSR Z', R[14] & 0x0f000000, 0x04000000)
chk3('FMOVE.X -0 out', 15, (0x80000000, 0, 0)); chk3('FMOVEM.X -0 out', 18, (0x80000000, 0, 0))
chk3('P 123456 k17', 21, packed(F(123456), 17)[0])
chk3('P 123456 k3', 24, packed(F(123456), 3)[0])
chk3('P 0.125 k-2', 27, packed(F(1, 8), -2)[0])
# k <= 0 and ILOG < k: bindec.S A7 sets ILOG = k, so 0.125 with no decimal places is 0E0 (fs-uae, FPSP)
chk3('P 0.125 k0', 30, (0, 0, 0))
chk3('P 123456 k{d1=5}', 33, packed(F(123456), 5)[0]); chk('P k{Dn} no trap', R[36], 0)
w, op = packed(F(2) ** 4000, 17); chk3('P 2^4000 k17', 37, w); chk('P 2^4000 OPERR+IOP', R[40] & 0x2080, 0x2080)
chk3('P +Inf', 41, (0x7fff0000, 0, 0)); chk3('P NaN', 44, (0x7fff0000, 0xc0000000, 0x12345678))
chk3('P -0', 47, (0x80000000, 0, 0))
chk3('P -2^-10 k17', 50, packed(-F(1, 1024), 17)[0])
chk3('P 123456 k20', 53, packed(F(123456), 20)[0]); chk('P k20 OPERR+IOP', R[56] & 0x2080, 0x2080)
chk3('P 999.75 k3', 57, packed(F(3999, 4), 3)[0])
chk3('P 2^60 k17', 60, packed(F(2) ** 60, 17)[0])
chk3('P in 1.2345678901234567', 63, ext(F(12345678901234567, 10 ** 16)))
chk('P in +Inf FPSR', R[66] & 0x0f000000, 0x02000000)
chk('P in -Inf FPSR', R[67] & 0x0f000000, 0x0a000000)
chk('P in NaN FPSR NaN bit', R[68] & 0x01000000, 0x01000000)
chk('P in -0: 1/x FPSR N,I', R[69] & 0x0f000000, 0x0a000000)
# fs-uae's rounded powers of ten give 1 ulp below the exact ...c5
chk3('P in 1.5E-123', 70, (0x3e660000, 0xfdd8722a, 0x2b690bc4))
chk('P in 1E5 EXP3 ignored', R[73], 100000)
# one digit: fs-uae gives 1E0 and 1E6 (its ILOG estimate rounds to nearest)
chk3('P 0.6 k1', 74, packed(F(0x3f19999a & 0x7fffff | 0x800000, 1 << 24), 1)[0])
chk3('P 6E5 k1', 77, packed(F(600000), 1)[0])
print('bad', bad)
