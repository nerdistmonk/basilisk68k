import struct, sys
# paranoia.py <pid> [status|go|abort|show]   reads Paranoia's report from emulator memory (see main.c);
# abort asks the SANE build to stop (see sane/sanert.c)
TAG = b'B68KPARA'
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
    mem.seek(addr); hdr = mem.read(32)
    if mode == 'status': print(hdr[8:12].decode('latin-1')); sys.exit(0)
    if mode == 'go': mem.seek(addr + 8); mem.write(b'GO!!'); print('go'); sys.exit(0)
    if mode == 'abort': mem.seek(addr + 8); mem.write(b'ABRT'); print('abort'); sys.exit(0)
    length, = struct.unpack('>i', hdr[12:16])
    mem.seek(addr + 32); text = mem.read(length).decode('mac_roman')
print(text.replace('\r', '\n'))
print('Paranoia: failures %d, serious defects %d, defects %d, flaws %d' % struct.unpack('>4i', hdr[16:32]))
