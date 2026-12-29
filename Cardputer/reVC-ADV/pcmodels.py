"""Readers for Vice City PC DFF and TXD assets."""
import struct as st,math,sys,os
from pathlib import Path
from functools import lru_cache
from PIL import Image
import re
root=Path(os.environ.get('VC_GAME','G:/GTA - Vice City'))
sd=Path(__file__).parent/'SD/VC'
arc=open(root/'models/gta3.img','rb')
idx={f.split(b'\0')[0].decode('latin1').lower():(o*2048,n*2048) for o,n,f in st.iter_unpack('<II24s',(root/'models/gta3.dir').read_bytes())}
def asset(name):
    if name not in idx:
        p=root/'models'/name
        return p.read_bytes() if p.exists() else b''
    start,n=idx[name];arc.seek(start);return arc.read(n)
def chunks(b):
    i=0
    while i+12<=len(b):
        t,n,v=st.unpack_from('<III',b,i)
        if i+12+n>len(b):break
        yield t,b[i+12:i+12+n]
        i+=12+n
def sub(b,k):return next((v for t,v in chunks(b) if t==k),b'')
def string(b):return b.partition(b'\0')[0].decode('latin1').lower()
@lru_cache(40)
def textures(name,size=16):
    out={}
    # The loose generic dictionary includes the vegetation missing from the IMG copy.
    if name=='generic':
        out.update(textures('generic_img',size))
        raw=(root/'models/generic.txd').read_bytes()
    else:raw=asset(('generic' if name=='generic_img' else name)+'.txd')
    for t,b in chunks(sub(raw,22)):
        if t!=21:continue
        d=sub(b,1)
        key=string(d[8:40])
        w,h,depth,mip,r,codec=st.unpack_from('<HH4B',d,80)
        if codec not in (1,3,5) or w<4 or h<4:continue
        n=st.unpack_from('<I',d,88)[0]
        out[key]=Image.frombytes('RGBA',(w,h),d[92:92+n],'bcn',codec).resize((size,size))
    return out
def indexed(im):
    # 15 RGB565 colours and a transparent entry for each individual material.
    rgb=im.convert('RGB').quantize(colors=15,method=Image.Quantize.MEDIANCUT)
    pal=rgb.getpalette()+[0]*45
    data=bytearray(2)
    for i in range(15):
        r,g,b=pal[i*3:i*3+3]
        data+=st.pack('<H',(r>>3)<<11|(g>>2)<<5|(b>>3))
    pixels=[k+1 if a>=85 else 0 for k,a in zip(rgb.tobytes(),im.getchannel('A').tobytes())]
    data.extend(a|(b<<4) for a,b in zip(pixels[::2],pixels[1::2]))
    return bytes(data)
ide={}
for f in (root/'data/maps').rglob('*.ide'):
    for row in f.read_text('latin1').splitlines():
        fields=[s.strip().lower() for s in row.split(',')]
        if len(fields)>=6 and fields[0].isdigit():ide[fields[1]]=fields[2]
@lru_cache(512)
def mesh(name,part=0):
    geometries=sub(sub(asset(name+'.dff'),16),26)
    b=next((v for i,v in enumerate(x for t,x in chunks(geometries) if t==15) if i==part),b'')
    if not b:return [],[],[],[]
    mats=[]
    for typ,mat in chunks(sub(b,8)):
        if typ==7:mats.append(string(sub(sub(mat,6),2)))
    g=sub(b,1)
    flags,nt,nv,_=st.unpack_from('<4I',g)
    uvn=((flags>>16)&255) or (2 if flags&128 else int(bool(flags&4)))
    off=16+(nv*4 if flags&8 else 0)
    if len(g)==off+nv*uvn*8+nt*8+24+nv*12*(1+bool(flags&16))+12:off+=12
    uv=list(st.iter_unpack('<ff',g[off:off+nv*8])) if uvn else [(0,0)]*nv
    off+=nv*8*uvn
    faces=list(st.iter_unpack('<4H',g[off:off+nt*8]))
    off+=nt*8+24
    verts=list(st.iter_unpack('<3f',g[off:off+nv*12]))
    return verts,uv,faces,mats
origin=(83.,-849.8,9.3)
def transform(verts,row):
    x,y,z,sx,sy,sz,a,b,c,w=row
    for u,v,r in verts:
        u*=sx;v*=sy;r*=sz
        i,j,k=2*(b*r-c*v),2*(c*u-a*r),2*(a*v-b*u)
        yield (x+u-w*i+b*k-c*j-origin[0],y+v-w*j+c*i-a*k-origin[1],z+r-w*k+a*j-b*i-origin[2])
