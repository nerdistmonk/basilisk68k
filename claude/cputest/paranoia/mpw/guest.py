# guest.py <pid> <command>: read a running emulator's guest memory (needs ptrace rights, so run as root).
#   has <text>        print "done" if <text> is in guest RAM, else "running" (mpwrun.sh's end marker)
#   launch            launcher.s results: FSMakeFSSpec and LaunchApplication errors
#   find <regex>      print guest-RAM matches with the text before them (Mac Roman, CR as newline)
#   pc [n]            histogram of n samples (default 2000) of the guest PC, then the last D and A registers
#   stack             six snapshots of the PC, the A6 frame chain, and stack words that look like code addresses
#   dump <addr> <len> hex dump of guest memory (both in hex)
# Symbols (regs, MEMBaseDiff) are read from the emulator binary with nm, so it must not be stripped.
import os, re, struct, subprocess, sys, time
pid = int(sys.argv[1]); cmd = sys.argv[2]; args = sys.argv[3:]
mem = open(f'/proc/{pid}/mem', 'rb', 0)
def rd(a, k): mem.seek(a); return mem.read(k)
def ram():
    with open(f'/proc/{pid}/maps') as m:
        for line in m:
            a, b = (int(x, 16) for x in line.split()[0].split('-'))
            if 'rw' in line.split()[1] and b - a >= 32 << 20: yield a, rd(a, b - a)
def sym(name):
    exe = f'/proc/{pid}/exe'
    base = 0
    if struct.unpack('<H', open(exe, 'rb').read(18)[16:18])[0] == 3:  # ET_DYN: add the load address
        base = min(int(l.split('-')[0], 16) for l in open(f'/proc/{pid}/maps') if l.split()[-1] == os.readlink(exe))
    for line in subprocess.run(['nm', exe], capture_output=True, text=True).stdout.splitlines():
        f = line.split()
        if len(f) == 3 and f[2] == name: return base + int(f[0], 16)
    sys.exit(f'symbol {name} not found')
def diff(): return struct.unpack('<Q', rd(sym('MEMBaseDiff'), 8))[0]
def g(a, k, d): return rd(d + a, k)
def regs(r):
    # struct regstruct: regs[16] at 0, pc_p at 72
    r = rd(r, 96); return struct.unpack('<16I', r[:64]), struct.unpack('<Q', r[72:80])[0]
if cmd == 'has':
    tag = args[0].encode()
    print('done' if any(d.find(tag) >= 0 for _, d in ram()) else 'running')
elif cmd == 'launch':
    for _, d in ram():
        i = d.find(b'B68KLNCH')
        if i >= 0: print('FSMakeFSSpec %d LaunchApplication %d' % struct.unpack('>hh', d[i + 8:i + 12])); break
    else: print('no launcher tag')
elif cmd == 'find':
    pat = args[0].encode()
    for a, d in ram():
        for x in re.finditer(pat, d):
            print(hex(x.start()), d[max(0, x.start() - 1500):x.start() + 300].replace(b'\r', b'\n').decode('mac_roman', 'replace')); print('=====')
elif cmd == 'pc':
    import collections
    n = int(args[0]) if args else 2000; R = sym('regs'); D = diff(); h = collections.Counter()
    for i in range(n):
        r, pcp = regs(R); h[(pcp - D) & 0xffffffff] += 1; time.sleep(0.0005)
    for pc, c in sorted(h.items()): print(f'{pc:08x} {c}')
    print('D', ' '.join(f'{x:08x}' for x in r[:8])); print('A', ' '.join(f'{x:08x}' for x in r[8:]))
elif cmd == 'stack':
    R = sym('regs'); D = diff()
    for s in range(6):
        r, pcp = regs(R); pc = (pcp - D) & 0xffffffff; a6 = r[14]; chain = []
        for i in range(12):
            if not (0x1000 < a6 < 0x4000000): break
            nxt, ret = struct.unpack('>II', g(a6, 8, D)); chain.append(f'{ret:08x}'); a6 = nxt
        codes = [f'{x:08x}' for x in struct.unpack('>256I', g(r[15], 1024, D)) if 0x03600000 <= x < 0x03800000 or 0x04000000 <= x < 0x04100000]
        print(f'pc {pc:08x} a6chain {" ".join(chain)}\n   stack {" ".join(codes[:24])}'); time.sleep(0.7)
elif cmd == 'dump':
    a = int(args[0], 16); n = int(args[1], 16); d = g(a, n, diff())
    for i in range(0, n, 16): print(f'{a + i:08x}: ' + ' '.join(d[i + j:i + j + 4].hex() for j in range(0, 16, 4)))
else: sys.exit('unknown command; see the top of guest.py')
