# unicorn-b2d.py <IICI.ROM>: run the IIci ROM's SANE B2D (FP68K opword 0x000B) on a few extended values in
# Unicorn's 68030 (pip install unicorn, in a venv), as a second opinion beside the emulator. Unicorn rejects
# fmove.l #imm,fpsr/fpcr, so those four ROM instructions (all #0) are patched to clr.l -(sp); fmove.l (sp)+,<reg>; nop.
# Prints (sign, exponent, digits, end PC) for each value.
import sys, struct
from unicorn import *
from unicorn.m68k_const import *
rom=bytearray(open(sys.argv[1],'rb').read())
for a in (0x71348,0x71512,0x7156a,0x71946):
    assert rom[a:a+2]==b'\xf2\x3c' and rom[a+4:a+8]==b'\0\0\0\0'
    reg=rom[a+2:a+4]
    rom[a:a+8]=b'\x42\xa7\xf2\x1f'+bytes(reg)+b'\x4e\x71'
rom=bytes(rom)
def b2d(ext10, digits=18, style=0):
    mu=Uc(UC_ARCH_M68K, UC_MODE_BIG_ENDIAN)
    mu.ctl_set_cpu_model(UC_CPU_M68K_M68030) if hasattr(mu,'ctl_set_cpu_model') else None
    mu.mem_map(0x04000000, 0x100000); mu.mem_write(0x04000000, rom[:0x100000])
    mu.mem_map(0, 0x100000)
    SRC=0x1000; DST=0x1100; DF=0x1200; RET=0x2000
    mu.mem_write(SRC, ext10); mu.mem_write(DST, b'\0'*64)
    mu.mem_write(DF, struct.pack('>hh', style, digits))
    mu.mem_write(RET, b'\x4e\x71\x4e\x71')
    sp=0x80000
    stk=struct.pack('>IHIII', RET, 0x000B, DST, SRC, DF)
    sp-=len(stk); mu.mem_write(sp, stk)
    mu.reg_write(UC_M68K_REG_SR, 0x2000)
    mu.reg_write(UC_M68K_REG_A7, sp)
    def intr(mu, n, u):
        print('trap/exception', n, hex(mu.reg_read(UC_M68K_REG_PC))); mu.emu_stop()
    mu.hook_add(UC_HOOK_INTR, intr)
    def bad(mu,a,addr,sz,v,u): print("bad mem",a,hex(addr),sz,hex(mu.reg_read(UC_M68K_REG_PC)),"cpu",mu.ctl_get_cpu_model()); return False
    mu.hook_add(UC_HOOK_MEM_INVALID, bad)
    mu.emu_start(0x4070acc, RET, count=200000)
    d=mu.mem_read(DST, 32)
    if 0: print(' SRC',bytes(mu.mem_read(SRC,32)).hex(),'\n DST',bytes(d).hex(),'\n DF',bytes(mu.mem_read(DF,8)).hex())
    sgn=d[0]; exp=struct.unpack('>h', d[2:4])[0]; n=d[4]; sig=bytes(d[5:5+n]).decode('latin1')
    return sgn, exp, sig, hex(mu.reg_read(UC_M68K_REG_PC))
def ext(sexp, mant): return struct.pack('>HQ', sexp, mant)
tests={'E0 2^-16445 (00000000 0000000000000001 as 10-byte)': ext(0,1),
       '1.0': ext(0x3fff, 1<<63), 'pi-ish 3.0': ext(0x4000, 3<<62),
       'min normal 2^-16382': ext(1,1<<63),
       'UfThold 2^-16382*?': ext(0, 1<<63),
       'max': ext(0x7ffe, (1<<64)-1)}
for k,v in tests.items(): print(k, b2d(v))
