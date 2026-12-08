import os, struct, sys
# sanediff.py <pid> [status|go|show]   reads the SANE differential test (see sanediff.c).
# show (the default) writes the records to $SANEDIFF_OUT (default /tmp/cputest/sanediff.dat)
# and prints the count; compare two such files with compare.py.
TAG = b'B68KSDIF'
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
    st = hdr[8:12]
    if mode == 'status': print(st.decode('latin-1')); sys.exit(0)
    if mode in ('go', 'abort'):
        mem.seek(addr + 8); mem.write(b'GO!!'); print('go'); sys.exit(0)
    count, recsz = struct.unpack('>II', hdr[12:20])
    mem.seek(addr + 32); data = mem.read(count * recsz)
out = os.environ.get('SANEDIFF_OUT', '/tmp/cputest/sanediff.dat')
open(out, 'wb').write(struct.pack('>II', count, recsz) + data)
print(f'status {st.decode("latin-1")} records {count} written to {out}')
print('bad 0' if st == b'DON1' and count > 0 else 'bad 1')
