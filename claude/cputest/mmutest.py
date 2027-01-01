#!/usr/bin/env python3
# mmutest.py: reader for mmutest.s (see linkread.py). 68030 only.
import struct
from linkread import results

r = struct.unpack('>iIiI', results(16))
print(f'PMOVE (A0)+ rejected: A0 changed by {r[0]:+d}, vector offset {r[1]:#x}')
print(f'PMOVE -(A0) rejected: A0 changed by {r[2]:+d}, vector offset {r[3]:#x}')
