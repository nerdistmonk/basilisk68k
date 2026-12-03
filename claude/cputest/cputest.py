import re, struct, sys
pid = int(sys.argv[1]); mode = sys.argv[2] if len(sys.argv) > 2 else 'show'
TAG = b'B68KCPU1'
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
for base, name in ((0, 'CHK.W'), (5, 'TRAPT'), (10, 'TRAPT.W #imm'), (15, 'CHK2.L')):
    pc, fmt, ad, insn, nxt = R[base:base + 5]
    vec = 0x18 if name.startswith('CHK') else 0x1c
    chk(name + ' stacked PC', pc, nxt)
    chk(name + ' frame format', fmt, 0x2000 | vec)
    chk(name + ' frame address', ad, insn)
chk('CMP2 wrap reg=20 CCR&5', R[20] & 5, 0)
chk('CMP2 wrap reg=3 CCR&5', R[21] & 5, 0)
chk('CMP2 wrap reg=7 CCR&5', R[22] & 5, 1)
chk('CMP2 0..50 reg=50 CCR&5', R[23] & 5, 4)
chk('CAS2.L ok mem1', R[24], 0x11); chk('CAS2.L ok mem2', R[25], 0x22); chk('CAS2.L ok Z', R[26] & 4, 4)
chk('CAS2.L fail Dc1', R[27], 1); chk('CAS2.L fail Dc2', R[28], 2)
chk('CAS2.L fail Du1', R[29], 0x11); chk('CAS2.L fail Du2', R[30], 0x22)
chk('CAS2.L fail mem1', R[31], 1); chk('CAS2.L fail Z', R[32] & 4, 0)
chk('CAS2.W ok mem1', R[33], 0xaaaa); chk('CAS2.W ok mem2', R[34], 0xbbbb)
chk('CAS2.W fail Dc1', R[35], 0xffff1234); chk('CAS2.W fail Dc2', R[36], 0xeeee5678)
chk('CAS2.W fail Du1', R[37], 0x11); chk('CAS2.W fail Du2', R[38], 0x22)
chk('CAS.B fail Dc', R[39], 0x12345699); chk('CAS.W fail Dc', R[40], 0x12348001)
chk('BFEXTU Dn{31:2}', R[41], 3); chk('BFINS Dn{31:2}', R[42], 0x80000001)
chk('BFINS 0x100{0:8} NZ', R[43] & 0xc, 4); chk('BFINS 0x100{0:8} Dn', R[44], 0x00ffffff)
chk('BFCHG Dn{31:2}', R[45], 0); chk('BFFFO Dn{31:2}', R[46], 32)
chk('MULU.L 32-bit result NZVC', R[47] & 0xf, 6); chk('MULS.L 32-bit result NZVC', R[48] & 0xf, 0xa)
chk('ROR.L #32 value', R[49], 0x87654321); chk('ROR.L #32 NZVC', R[50] & 0xf, 9)
chk('FRESTORE NULL FPCR', R[51], 0); chk('FRESTORE NULL FP0 is NaN', (R[52] >> 23 & 0xff) == 0xff and (R[52] & 0x7fffff) != 0, True)
if blk[8:12] == b'DON2':
    chk('DIVS.W INT_MIN/-1 Dn', R[60], 0x80000000); chk('DIVS.W INT_MIN/-1 V', R[61] & 2, 2)
    chk('DIVS.L 64/-1 Dq', R[62], 0); chk('DIVS.L 64/-1 Dr', R[63], 0x80000000); chk('DIVS.L 64/-1 V', R[64] & 2, 2)
print('bad', bad)
