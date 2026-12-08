import os, struct, sys
# beeptest.py <pid> [status|go|show]   reads the beep test app's results (see beeptest.s)
# env WANT_MACH: the Gestalt machine type expected (11 for modelid 5, 36 for 30).
TAG = b'B68KBEEP'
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
    mem.seek(addr); blk = mem.read(24)
    st = blk[8:12]
    if mode == 'status': print(st.decode('latin-1')); sys.exit(0)
    if mode in ('go', 'abort'):
        mem.seek(addr + 8); mem.write(b'GO!!'); print('go'); sys.exit(0)
L = lambda o: struct.unpack('>i', blk[o:o + 4])[0]
W = lambda o: struct.unpack('>h', blk[o:o + 2])[0]
chk("Gestalt('mach') error", W(12), 0)
if os.environ.get('WANT_MACH'):
    chk("Gestalt('mach')", L(16), int(os.environ['WANT_MACH']))
else:
    print(f"Gestalt('mach') {L(16)}")
chk("Gestalt('sndf') error", W(14), 0)
print(f"Gestalt('sndf') {L(20):#010x}")
print('bad', bad)
