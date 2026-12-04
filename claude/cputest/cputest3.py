import re, struct, sys
pid = int(sys.argv[1]); mode = sys.argv[2] if len(sys.argv) > 2 else 'show'
TAG = b'B68KCPU3'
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
s = lambda v: v - (1 << 32) if v & 0x80000000 else v
print('CPU', '68040' if c40 else '68030')
chk('M bit in TRAP handler', R[1], 0x1000)
chk('handler A7 - MSP top', R[2], 0xfffffff8)
chk('A7 after RTE - MSP top', R[3], 0)
chk('ISP kept across M on/off', R[4], 0)
chk('MOVEM.L A0,-(A0) stored - A0', R[5], 0xfffffffc)
chk('MOVEM.W A0,-(A0) stored - A0', R[6], 0xfffffffe)
chk('MOVEM.L A0-A2,-(A0) stored - A0', R[24], 0xfffffffc)
if c40: chk('T1 TRAP: trace PC - next+1', R[8], 0)
else: chk('T1 TRAP: trace PC - handler', R[7], 0)
chk('T0 SUBQ not traced (PC - ANDI)', int(R[9] == 0), 0)
chk('T0 ANDI to SR traced (PC - next)', R[10], 0)
chk('T0 trace count over compiled code', R[25], 6)
chk('T1 trace count over compiled code', R[26], 11)
chk('odd JMP exception', R[11], 0x200c if c40 else 0xb00c)
chk('odd JMP ran on', R[12], 0)
chk('BCHG D0,(d16,PC) exception', R[13], 0x10)
chk('BCHG D0,(d16,PC) PC - insn', R[14], 0)
chk('BTST #0,#imm exception', R[15], 0x10)
for i, n in ((16, 'BKPT #0'), (18, 'CALLM'), (20, 'RTM D0'), (22, 'MOVEC PCR,D0')):
    chk(f'{n} exception', R[i], 0x10)
    chk(f'{n} PC - insn', R[i + 1], 0)
# Odd targets (fs-uae): format, stacked PC - insn (or target), A7 at the fault
# - A7 before the test, fault address - target (the 68040 clears bit 0).
fsz, f3 = (12, 0x200c) if c40 else (92, 0xb00c)
fa = -1 if c40 else 0
for slot, n, pc, sp in ((28, 'JSR (A0)', 0, 0 if c40 else -4),
                        (32, 'RTS', 0, -4 if c40 else 0),
                        (36, 'RTD #8', 0, -4 if c40 else 8),
                        (40, 'RTR', 0 if c40 else 2, -6 if c40 else 0),
                        (44, 'RTE', 0, 0),
                        (48, 'BSR.B', 0, 0 if c40 else -4),
                        (52, 'BNE.B taken', 0, 0),
                        (56, 'BEQ.B not taken', 0, 0),
                        (60, 'DBF ended', 0 if c40 else 3, 0),
                        (66, 'JMP (d8,A0,D0)', 6, 0)):
    if slot == 56 and not c40:
        chk(f'odd {n} exception', R[slot], 0)
        continue
    chk(f'odd {n} exception', R[slot], f3)
    chk(f'odd {n} PC', s(R[slot + 1]), pc)
    chk(f'odd {n} A7 change', s(R[slot + 2]) + fsz, sp)
    chk(f'odd {n} fault address', s(R[slot + 3]), fa)
# The 68040 stacks the SR from before RTR and RTE (fs-uae).
chk('odd RTR stacked SR', R[64], 0x2700 if c40 else 0x271f)
chk('odd RTE stacked SR', R[65], 0x2700 if c40 else 0x271f)
print('bad', bad)
