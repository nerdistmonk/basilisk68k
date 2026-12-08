# ndif.py <image.bin> <out.img>: expand a MacBinary NDIF (Disk Copy 6) image to a raw HFS volume.
# The chunk table is the 'bcem' resource; chunks are zero-filled, raw, or ADC-compressed.
import struct, sys
src, out = sys.argv[1:3]
d = open(src, 'rb').read()
dl, rl = struct.unpack('>II', d[83:91])
data = d[128:128 + dl]
r = d[128 + (dl + 127) // 128 * 128:][:rl]
def resource(want, rid):
    do, mo = struct.unpack('>II', r[:8]); m = r[mo:]
    t = m[struct.unpack('>H', m[24:26])[0]:]
    for i in range(struct.unpack('>H', t[:2])[0] + 1):
        ty, n, ref = struct.unpack('>4sHH', t[2 + 8 * i:10 + 8 * i])
        for j in range(n + 1):
            i2, _, ao = struct.unpack('>hhI', t[ref + 12 * j:ref + 12 * j + 8])
            if ty == want and i2 == rid:
                off = do + (ao & 0xffffff); return r[off + 4:off + 4 + struct.unpack('>I', r[off:off + 4])[0]]
    sys.exit(f'no {want} {rid} resource')
b = resource(b'bcem', 128)
nsec = struct.unpack('>I', b[0x44:0x48])[0]; n = struct.unpack('>I', b[0x7c:0x80])[0]
def adc(s):
    o = bytearray(); i = 0
    while i < len(s):
        c = s[i]; i += 1
        if c & 0x80:
            k = (c & 0x7f) + 1; o += s[i:i + k]; i += k; continue
        if c & 0x40:
            k = (c & 0x3f) + 4; off = (s[i] << 8 | s[i + 1]); i += 2
        else:
            k = ((c >> 2) & 0xf) + 3; off = ((c & 3) << 8) | s[i]; i += 1
        p = len(o) - off - 1
        for j in range(k): o.append(o[p + j])
    return bytes(o)
img = bytearray(nsec * 512)
ents = [struct.unpack('>I B I I', b'\0' + b[0x80 + 12 * e:0x80 + 12 * e + 12]) for e in range(n)]
for e, (sec, typ, off, ln) in enumerate(ents):
    if typ == 0xff: break
    end = ents[e + 1][0] if e + 1 < n else nsec
    size = (end - sec) * 512
    if typ == 0: chunk = bytes(size)
    elif typ == 2: chunk = data[off:off + ln]
    elif typ == 0x83: chunk = adc(data[off:off + ln])
    else: sys.exit(f'unknown chunk type {typ:#x} at entry {e}')
    if len(chunk) != size: print(f'entry {e}: got {len(chunk)} want {size}')
    img[sec * 512:sec * 512 + len(chunk)] = chunk[:size]
open(out, 'wb').write(img); print('sectors', nsec)
