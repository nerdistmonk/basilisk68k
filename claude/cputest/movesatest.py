#!/usr/bin/env python3
# movesatest.py: reader for movesatest.s (see linkread.py).
import struct
from linkread import results

names = ('L A0,(A0)+', 'L A0,-(A0)', 'W A0,(A0)+', 'W A0,-(A0)')
for name, v in zip(names, struct.unpack('>4i', results(16))):
    print(f'MOVES.{name}: stored A0{v:+d}')
