"""Fit extra street geometry into the existing 4 KiB and 8.5 KiB caches."""
from pathlib import Path
import struct as st,math
sd=Path(__file__).parent/'SD/VC'
data=(sd/'city.bin').read_bytes()
offset=st.unpack_from('<4097I',data,4)
def shrink(src,w,n):
    a=src[32:]
    step=w//n
    px=[(a[k//2]>>(4*(k&1)))&15 for j in range(n) for i in range(n)
        for k in [(j*step+step//2)*w+i*step+step//2]]
    return src[:32]+bytes(u|v<<4 for u,v in zip(px[::2],px[1::2]))
def mesh(faces,capacity):
    vertices={};items=[]
    for face in faces:
        pts=[face[i:i+10] for i in (2,12,22)]
        n=len(items)+1
        if 4+10*(len(vertices)+sum(p not in vertices for p in pts))+6*n+8*((n+11)//12)>capacity:break
        idx=[vertices.setdefault(p,len(vertices)) for p in pts]
        a,b,c=idx
        tag=face[0]|face[1]<<8
        rec=st.pack('<HHH',a|(tag&63)<<10,b|((tag>>6)&63)<<10,c|(tag>>12)<<10)
        xyz=[st.unpack_from('<hhh',v) for v in pts]
        items.append((xyz,rec))
    # Split by the widest axis. Each leaf can be culled using a single sphere.
    def split(lst):
        if len(lst)<=12:
            cx,cy,cz=[round((max(q)+min(q))/128) for q in zip(*(p for xyz,_ in lst for p in xyz))]
            radius=math.ceil(max(math.dist(p,(64*cx,64*cy,64*cz)) for xyz,_ in lst for p in xyz)/64)
            return st.pack('<hhHH',cx,cy,radius,len(lst))+b''.join(r for _,r in lst)
        axis=max(range(2),key=lambda j:max(sum(p[j] for p in v) for v,_ in lst)-min(sum(p[j] for p in v) for v,_ in lst))
        lst.sort(key=lambda t:sum(v[axis] for v in t[0]))
        mid=((len(lst)+11)//12//2)*12
        return split(lst[:mid])+split(lst[mid:])
    block=st.pack('<HH',len(vertices),len(items))+b''.join(vertices)+(split(items) if items else b'')
    assert len(block)<=capacity and len(vertices)<=680
    return block.ljust(capacity,b'\0'),len(items)
total=old=far=used=0
with (sd/'blocks.bin').open('wb') as out:
    out.write(bytes(16896))
    pos=[]
    for k,(a,z) in enumerate(zip(offset,offset[1:])):
        pos.append(0)
        if a==z:continue
        n,t=st.unpack_from('<HH',data,a)
        if n<=136:continue
        pos[-1]=out.tell()
        faces=[data[j:j+32] for j in range(z-n*32,z,32)]
        small,i=mesh(faces,4096)
        large,j=mesh(faces[i:],8704)
        assert i>=136 and i+j>=min(n,412)
        tiles=[];rich=[]
        for m in range(min(t,40)):
            p=a+8196+160*m+384*min(24,m)
            w=32 if m<24 else 16
            src=data[p:p+32+w*w//2]
            tiles.append(shrink(src,w,8))
            if m<38:rich.append(shrink(src,w,16))
        out.write(small+b''.join(tiles[:24]).ljust(1536,b'\0'))
        out.write(large+b''.join(tiles[24:]).ljust(1024,b'\0'))
        out.write(b''.join(rich).ljust(6144,b'\0'))
        total+=i+j;old+=min(n,412);far+=i;used+=1
    out.seek(0)
    out.write(st.pack('<4s4096I',b'VCB2',*pos))
print('Dense blocks',used,'old / new near',old,total,'far',used*136,far,'size',(sd/'blocks.bin').stat().st_size)
