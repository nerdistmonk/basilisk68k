import struct, sys
from fractions import Fraction as F
pid = int(sys.argv[1]); mode = sys.argv[2] if len(sys.argv) > 2 else 'show'
TAG = b'B68KFPU3'; N = 80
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


NZ, Z, I, N, NAN = 0x0c000000, 0x04000000, 0x02000000, 0x08000000, 0x01000000
CC = 0x0f000000
chk3('FMOVE.X -0 store', 0, (0x80000000, 0, 0)); chk3('FMOVEM.X -0 store', 3, (0x80000000, 0, 0))
chk('FTST -0 cc', R[6] & CC, NZ)
chk('FMOVE.X load -0 -> FMOVE.S', R[7], 0x80000000); chk('FMOVE.X load -0 cc', R[8] & CC, NZ)
chk('FTST +0 cc', R[9] & CC, Z)
chk('FNEG +0 cc', R[10] & CC, NZ)
chk('FPSR write N|Z read back', R[11], NZ)
chk('FMOVE.D -0 w1', R[12], 0x80000000); chk('FMOVE.D -0 w2', R[13], 0)
chk('FMOVE.X +0 w1', R[14], 0)
chk('FMOVE.P load -0 -> .X w1', R[15], 0x80000000)
chk('FMOVEM.X load -0 -> .X w1', R[16], 0x80000000)
chk('denorm * -Inf cc', R[17] & CC, N | I); chk('  then + 1 cc', R[18] & CC, N | I)
chk('+Inf * denorm(dest) cc', R[19] & CC, I); chk('  then + 1 cc', R[20] & CC, I)
chk3('FMOVE.X +Inf store', 21, (0x7fff0000, 0, 0))
chk3('FMOVE.X denorm * -Inf store', 24, (0xffff0000, 0, 0))
chk3('FMOVEM.X (An) +Inf store', 27, (0x7fff0000, 0, 0))
chk3('FMOVEM.X -(An) -Inf store', 30, (0xffff0000, 0, 0))
chk('FMOVE.X qNaN store w1', R[33], 0x7fff0000); chk('FMOVE.X qNaN store w2 fraction', R[34] & 0x7fffffff, 0x40000000)
chk('FMOVE.X qNaN store w3', R[35], 0)
chk('FMOVEM.X (An) -0 w1', R[36], 0x80000000); chk('FMOVEM.X -(An) -0 w1', R[37], 0x80000000)
print('bad', bad)
