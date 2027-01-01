#!/usr/bin/env python3
# rtetest.py: reader for rtetest.s (see linkread.py).
import struct
from linkread import results

r = struct.unpack('>iIiI', results(16))
print(f'bad RTE:          error frame at SP{r[0]:+d}, saved trace bits {r[1]:#06x}')
print(f'bad RTE while T0: error frame at SP{r[2]:+d}, saved trace bits {r[3]:#06x}')
