"""Cache another 96 nearby faces per 32 m square, including across chunk seams."""
from pathlib import Path
import os,sys,struct as st,math
sys.path.append(str(Path(os.environ['TEMP'])/'opencode/vc-tools'))
import numpy as np
sd=Path(__file__).parent/'SD/VC'
data=(sd/'city.bin').read_bytes()
offset=st.unpack_from('<4097I',data,4)
parts={};images={}
for k,(a,z) in enumerate(zip(offset,offset[1:])):
    if a==z:continue
    count,tiles=st.unpack_from('<HH',data,a)
    if count<=136:continue
    start=z-count*32
    faces=np.frombuffer(data,'<i2',count*16,start).reshape(-1,16).astype('i4')
    points=faces[:,1:].reshape(-1,3,5)[:,:,:3]
    points[:,:,0]+=(k%64*64-2016)*64
    points[:,:,1]+=(k//64*64-2016)*64
    center=points.mean(axis=1)/64
    parts[k]=(center,faces)
    for j in range(tiles):
        size=32 if j<24 else 16
        p=a+8196+160*j+384*min(24,j)
        img=np.frombuffer(data,'u1',size*size//2,p+32)
        pixels=np.stack((img&15,img>>4),axis=1).reshape(size,size)
        r=size//8
        mini=pixels[r//2::r,r//2::r]
        images[k,j]=data[p:p+32]+(mini[:,::2]+16*mini[:,1::2]).tobytes()
result=bytearray(b'VCD1'+bytes(32768+508))
total=0
for slot in range(128*128):
    sx,sy=slot%128,slot//128
    x,y=sx*32-2032,sy*32-2032
    cell=sx//2+sy//2*64
    pool=[]
    for k in (cell,cell+(-1 if sx%2==0 else 1),cell+(-64 if sy%2==0 else 64),
              cell+(-64 if sy%2==0 else 64)+(-1 if sx%2==0 else 1)):
        if k not in parts:continue
        center,faces=parts[k]
        start=412 if k==cell else 136
        if len(center)<=start:continue
        delta=center[start:]-[x,y,12]
        costs=np.square(delta).sum(axis=1)
        for i in np.flatnonzero(costs<30**2):
            idx=int(i)+start
            pool.append((costs[i]+idx*.36,k,idx))
    if not pool:continue
    tex={};packed=bytearray()
    for _,k,idx in sorted(pool):
        row=parts[k][1][idx].copy()
        key=k,int(row[0]&255)
        if key not in images or (key not in tex and len(tex)==15):continue
        row[0]=(row[0]&0xff00)|tex.setdefault(key,len(tex))
        row[1::5]-=x*64;row[2::5]-=y*64
        packed+=row.astype('<i2').tobytes()
        if len(packed)>=3072:break
    if len(packed)<32*5:continue
    st.pack_into('<H',result,4+slot*2,(len(result)-33280)//4096+1)
    total+=len(packed)//32
    block=st.pack('<I',len(packed)//32)+packed.ljust(3072,b'\0')+b''.join(images[key] for key in tex)
    result+=block.ljust(4096,b'\0')
assert len(result)<64000000
(sd/'detail.bin').write_bytes(result)
print((len(result)-33280)//4096,'blocks,',total,'instances,',len(result),'bytes')
