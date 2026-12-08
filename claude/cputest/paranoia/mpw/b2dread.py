# b2dread.py <pid> [status|go]: read b2dtest.s results from guest memory (or its status, or tell it to go).
import struct, sys
pid = int(sys.argv[1]); mode = sys.argv[2] if len(sys.argv) > 2 else 'show'
TAG = b'B68KB2D1'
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
    mem.seek(addr); blk = mem.read(2048)
    if mode == 'status': print(blk[8:12].decode('latin-1')); sys.exit(0)
    if mode == 'go': mem.seek(addr + 8); mem.write(b'GO!!'); print('go'); sys.exit(0)
names = ['E0 0000 0000000000000001', 'UfThold 0001 8000000000000000', 'MAX 7ffe ffffffffffffffff',
         '1.0', '0000 0000000000000002', '0000 8000000000000000', '2^-16319', '2^-15359', '2^16383']
for i, nm in enumerate(names):
    for j, dg in enumerate((18, 5)):
        r = blk[32 + 32 * (2 * i + j):][:32]
        fpsr = struct.unpack('>I', r[:4])[0]
        sgn = r[4]; exp = struct.unpack('>h', r[6:8])[0]; n = r[8]; sig = r[9:9 + n].decode('latin-1')
        print(f'{nm:32s} d{dg:<2d} fpsr {fpsr:08x}  {"-" if sgn else "+"}{sig} e{exp}')
