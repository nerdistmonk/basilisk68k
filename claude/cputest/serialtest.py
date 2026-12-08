import os, struct, sys, time
# serialtest.py <pid> [status|go|show]   reads the guest results
# env SER_PEER: the other end of the fake cable (socat pty). At DON1, "go" reads
#   what the Mac wrote from it into $OUT/ser-peer.txt, then sends PING back.
# env SER_ECHO=1: the port runs a command that echoes, so the Mac reads back "HELL".
# env SER_NOCLOSE=1: at DON1, "go" tells the app to leave the port open.
TAG = b'B68KSERL'
CFGS = ['9600 8N1', '9600 8O1', '9600 7E2', '14400 8N1', '28800 8N1', '3600 8N1', '7200 8N1', '57600 8N1']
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
            if 'rw' not in line.split()[1] or b - a < 32 << 20: continue
            mem.seek(a); data = mem.read(b - a)
            i = data.find(TAG)
            if i >= 0: return a + i
addr = find()
if addr is None: print('none'); sys.exit(1)
with open(f'/proc/{pid}/mem', 'r+b', 0) as mem:
    mem.seek(addr); blk = mem.read(108)
    st = blk[8:12]
    if mode == 'status': print(st.decode('latin-1')); sys.exit(0)
    if mode in ('go', 'abort'):
        peer = os.environ.get('SER_PEER')
        if mode == 'go' and st == b'DON1' and peer:
            fd = os.open(peer, os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
            got = b''; end = time.time() + 3
            while time.time() < end and not got.endswith(b'\r'):
                try: got += os.read(fd, 64)
                except BlockingIOError: time.sleep(0.05)
            open(os.path.join(os.environ.get('OUT', '/tmp/cputest'), 'ser-peer.txt'), 'wb').write(got)
            os.write(fd, b'PING'); os.close(fd)
        if mode == 'go' and st == b'DON1' and os.environ.get('SER_NOCLOSE'):
            mem.seek(addr + 104); mem.write(b'\0\0\0\1')
        mem.seek(addr + 8); mem.write(b'GO!!'); print('go'); sys.exit(0)
L = lambda o: struct.unpack('>i', blk[o:o + 4])[0]
chk('Open .AIn', L(12), 0); chk('Open .AOut', L(16), 0)
for i, c in enumerate(CFGS):
    chk('SerReset ' + c, L(28 + 4 * i), 0)
chk('SerSetBaud 14400', (L(60), L(64)), (0, 14400))
chk('SerSetBaud 3600', (L(68), L(72)), (0, 3600))
chk('Write', (L(76), L(80)), (0, 11))
if st == b'DON2':
    want = b'HELL' if os.environ.get('SER_ECHO') else b'PING'
    chk('Read', (L(84), L(88), blk[92:96]), (0, 4, want))
    if not os.environ.get('SER_NOCLOSE'):
        chk('Close .AIn', L(96), 0); chk('Close .AOut', L(100), 0)
print('bad', bad)
