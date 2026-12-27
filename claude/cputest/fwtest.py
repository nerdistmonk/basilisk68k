import glob, os, struct, sys
# fwtest.py <pid> [status|go|show]   reads the guest results
# Run as: EXTRAPREFS="serialb filewriter;filewriterdir <dir>" FW_DIR=<dir> \
#   run.sh <emulator> <label> /tmp/cputest/fwtest.bin claude/cputest/fwtest.py
# env FW_DIR: the FileWriter folder; "show" checks that exactly one page was saved there.
TAG = b'B68KFWRT'
bad = 0
def chk(name, got, want):
    global bad
    ok = got == want; bad += not ok
    print(f"{'ok ' if ok else 'BAD'} {name:24s} got {got!r} want {want!r}")
pid = int(sys.argv[1]); mode = sys.argv[2] if len(sys.argv) > 2 else 'show'
def find():
    with open(f'/proc/{pid}/maps') as m, open(f'/proc/{pid}/mem', 'rb', 0) as mem:
        for line in m:
            a, b = (int(x, 16) for x in line.split()[0].split('-'))
            if 'rw' not in line.split()[1] or not 32 << 20 <= b - a < 1 << 30: continue  # ASan's shadow is huge
            mem.seek(a); data = mem.read(b - a)
            i = data.find(TAG)
            if i >= 0: return a + i
addr = find()
if addr is None: print('none'); sys.exit(1)
with open(f'/proc/{pid}/mem', 'r+b', 0) as mem:
    mem.seek(addr); blk = mem.read(68)
    st = blk[8:12]
    if mode == 'status': print(st.decode('latin-1')); sys.exit(0)
    if mode in ('go', 'abort'):
        mem.seek(addr + 8); mem.write(b'GO!!'); print('go'); sys.exit(0)
L = lambda o: struct.unpack('>i', blk[o:o + 4])[0]
chk('Open .BIn', L(12), 0); chk('Open .BOut', L(16), 0)
chk('Write ESC ?', (L(28), L(32)), (0, 2))
chk('Read reply', (L(36), L(40), blk[44:50]), (0, 6, b'IW10C\r'))
chk('Write page', L(52), 0)
chk('Close .BIn', L(60), 0); chk('Close .BOut', L(64), 0)
d = os.environ.get('FW_DIR')
if d:
    pages = sorted(glob.glob(os.path.join(d, 'FileWriter-*.png')))
    chk('Pages saved', len(pages), 1)
    for p in pages: print('page', p)
print('bad', bad)
