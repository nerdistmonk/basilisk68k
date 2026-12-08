# check.py <trace.txt> <replay>: replay every traced FPU register op (romtrace.sh) through fs-uae's
# SoftFloat (replay, from build.sh) and report results that differ from the emulator's.
import re, sys, subprocess
lines=open(sys.argv[1]).read().split('\n')
ops=[]; cur=None
for ln in lines:
    if ln.startswith('OP'):
        p=ln.split(); cur={'op':int(p[1],16),'ex':int(p[2],16),'pc':p[4],'m':[]}; ops.append(cur)
    elif cur is not None and re.match(r'0x[0-9a-f]+ <fpu', ln):
        cur['m']+=[int(x,16) for x in ln.split(':')[1].split()]
def g68(m,i):
    lo=m[2*i]; hi=m[2*i+1]&0xffff
    if hi&0x7fff==0 and lo: lo=(lo<<1)&((1<<64)-1)    # x87 denormal -> 68k
    if hi&0x7fff==0x7fff and (lo<<1)&((1<<64)-1)==0: lo=0  # 68k infinity
    return hi,lo
qs=[]
for k in range(len(ops)-1):
    o=ops[k]
    if o['op']!=0xf200 or o['ex']&0xe000: continue
    opm=o['ex']&0x7f
    if opm in (0x38,0x3a): continue
    s=(o['ex']>>10)&7; d=(o['ex']>>7)&7; m=o['m']; n=ops[k+1]['m']
    fpcr=(m[19]&0xffffffff)|(m[18]>>32)
    qs.append((k,o,opm,fpcr,g68(m,s),g68(m,d),g68(n,d)))
inp=''.join(f'{q[2]:x} {q[3]:x} {q[4][0]:x} {q[4][1]:x} {q[5][0]:x} {q[5][1]:x}\n' for q in qs)
out=subprocess.run([sys.argv[2]],input=inp,capture_output=True,text=True).stdout.split('\n')
bad=0; from collections import Counter; c=Counter()
for q,r in zip(qs,out):
    rh,rl,fl=r.split(); rh=int(rh,16); rl=int(rl,16)
    if (rh&0x7fff)==0x7fff and (rl<<1)&((1<<64)-1)==0: rl=0
    c[q[2]]+=1
    if (rh,rl)!=q[6]:
        bad+=1; print(f"MISMATCH #{q[0]} {q[1]['pc']} op {q[2]:02x} fpcr {q[3]:02x} src {q[4][0]:04x}:{q[4][1]:016x} dst {q[5][0]:04x}:{q[5][1]:016x} emu {q[6][0]:04x}:{q[6][1]:016x} fsuae {rh:04x}:{rl:016x}")
print('checked',len(qs),'ops by opmode',dict((f'{k:02x}',v) for k,v in c.items()),'mismatches',bad)
# exception status after the scaling fmul/fdiv, read by the ROM at 4071704
fm={}
for q,r in zip(qs,out):
    o=q[1]
    if o['pc']=='04071700' or o['pc']=='040716fa':
        k=q[0]; ex=ops[k+1]['m'][20]>>32; fl=int(r.split()[2],16)
        fm.setdefault((ex,fl),0); fm[(ex,fl)]+=1
print('scaling op: (emu exception_status, fs-uae flags) counts', {f'{a:04x}/{b:02x}':v for (a,b),v in fm.items()})
