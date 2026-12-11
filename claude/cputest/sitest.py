import math, struct, sys
# sitest.py <pid> [status|go|show]   reads the sound input test app's results (see sitest.s)
# env SI_TONE: the frequency the host is fed (Hz), to check the recordings' pitch
import os
TAG = b'B68KSITS'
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
mem = open(f'/proc/{pid}/mem', 'r+b', 0)
mem.seek(addr); blk = mem.read(400)
st = blk[8:12]
if mode == 'status': print(st.decode('latin-1')); sys.exit(0)
if mode in ('go', 'abort'):
    mem.seek(addr + 8); mem.write(b'GO!!'); print('go'); sys.exit(0)
L = lambda o: struct.unpack('>i', blk[o:o + 4])[0]
U = lambda o: struct.unpack('>I', blk[o:o + 4])[0]
W = lambda o: struct.unpack('>h', blk[o:o + 2])[0]
P = lambda o: blk[o + 1:o + 1 + min(blk[o], 31)].decode('mac_roman')
a4 = U(252)
def buf(mac, n):
    mem.seek(addr + (mac - a4)); return mem.read(n)
def analyse(samples, rate):
    if not samples: return 'empty'
    mean = sum(samples) / len(samples)
    c = [s - mean for s in samples]
    peak = max(abs(x) for x in c)
    cross = sum(1 for i in range(1, len(c)) if c[i - 1] < 0 <= c[i])
    return f"{len(samples)} samples, mean {mean:.1f}, peak {peak:.0f}, ~{cross * rate / len(samples):.0f} Hz"
print(f"status {st.decode('latin-1')}")
print(f"Gestalt 'snd ' {L(12)}  response {L(16):#x}")
print(f"devices listed {L(20)}")
for i in range(4):
    print(f"  SPBGetIndexedDevice({i + 1}) {L(40 + 40 * i):5d}  {P(44 + 40 * i)!r}")
print(f"SPBOpenDevice    {L(200):5d}  refnum {L(204):#x}")
print(f"GetDeviceInfo name {L(208):5d} {P(212)!r}  srat {L(256)} {U(260) / 65536:.2f}  ssiz {L(264)} {W(268)}  chan {L(272)} {W(276)}  twos {L(280)} {W(284)}")
rate = U(260) / 65536 if U(260) else 22254.545
print(f"sync 8-bit SPBRecord   {L(296):5d}  count {L(300)}  error {L(304)}  ticks {L(308)}")
if L(296) == 0 and U(288):
    print('   ', analyse(list(buf(U(288), max(L(300), 0))), rate))
print(f"set ssiz 16 {L(312)}  sync 16-bit SPBRecord {L(316):5d}  count {L(320)}  set ssiz 8 {L(324)}")
if L(316) == 0 and U(292):
    d = buf(U(292), max(L(320), 0) & ~1)
    print('   ', analyse([struct.unpack('>h', d[i:i + 2])[0] for i in range(0, len(d), 2)], rate))
print(f"async SPBRecord (1 s)  {L(328):5d}  interrupts {L(332)} bytes {L(336)} last size {L(372)} peak {L(376)}  completion {L(340)}  error {L(344)}  count {L(348)}  ticks {L(352)}")
print(f"async SPBRecord (5 s)  {L(356):5d}  SPBStopRecording {L(360)}  error {L(364)}  count {L(368)}")
print(f"SPBCloseDevice   {L(248):5d}")
