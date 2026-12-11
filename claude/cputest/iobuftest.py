import struct, sys
# iobuftest.py <pid> [status|go|show]   reads the I/O buffer test app's results (see iobuftest.s)
TAG = b'B68KIOBF'
bad = 0
def chk(name, got, want):
    global bad
    ok = got == want; bad += not ok
    print(f"{'ok ' if ok else 'BAD'} {name:48s} got {got!r} want {want!r}")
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
    mem.seek(addr); blk = mem.read(136)
    st = blk[8:12]
    if mode == 'status': print(st.decode('latin-1')); sys.exit(0)
    if mode in ('go', 'abort'):
        mem.seek(addr + 8); mem.write(b'GO!!'); print('go'); sys.exit(0)
L = lambda o: struct.unpack('>i', blk[o:o + 4])[0]
paramErr = -50
chk('shared folder: open Unix:iobuf.dat', L(16), 0)
chk('shared folder: read 512', L(24), 0)
chk('shared folder: write from half outside RAM', L(28), paramErr)
chk('shared folder: read into half outside RAM', L(32), paramErr)
chk('shared folder: write from the last 512 of RAM', L(36), 0)
chk('shared folder: read into the last 512 of RAM', L(40), 0)
chk('shared folder: write from the frame buffer', L(44), 0)
chk('shared folder: read into the frame buffer', L(48), 0)
chk('shared folder: write from ROM', L(120), 0)
chk('shared folder: read into ROM', L(124), paramErr)
chk('shared folder: close', L(52), 0)
chk('Modem port: open .AIn', L(56), 0)
chk('Modem port: open .AOut', L(60), 0)
chk('Modem port: SerStatus', L(64), 0)
chk('Modem port: cumErrs, rdPend, wrPend after open', (blk[68], blk[70], blk[71]), (0, 0, 0))
chk('Modem port: KillIO (1 = skipped)', L(72), 0)
chk('Modem port: write from half outside RAM', L(76), paramErr)
chk('Modem port: read into half outside RAM', L(80), paramErr)
chk('Modem port: write from the last 512 of RAM', L(84), 0)
chk('Modem port: read into the last 512 of RAM', L(88), 0)
chk('Modem port: write from ROM', L(128), 0)
chk('Modem port: read its echo', L(132), 0)
chk('Modem port: close .AIn', L(92), 0)
chk('Modem port: close .AOut', L(96), 0)
chk('sound input: SPBOpenDevice', L(100), 0)
chk('sound input: record into half outside RAM', L(108), paramErr)
chk('sound input: record into RAM', L(112), 0)
chk('sound input: SPBCloseDevice', L(116), 0)
print(f'{bad} bad')
