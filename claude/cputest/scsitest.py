import os, struct, sys
# scsitest.py <pid> [status|go|show]   reads the SCSI test app's results (see scsitest.s)
# env SCSI_UNKNOWN=1: at DON1, "go" tells the app to call the unknown selectors 7 and 20.
# env SCSI_SCANNER=<id>: the emulated ScanJet is at that ID (prefs "scanner", "scannerid"):
#   at DON1, "go" also has the app ask it for its model over SCSI WRITE and READ.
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
    mem.seek(addr); blk = mem.read(256)
    st = blk[8:12]
    if mode == 'status': print(st.decode('latin-1')); sys.exit(0)
    if mode in ('go', 'abort'):
        if mode == 'go' and st == b'DON1' and os.environ.get('SCSI_UNKNOWN'):
            mem.seek(addr + 80); mem.write(b'\0\0\0\1')
        if mode == 'go' and st == b'DON1' and os.environ.get('SCSI_SCANNER'):
            mem.seek(addr + 100); mem.write(struct.pack('>i', int(os.environ['SCSI_SCANNER']) + 1))
        mem.seek(addr + 8); mem.write(b'GO!!'); print('go'); sys.exit(0)
L = lambda o: struct.unpack('>i', blk[o:o + 4])[0]
W = lambda o: struct.unpack('>h', blk[o:o + 2])[0]
# Error codes: scCommErr 2, scBadParmsErr 4, scPhaseErr 5, scSequenceErr 8
sid = int(os.environ['SCSI_SCANNER']) if os.environ.get('SCSI_SCANNER') else -1
chk('SCSIReset', L(12), 0)
# The scanner answers its select; the bus then stays with it (busy for the later IDs)
# until the INQUIRY below completes
for i in range(7):
    want = (0, 0) if i == sid else (7, 8) if 0 <= sid < i else (0, 2)
    chk(f'ID {i}: SCSIGet, SCSISelect', (W(16 + 4 * i), W(18 + 4 * i)), want)
if sid < 0:
    chk('SCSIStat (bus free)', L(44), 0)
    chk('SCSIMgrBusy', L(48), 0)
    chk('SCSICmd, no target', L(52), 5)
    chk('SCSIRead, no target', L(56), 5)
    chk('SCSIComplete, no target', L(60), 5)
else:
    chk('SCSIStat (target selected)', L(44), 0x6a)
    chk('SCSIMgrBusy', L(48), 1)
    chk('SCSICmd INQUIRY', L(52), 0)
    chk('SCSIRead INQUIRY', L(56), 0)
    chk('SCSIComplete INQUIRY', L(60), 0)
    chk('INQUIRY status', L(64), 0)
    q = blk[200:236]
    chk('INQUIRY type, vendor, model', (q[0], q[8:16], q[16:32].rstrip()), (3, b'HP      ', b'C1750A'))
chk('SCSIComplete message word', L(68), 0)
chk('SCSIMsgIn', L(72), 0)
chk('SCSIMsgOut', L(76), 0)
if st == b'DON2' and L(80):
    chk('selector 7 (unknown)', L(84), 4)
    chk('selector 20 (unknown)', L(88), 4)
    chk('stack balanced', L(92), 1)
if st == b'DON2' and sid >= 0:
    chk('WRITE: Get, Select, Cmd', (L(104), L(108), L(112)), (0, 0, 0))
    chk('WRITE: SCSIWrite, Complete, status', (L(116), L(120), L(124)), (0, 0, 0))
    chk('READ: Get, Select, Cmd', (L(128), L(132), L(136)), (0, 0, 0))
    chk('READ: SCSIRead, Complete, status', (L(140), L(144), L(148)), (0, 0, 0))
    chk('model reply', blk[240:253], b'\x1b*s10d5W1750A')
print('bad', bad)
