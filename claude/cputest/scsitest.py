import os, struct, sys
# scsitest.py <pid> [status|go|show]   reads the SCSI test app's results (see scsitest.s)
# env SCSI_UNKNOWN=1: at DON1, "go" tells the app to call the unknown selectors 7 and 20.
TAG = b'B68KSCSI'
bad = 0
def chk(name, got, want):
    global bad
    ok = got == want; bad += not ok
    print(f"{'ok ' if ok else 'BAD'} {name:28s} got {got!r} want {want!r}")
pid = int(sys.argv[1]); mode = sys.argv[2] if len(sys.argv) > 2 else 'show'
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
    mem.seek(addr); blk = mem.read(96)
    st = blk[8:12]
    if mode == 'status': print(st.decode('latin-1')); sys.exit(0)
    if mode in ('go', 'abort'):
        if mode == 'go' and st == b'DON1' and os.environ.get('SCSI_UNKNOWN'):
            mem.seek(addr + 80); mem.write(b'\0\0\0\1')
        mem.seek(addr + 8); mem.write(b'GO!!'); print('go'); sys.exit(0)
L = lambda o: struct.unpack('>i', blk[o:o + 4])[0]
W = lambda o: struct.unpack('>h', blk[o:o + 2])[0]
# Error codes: scCommErr 2, scBadParmsErr 4, scPhaseErr 5, scSequenceErr 8
chk('SCSIReset', L(12), 0)
for i in range(7):
    chk(f'ID {i}: SCSIGet, SCSISelect', (W(16 + 4 * i), W(18 + 4 * i)), (0, 2))
chk('SCSIStat (bus free)', L(44), 0)
chk('SCSIMgrBusy', L(48), 0)
chk('SCSICmd, no target', L(52), 5)
chk('SCSIRead, no target', L(56), 5)
chk('SCSIComplete, no target', L(60), 5)
chk('SCSIComplete message word', L(68), 0)
chk('SCSIMsgIn', L(72), 0)
chk('SCSIMsgOut', L(76), 0)
if st == b'DON2' and L(80):
    chk('selector 7 (unknown)', L(84), 4)
    chk('selector 20 (unknown)', L(88), 4)
    chk('stack balanced', L(92), 1)
print('bad', bad)
