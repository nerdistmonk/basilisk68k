#!/usr/bin/env python3
# linktest.py: reader for linktest.s (see linkread.py).
import struct
from linkread import results

r = struct.unpack('>4i', results(16))
print(f'LINK.W A7,#-8: pushed SP{r[0]:+d}, A7 after SP{r[1]:+d}')
print(f'LINK.L A7,#-8: pushed SP{r[2]:+d}, A7 after SP{r[3]:+d}')
