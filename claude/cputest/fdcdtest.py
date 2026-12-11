import struct, sys
# fdcdtest.py <pid> [status|go|show]   reads the floppy and CD test app's results (see fdcdtest.s)
TAG = b'B68KFDCD'
bad = 0
def chk(name, got, want):
    global bad
    ok = got == want; bad += not ok
    print(f"{'ok ' if ok else 'BAD'} {name:44s} got {got!r} want {want!r}")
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
    mem.seek(addr); blk = mem.read(76)
    st = blk[8:12]
    if mode == 'status': print(st.decode('latin-1')); sys.exit(0)
    if mode in ('go', 'abort'):
        mem.seek(addr + 8); mem.write(b'GO!!'); print('go'); sys.exit(0)
L = lambda o: struct.unpack('>i', blk[o:o + 4])[0]
paramErr = -50
chk('floppy drive found', L(12) != 0, True)
chk('CD drive found', L(16) != 0, True)
chk('floppy: read the last block', L(24), 0)
chk('floppy: write from half outside RAM', L(28), paramErr)
chk('floppy: read into half outside RAM', L(32), paramErr)
chk('floppy: read into the last 512 bytes of RAM', L(36), 0)
chk('floppy: write from the frame buffer', L(40), 0)
chk('floppy: read into the frame buffer', L(44), 0)
chk('floppy: NewPtrSys 1.44 MB', L(48) != 0, True)
chk('floppy: read the whole disk', L(52), 0)
chk("floppy: 'SC' from RAM", L(56), 0)
chk("floppy: 'SC' from half outside RAM", L(60), paramErr)
chk('CD: read block 0', L(64), 0)
chk('CD: read into the frame buffer', L(68), 0)
chk('CD: read into half outside RAM', L(72), paramErr)
print(f'{bad} bad')
