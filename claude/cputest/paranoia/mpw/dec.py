# dec.py <trace.txt> [n]: print the FPU registers and status around each op of the n-th ROM call
# (0-based; calls are split at the FP68K entry, 0x4070ad4 on the IIci) in a romtrace.sh trace.
import re, sys, struct
from fractions import Fraction
lines=open(sys.argv[1]).read().split('\n')
want=int(sys.argv[2]) if len(sys.argv)>2 else 0   # which B2D call (0-based), split on op at 4070ad4
def x87(lo, hi):
    exp=hi&0x7fff; s=(hi>>15)&1
    if exp==0x7fff: return ('-' if s else '')+('inf' if (lo<<1)&((1<<64)-1)==0 else f'nan[{lo:016x}]')
    if lo==0 and exp==0: return '-0' if s else '0'
    e=max(exp,1)-16383-63
    v=Fraction(lo)*(Fraction(2)**e)
    # decimal
    import math
    l=math.floor(math.log10(lo)+e*math.log10(2)) if lo else 0
    m=v/(Fraction(10)**l)
    while m>=10: m/=10; l+=1
    while m<1: m*=10; l-=1
    d=str(int(m*10**17)); return ('-' if s else '')+d[0]+'.'+d[1:]+'e'+str(l)+f' [{exp:04x} {lo:016x}]'
ops=[]; cur=None
for ln in lines:
    if ln.startswith('OP'): cur={'h':ln,'m':[]}; ops.append(cur)
    elif cur is not None and re.match(r'0x[0-9a-f]+ <fpu', ln):
        cur['m']+= [int(x,16) for x in ln.split(':')[1].split()]
calls=[]; 
for o in ops:
    if 'pc 04070ad4' in o['h']: calls.append([])
    if calls: calls[-1].append(o)
print(len(calls),'calls')
for o in calls[want]:
    m=o['m']; regs=[x87(m[2*i], m[2*i+1]&0xffff) for i in range(4)]
    mode=m[19]&0xffffffff; prec=m[18]>>32; cc=m[19]>>32; exs=m[20]>>32; acc=m[21]&0xffffffff
    print(o['h'][3:], f'mode {mode:02x} prec {prec:02x} cc {cc:08x} exs {exs:04x} acc {acc:02x} |', ' | '.join(f'fp{i}={r}' for i,r in enumerate(regs[:3])))
