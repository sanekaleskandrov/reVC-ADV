"""Build per-model suspension, collision and tyre data from the installed VC files."""
from pcmodels import Path, root, sd, asset, idx, transform, origin, string
import struct as st, os, sys, math, collections
import handling
sys.path.insert(0,os.environ.get('TEMP','')+'/opencode/vc-tools')
import numpy as np

def models():
    names='admiral oceanic sentinel infernus spand'.split()
    fixed=Path(__file__).with_name('main').joinpath('handling.inc').read_text()
    for name in names:
        params,n,d,b=handling.convert(name)
        line='{'+','.join(f'{x:.9f}f' for x in params)+f",{n},'{d}',{b}"+'}, // '+name
        assert line in fixed, f'Run handling.py before drive.py: {name}'
    for file in ('garage','extra','special'):
        data=(sd/(file+'.bin')).read_bytes()
        for at in range(512,len(data),8192):
            name=string(data[at+152:at+164])
            a,n,d,b=handling.convert(name)
            assert max(abs(x-y) for x,y in zip(st.unpack_from('<15f3i',data,at),a+[n,ord(d),b]))<.001,name
            names.append(name)
    assert len(names)==len(set(names))==107 and names[100]=='rcbandit'
    return names

def profile(name):
    a=handling.cfg[handling.ide[name]]
    flags=int(a[30],16)
    vals=[float(a[i]) for i in [21,22,26,27,28,29,24,4,13,14,5,8,23,25]]
    assert len(a)>=33 and a[19]=='0'
    return st.pack('<14fI4B',*vals,flags,ord(a[16]),int(a[19]),int(a[31]),int(a[32]))

def collisions():
    # Original COLL v1: sphere, bounds, spheres, lines, boxes, vertices, faces.
    table={}
    for buf in [(root/'models/coll/generic.col').read_bytes()]+[asset(k) for k in idx if k.endswith('.col')]:
        p=0
        while buf[p:p+4]==b'COLL':
            end=p+8+st.unpack_from('<I',buf,p+4)[0]
            name=string(buf[p+8:p+32])
            pos=p+72
            def block(fmt):
                nonlocal pos
                n=st.unpack_from('<H',buf,pos)[0]
                start=pos+4;pos=start+n*st.calcsize(fmt)
                assert pos<=end,(name,n,pos,end)
                return st.iter_unpack(fmt,buf[start:pos])
            block('<20s');block('<24s')
            boxes=list(block('<6fB3x'))
            verts=list(block('<3f'))
            faces=list(block('<3IB3x'))
            assert pos==end,(name,pos,end)
            for x,y,z,u,v,w,s in boxes:
                i=len(verts);verts.extend(((x,y,w),(x,v,w),(u,v,w),(u,y,w)))
                faces.extend(((i,i+1,i+2,s),(i,i+2,i+3,s)))
            table[name]=(verts,faces)
            p=end
    return table

def surfaces():
    # Sample the floor nearest the current port's height field at 2 m intervals.
    col=collisions()
    print('Collision models',len(col),flush=True)
    ref=np.zeros((2048,2048),dtype=np.float32)
    raw=(sd/'city.bin').read_bytes()
    offsets=st.unpack_from('<4097I',raw,4)
    for i,base in enumerate(offsets[:-1]):
        if base==offsets[i+1]:continue
        y,x=divmod(i,64)
        ref[y*32:y*32+32,x*32:x*32+32]=np.frombuffer(raw,'u1',4096,base+4).reshape(64,64)[1::2,1::2]
    ref=ref*.25-8
    best=np.full(ref.shape,1.25,np.float32)
    surface=np.zeros(ref.shape,dtype='u1')
    mats=collections.Counter()
    for file in (root/'data/gta_vc.dat').read_text('latin1').splitlines():
        if not file.startswith('IPL '):continue
        for line in (root/file[4:].strip()).read_text('latin1').splitlines():
            row=[s.strip().lower() for s in line.split(',')]
            if len(row)!=13 or row[2] not in ('0','13') or row[1] not in col:continue
            verts,faces=col[row[1]]
            points=[((x+origin[0]+2047)/2,(y+origin[1]+2047)/2,z+origin[2])
                    for x,y,z in transform(verts,list(map(float,row[3:])))]
            for a,b,c,m in faces:
                x,y,z=points[a];u,v,w=points[b];r,s,t=points[c]
                det=(u-x)*(s-y)-(r-x)*(v-y)
                if abs(det)<.01 or min(z,w,t)>56:continue
                i=max(0,math.ceil(min(x,u,r)));j=max(0,math.ceil(min(y,v,s)))
                k=min(2048,math.floor(max(x,u,r))+1);l=min(2048,math.floor(max(y,v,s))+1)
                if i>=k or j>=l:continue
                mats[m]+=1
                # SurfaceTable.cpp groups, with separate wet coefficients.
                group=1 if m==2 else 2 if m in (3,25,26,30) else 3 if m in (18,33) else 4 if m in (4,6,7,8,9,10,11,12,13,14,15,16,24,27,28,31,32) else 5 if m==19 else 0
                yy,xx=np.ogrid[j:l,i:k]
                f=((xx-x)*(s-y)-(yy-y)*(r-x))/det
                g=((yy-y)*(u-x)-(xx-x)*(v-y))/det
                h=np.abs(z+f*(w-z)+g*(t-z)-ref[j:l,i:k])
                near=best[j:l,i:k]
                take=(f>=-1e-5)&(g>=-1e-5)&(f+g<=1.00001)&(h<near)
                near[take]=h[take];surface[j:l,i:k][take]=group
    print('Faces',mats,'samples',np.bincount(surface.ravel()),'known',int((best<1.25).sum()))
    assert (best<1.25).sum()>500000 and (surface==3).sum()>10000
    cells=surface.reshape(64,32,64,32).transpose(0,2,1,3).reshape(4096,1024)
    return (cells[:,::2]+16*cells[:,1::2]).tobytes()

if __name__=='__main__':
    rows={r[0]:float(r[1]) for line in (root/'data/surface.dat').read_text('latin1').splitlines()
          if (r:=line.split()) and not r[0].startswith(';')}
    limits=[rows[g] for g in ('Road','Loose','Loose','Sand','Hard','Wet')]
    header=st.pack('<4sI6f',b'VDR1',107,*limits).ljust(512,b'\0')
    profiles=b''.join(profile(n) for n in models())
    raw=(header+profiles).ljust(7680,b'\0')+surfaces()
    assert len(raw)==2104832
    (sd/'drive.bin').write_bytes(raw)
    print('107 handling profiles, tyre adhesion',limits,len(raw))
