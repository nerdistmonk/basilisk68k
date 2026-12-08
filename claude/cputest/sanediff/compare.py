# compare.py <a.dat> <b.dat> [max lines per test]: compares two sanediff.py dumps record by record.
# A difference is "flags" when only SANE's exception flags (environment bits 8-12) differ.
import struct, sys
from collections import defaultdict
TESTS = ('ADD SUB MUL DIV REM CMP CPX CPYSGN NEXT SQRT RTI TTI NEG ABS LOGB CLASS '
         'X2I X2L X2C X2S X2D I2X L2X C2X S2X D2X SCALB B2D D2B '
         'LN LOG2 LN1 LOG21 EXP EXP2 EXP1 EXP21 SIN COS TAN ATAN RAND XPWRI XPWRY COMPOUND ANNUITY').split()
NAMES = open(__file__.rsplit('/', 1)[0] + '/inputs.txt').read().split('\n')
FLAGS = 0x1f00
def load(p):
    d = open(p, 'rb').read(); n, sz = struct.unpack('>II', d[:8])
    return [d[8 + i * sz:8 + (i + 1) * sz] for i in range(n)]
a, b = load(sys.argv[1]), load(sys.argv[2]); lim = int(sys.argv[3]) if len(sys.argv) > 3 else 6
print(f'{len(a)} and {len(b)} records')
kinds = defaultdict(lambda: defaultdict(int)); shown = defaultdict(int)
def env(w): return f'dir {w >> 13 & 3} prec {w >> 5 & 3} flags {w >> 8 & 0x1f:05b}'
for ra, rb in zip(a, b):
    if ra == rb: continue
    t = TESTS[ra[0]]
    if ra[:4] != rb[:4]: print('records out of step at', t); break
    ccra, envA = struct.unpack('>HH', ra[4:8]); ccrb, envB = struct.unpack('>HH', rb[4:8])
    k = 'result' if ra[8:] != rb[8:] else 'ccr' if ccra != ccrb else 'flags' if (envA ^ envB) & ~FLAGS == 0 else 'env'
    kinds[t][k] += 1
    if shown[(t, k)] < lim:
        shown[(t, k)] += 1
        j = NAMES[ra[3]] if t in ('ADD','SUB','MUL','DIV','REM','CMP','CPX','CPYSGN','NEXT','XPWRY','COMPOUND','ANNUITY') else ra[3]
        print(f'  {t:8s} {k:6s} env#{ra[1]:2d} {NAMES[ra[2]]!s:14s} {j!s:14s} | ccr {ccra:04x} {ccrb:04x} | '
              f'{env(envA)} / {env(envB)} | {ra[8:22].hex()} / {rb[8:22].hex()}')
print('summary:')
for t in TESTS:
    if t in kinds: print(f'  {t:8s}', dict(kinds[t]))
if not kinds: print('  identical')
