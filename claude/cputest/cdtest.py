import struct, sys
# cdtest.py <pid> [status|go|show]   reads the CD test app's results (see cdtest.s)
TAG = b'B68KCDTS'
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
    mem.seek(addr); blk = mem.read(180)
    st = blk[8:12]
    if mode == 'status': print(st.decode('latin-1')); sys.exit(0)
    if mode in ('go', 'abort'):
        mem.seek(addr + 8); mem.write(b'GO!!'); print('go'); sys.exit(0)
L = lambda o: struct.unpack('>i', blk[o:o + 4])[0]
W = lambda o: struct.unpack('>h', blk[o:o + 2])[0]
bcd = lambda b: f'{b >> 4}{b & 15}'
msf = lambda o: ':'.join(bcd(b) for b in blk[o:o + 3])
STAT = {0: 'playing', 1: 'paused', 3: 'completed', 4: 'error', 5: 'none'}
def aust(o): return f"{STAT.get(blk[o], blk[o])} mode {blk[o + 1]} ctrl {blk[o + 2]} abs {msf(o + 3)}"
n = L(12)
q = [(W(16 + 4 * i), W(18 + 4 * i)) for i in range(min(n, 8))]
cds = [d for d in q if d[1] not in (-63, -5)]
print(f"status {st.decode('latin-1')}")
print(f"drive queue {n}: " + ' '.join(f'{d}/{r}' for d, r in q))
print(f"cd drives {len(cds)}")
if W(50) == 0:
    print('no .AppleCD drive, no calls made'); sys.exit(0)
print(f"testing drive {W(48)} refnum {W(50)}")
print(f"ReadTOC 1        {L(52):5d}  tracks {bcd(blk[56])}-{bcd(blk[57])}")
print(f"ReadTOC 2        {L(60):5d}  lead-out {msf(64)}")
print(f"AudioPlay trk 2  {L(68):5d}")
print(f"AudioStatus      {L(72):5d}  {aust(76)}")
print(f"ReadTheQSubcode  {L(84):5d}  ctrl {blk[88]} trk {bcd(blk[89])} idx {bcd(blk[90])} rel {msf(91)} abs {msf(94)}")
print(f"AudioPause       {L(100):5d}")
print(f"AudioStatus      {L(104):5d}  {aust(108)}")
print(f"AudioPause off   {L(116):5d}")
print(f"AudioScan        {L(120):5d}")
print(f"AudioPlay trk 3  {L(176):5d}")
print(f"AudioControl     {L(124):5d}")
print(f"ReadAudioVolume  {L(128):5d}  left {blk[132]} right {blk[133]}")
print(f"AudioStop        {L(136):5d}")
print(f"AudioStatus      {L(140):5d}  {aust(144)}")
print(f"AudioPlay blk    {L(152):5d}")
print(f"AudioStatus      {L(156):5d}  {aust(160)}")
print(f"AudioStop        {L(168):5d}")
