import struct, sys
# cliptest.py <pid> [status|go|show]   reads the guest results
# cliptest.py host <file>              checks the text Linux got from the Mac
TAG = b'B68KCLIP'
# Put on the Linux clipboard before the Mac starts: CRLF becomes CR, and an
# arrow, which Mac Roman lacks, becomes '?'.
HOST_IN = 'Host \u2018single\u2019 na\u00efve \u2013 done\r\nsecond \u2192 end\n'
MAC_WANT = 'Host \u2018single\u2019 na\u00efve \u2013 done\rsecond ? end\r'.encode('mac_roman')
# What the Mac puts (see cliptest.s), as Linux should see it.
HOST_WANT = 'Mac \u201cquoted\u201d caf\u00e9\nline2 \u2022 \u20ac'
bad = 0
def chk(name, got, want):
    global bad
    ok = got == want; bad += not ok
    print(f"{'ok ' if ok else 'BAD'} {name:24s} got {got!r} want {want!r}")
if sys.argv[1] == 'host':
    chk('Linux clipboard', open(sys.argv[2], 'rb').read().decode('utf-8', 'replace'), HOST_WANT)
    print('bad', bad); sys.exit(0)
if sys.argv[1] == 'input':
    sys.stdout.write(HOST_IN); sys.exit(0)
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
    mem.seek(addr); blk = mem.read(32 + 200)
    if mode == 'status': print(blk[8:12].decode('latin-1')); sys.exit(0)
    if mode == 'go': mem.seek(addr + 8); mem.write(b'GO!!'); print('go'); sys.exit(0)
gs, zs, ps = struct.unpack('>iii', blk[12:24])
chk('GetScrap length', gs, len(MAC_WANT))
chk('GetScrap text', blk[32:32 + max(gs, 0)], MAC_WANT)
if blk[8:12] == b'DON2':
    chk('ZeroScrap result', zs, 0); chk('PutScrap result', ps, 0)
print('bad', bad)
