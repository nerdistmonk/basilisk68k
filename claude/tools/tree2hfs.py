#!/usr/bin/env python3
# tree2hfs.py <unar output dir> <hfs image> <size MB> <volume name>
# Copies a tree extracted by unar (data files + AppleDouble ".rsrc" files)
# onto a new HFS image via MacBinary II and hcopy -m.
import os, struct, subprocess, sys, tempfile

src, img, size_mb, vol = sys.argv[1], sys.argv[2], int(sys.argv[3]), sys.argv[4]

def crc16(data):
    crc = 0
    for b in data:
        crc ^= b << 8
        for _ in range(8):
            crc = ((crc << 1) ^ 0x1021) if crc & 0x8000 else crc << 1
            crc &= 0xffff
    return crc

def appledouble(path):
    d = open(path, 'rb').read()
    n = struct.unpack('>H', d[24:26])[0]
    ent = {}
    for i in range(n):
        eid, off, ln = struct.unpack('>III', d[26 + 12 * i:38 + 12 * i])
        ent[eid] = d[off:off + ln]
    return ent.get(9, b'\0' * 32), ent.get(2, b'')

def macbinary(name, finf, data, rsrc):
    h = bytearray(128)
    nm = name.encode('mac_roman')[:63]
    h[1] = len(nm); h[2:2 + len(nm)] = nm
    h[65:73] = finf[0:8]           # type, creator
    h[73] = finf[8]                # finder flags high
    h[75:81] = finf[10:16]         # location, window/folder
    struct.pack_into('>II', h, 83, len(data), len(rsrc))
    h[101] = finf[9]               # finder flags low
    h[122] = h[123] = 129
    struct.pack_into('>H', h, 124, crc16(bytes(h[:124])))
    pad = lambda b: b + b'\0' * (-len(b) % 128)
    return bytes(h) + pad(data) + pad(rsrc)

def hpath(rel):
    return b':'.join([vol.encode('mac_roman')] +
                     [p.replace(':', '/').encode('mac_roman') for p in rel.split('/')])

subprocess.run(['dd', 'if=/dev/zero', 'of=' + img, 'bs=1M', 'count=%d' % size_mb,
                'status=none'], check=True)
subprocess.run(['hformat', '-l', vol, img], check=True, stdout=subprocess.DEVNULL)
subprocess.run(['hmount', img], check=True, stdout=subprocess.DEVNULL)
env = dict(os.environ, LC_ALL='C')
try:
    for root, dirs, files in os.walk(src):
        dirs.sort()
        rel = os.path.relpath(root, src)
        if rel != '.':
            subprocess.run([b'hmkdir', hpath(rel)], check=True, env=env)
        names = set(f[:-5] if f.endswith('.rsrc') else f for f in files)
        for n in sorted(names):
            dp, rp = os.path.join(root, n), os.path.join(root, n + '.rsrc')
            data = open(dp, 'rb').read() if os.path.isfile(dp) else b''
            finf, rsrc = appledouble(rp) if os.path.isfile(rp) else (b'\0' * 32, b'')
            with tempfile.NamedTemporaryFile(suffix='.bin') as t:
                t.write(macbinary(n, finf, data, rsrc)); t.flush()
                dst = hpath(n if rel == '.' else rel + '/' + n)
                subprocess.run([b'hcopy', b'-m', t.name.encode(), dst], check=True, env=env)
finally:
    subprocess.run(['humount'], stdout=subprocess.DEVNULL)
