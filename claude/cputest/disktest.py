import os, struct, subprocess, sys
# disktest.py <pid> [status|go|show]   reads the disk driver test app's results (see disktest.s)
# disktest.py mkimg <path>              makes its test image: a partition map, a 1 MB HFS
#   partition at block 64 (2048 blocks), then a 64-block partition starting with 'NEXT'.
# env DISKIMG=<path>: "show" also checks that the next partition still starts with 'NEXT'.
TAG = b'B68KDSKT'
HFS, NEXT = 64, 64 + 2048
if sys.argv[1] == 'mkimg':
    path = sys.argv[2]; tmp = path + '.hfs'
    with open(tmp, 'wb') as f: f.truncate(2048 * 512)
    subprocess.run(['hformat', '-l', 'DiskTest', tmp], check=True, stdout=subprocess.DEVNULL)
    hfs = open(tmp, 'rb').read(); os.remove(tmp)
    def entry(start, count, name, typ):
        return (b'PM\0\0' + struct.pack('>III', 3, start, count) + name.ljust(32, b'\0')
                + typ.ljust(32, b'\0')).ljust(512, b'\0')
    img = bytearray((NEXT + 64) * 512)
    img[0:4] = b'ER\x02\x00'
    img[512:1024] = entry(1, 63, b'Apple', b'Apple_partition_map')
    img[1024:1536] = entry(HFS, 2048, b'MacOS', b'Apple_HFS')
    img[1536:2048] = entry(NEXT, 64, b'Next', b'Apple_Free')
    img[HFS * 512:NEXT * 512] = hfs
    img[NEXT * 512:NEXT * 512 + 4] = b'NEXT'
    open(path, 'wb').write(img); sys.exit(0)
bad = 0
def chk(name, got, want):
    global bad
    ok = got == want; bad += not ok
    print(f"{'ok ' if ok else 'BAD'} {name:40s} got {got!r} want {want!r}")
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
chk('test drive found', L(12) != 0, True)
chk('read the last block', L(16), 0)
chk('read past the end', L(20), paramErr)
chk('  data read past the end', blk[24:28] != b'NEXT', True)
chk('write past the end', L(28), paramErr)
chk('write half past the end', L(32), paramErr)
chk('write from half outside RAM', L(36), paramErr)
chk('read into half outside RAM', L(40), paramErr)
chk('read into the last 512 bytes of RAM', L(44), 0)
chk('write from the frame buffer', L(48), 0)
chk('read into the frame buffer', L(52), 0)
chk('write from ROM', L(68), 0)
chk('read into ROM', L(72), paramErr)
chk('read past the end, 64-bit position', L(56), paramErr)
if os.environ.get('DISKIMG'):
    with open(os.environ['DISKIMG'], 'rb') as f:
        f.seek(NEXT * 512); chk('next partition untouched', f.read(4), b'NEXT')
print(f'RAM end {L(60):08x} ROMBase {L(64):08x}')
print(f'{bad} bad')
