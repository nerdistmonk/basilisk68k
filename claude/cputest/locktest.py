#!/usr/bin/env python3
# locktest.py: reader for locktest.s (see linkread.py). Give run.sh a floppy
# with EXTRAPREFS="floppy <image>"; prefix the path with * to write-protect it.
import struct
from linkread import results

atrb, create, flush = struct.unpack('>3i', results(12))
if atrb == -1:
    print('no floppy volume mounted')
else:
    print(f'ioVAtrb {atrb:#06x}, create file: {create}, flush: {flush}')
