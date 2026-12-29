"""Use the PC building LODs to fill the distance behind the street geometry."""
from pcmodels import *
from collections import defaultdict
bins=defaultdict(list)
for file in (root/'data/gta_vc.dat').read_text('latin1').splitlines():
    if not file.startswith('IPL '):continue
    for line in (root/file[4:].strip()).read_text('latin1').splitlines():
        f=[s.strip().lower() for s in line.split(',')]
        if len(f)!=13 or f[2] not in ('0','13') or not f[1].startswith('lod'):continue
        name=f[1]
        if any(s in name for s in ['road','island','beach','grass','water','ground','terrain']):continue
        verts,uv,faces,mats=mesh(name)
        if not verts or any(not math.isfinite(x) or abs(x)>5000 for p in verts for x in p):continue
        pts=[tuple(v+o for v,o in zip(p,origin)) for p in transform(verts,list(map(float,f[3:])))]
        for b,a,m,c in faces:
            if max(a,b,c)>=len(pts):continue
            p,q,r=pts[a],pts[b],pts[c]
            if max(p[2],q[2],r[2])<12:continue
            ax,ay,az=[u-v for u,v in zip(q,p)]
            bx,by,bz=[u-v for u,v in zip(r,p)]
            nx,ny,nz=ay*bz-az*by,az*bx-ax*bz,ax*by-ay*bx
            area=math.sqrt(nx*nx+ny*ny+nz*nz)
            if area<4:continue
            i,j=[math.floor(((p[k]+q[k]+r[k])/3+2048)/128) for k in (0,1)]
            if not (0<=i<32 and 0<=j<32):continue
            data=bytearray([int(172+45*abs(nz)/area+35*nx/area)])
            for h in (a,b,c):
                x,y,z=pts[h];u,v=uv[h]
                data+=st.pack('<5h',*(max(-32767,min(32767,round(value*64))) if math.isfinite(value) else 0
                                       for value in (x+1984-i*128,y+1984-j*128,z,u,v)))
            key=ide.get(name,'generic'),mats[m] if m<len(mats) else ''
            bins[j*32+i].append((area if abs(nz)<area*.8 else .35*area,key,bytes(data)))
offsets=[]
with (sd/'horizon.bin').open('wb') as out:
    out.write(b'LOD1'+bytes(1025*4))
    for i in range(1024):
        offsets.append(out.tell())
        faces=sorted(bins[i],reverse=True)[:512]
        if not faces:continue
        keys=list(dict.fromkeys(key for _,key,_ in faces))[:32]
        out.write(st.pack('<HH',len(faces),len(keys)))
        for tx,name in keys:
            img=textures(tx).get(name) or textures('generic').get(name)
            out.write(indexed(img or Image.new('RGBA',(16,16),(135,138,149,255))))
        for _,k,data in faces:out.write(bytes([keys.index(k) if k in keys else 255])+data)
    offsets.append(out.tell())
    out.seek(4);out.write(st.pack('<1025I',*offsets))
print(len(bins),'skyline cells',offsets[-1],'bytes')
time=[l.split() for l in (root/'data/timecyc.dat').read_text('latin1').splitlines() if l.strip() and not l.strip().startswith('//')]
with (Path(__file__).parent/'main/clock.inc').open('w') as f:
    print('constexpr uint8_t sunny[24][9]={',file=f)
    for row in time[:24]:print('{'+','.join(str(int(x)) for x in row[:3]+row[15:21])+'},',file=f)
    print('};',file=f)
