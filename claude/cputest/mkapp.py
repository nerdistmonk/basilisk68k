import struct, sys
code = open(sys.argv[1], 'rb').read()
name = sys.argv[2].encode('mac_roman')
out = sys.argv[3]
below = int(sys.argv[4]) if len(sys.argv) > 4 else 1024  # A5 world size below A5

# CODE 0: above A5, below A5, jump table size, jump table offset, one entry
code0 = struct.pack('>IIII', 32 + 8, below, 8, 32) + struct.pack('>HHHH', 0, 0x3F3C, 1, 0xA9F0)
# CODE 1: first jump table entry offset, entry count, code
code1 = struct.pack('>HH', 0, 1) + code
res = [(b'CODE', 0, code0), (b'CODE', 1, code1)]

data = b''
offsets = []
for t, i, d in res:
    offsets.append(len(data))
    data += struct.pack('>I', len(d)) + d
types = {}
for (t, i, d), off in zip(res, offsets):
    types.setdefault(t, []).append((i, off))
typelist = struct.pack('>H', len(types) - 1)
reflists = b''
reflist_base = 2 + 8 * len(types)
for t, refs in types.items():
    typelist += t + struct.pack('>HH', len(refs) - 1, reflist_base + len(reflists))
    for i, off in refs:
        reflists += struct.pack('>hhI', i, -1, off & 0xFFFFFF) + b'\0\0\0\0'
map_hdr_len = 16 + 4 + 2 + 2 + 2 + 2
typelist_off = map_hdr_len
namelist_off = typelist_off + len(typelist) + len(reflists)
data_off = 256
map_off = data_off + len(data)
mapbody = struct.pack('>HHH', 0, typelist_off, namelist_off) + typelist + reflists
hdr = struct.pack('>IIII', data_off, map_off, len(data), map_hdr_len - 0 + len(typelist) + len(reflists))
map_ = hdr + b'\0' * 4 + b'\0' * 2 + mapbody
rfork = hdr + b'\0' * (data_off - 16) + data + map_

def crc16(b):
    c = 0
    for x in b:
        c ^= x << 8
        for _ in range(8):
            c = ((c << 1) ^ 0x1021) if c & 0x8000 else (c << 1)
            c &= 0xFFFF
    return c

h = bytearray(128)
h[1] = len(name); h[2:2 + len(name)] = name
h[65:69] = b'APPL'; h[69:73] = b'FPUT'
struct.pack_into('>II', h, 83, 0, len(rfork))
h[122] = 129; h[123] = 129
struct.pack_into('>H', h, 124, crc16(h[:124]))
pad = lambda b: b + b'\0' * (-len(b) % 128)
open(out, 'wb').write(bytes(h) + pad(rfork))
