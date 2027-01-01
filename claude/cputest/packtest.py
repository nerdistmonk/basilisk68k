#!/usr/bin/env python3
# packtest.py: reader for packtest.s (see linkread.py).
import struct
from linkread import results

r = struct.unpack('>iIiI', results(16))
print(f'PACK -(A7),-(A0): A7 moved {r[0]:+d}, result byte {r[1]:#04x}')
print(f'UNPK -(A0),-(A7): A7 moved {r[2]:+d}, 4 bytes below old A7 {r[3]:#010x}')
