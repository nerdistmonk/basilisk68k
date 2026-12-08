import struct,sys
# rsrc.py <macbinary> <outdir>: dump CODE resources
b=open(sys.argv[1],'rb').read(); dl,rl=struct.unpack('>II',b[83:91])
r=b[128+((dl+127)//128)*128:][:rl]
do,mo,_,_=struct.unpack('>IIII',r[:16]); m=r[mo:]
tlo,nlo=struct.unpack('>HH',m[24:28]); t=m[tlo:]; nt=struct.unpack('>H',t[:2])[0]+1
for i in range(nt):
    ty,n,ref=struct.unpack('>4sHH',t[2+8*i:10+8*i])
    for j in range(n+1):
        rid,nm,attr_off=struct.unpack('>hhI',t[ref+12*j:ref+12*j+8]); off=attr_off&0xffffff
        ln=struct.unpack('>I',r[do+off:do+off+4])[0]; d=r[do+off+4:do+off+4+ln]
        print(ty.decode('mac_roman'),rid,ln)
        if ty==b'CODE': open(f'{sys.argv[2]}/CODE{rid}.bin','wb').write(d)
