#!/usr/bin/env python3
# fcmptest.py: check fcmptest.s results against fs-uae (see linkread.py). Needs
# fcmporacle from claude/tools/fpu-oracle/build.sh (env FCMPORACLE if elsewhere
# than /tmp/fpu-oracle) and env CPU: 3 or 4, as given to run.sh.
import os, struct, subprocess
from linkread import results

data = results(12 + 1728)
oracle = os.environ.get('FCMPORACLE', '/tmp/fpu-oracle/fcmporacle')
cpu = '68040' if os.environ.get('CPU') == '4' else '68882'
want = [int(x, 16) for x in subprocess.check_output([oracle, cpu]).split()]
names = ['+0', '-0', '+1', '-1', '+2', '-2', '+inf', '-inf', '+nan', '-nan', '+max', '-max']
gestalt, frame, size = struct.unpack('>III', data[:12])
print(f"Gestalt 'fpu ' {gestalt}, FSAVE {frame:#010x} {size} bytes")
got = struct.unpack('>432I', data[12:])
for n, op in enumerate(('FCMP', 'FREM', 'FMOD')):
    bad = [k for k in range(144) if (got[n * 144 + k] ^ want[n * 144 + k]) & 0x0fffff00]
    print(f'{op}: {len(bad)} of 144 differ')
    for k in bad[:6]:
        print(f'   {names[k // 12]} , {names[k % 12]}: got {got[n*144+k]:08x} want {want[n*144+k]:08x}')
