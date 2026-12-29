"""Use the PC low-detail chassis meshes and bake directional pedestrian walk frames."""
from pcmodels import *
import poses
from poses import np
def rgb(r,g,b):return max(1,(r&224)|((g>>3)&28)|(b>>6))
def skinMesh(name):
    verts,uv,faces,_=mesh(name)
    n=len(verts)
    cl=sub(asset(name+'.dff'),16)
    sk=sub(sub(sub(sub(cl,26),15),3),278)
    start=4+sk[1]
    poses.skin=np.frombuffer(sk,'u1',4*n,start).reshape(-1,4)
    poses.w=np.frombuffer(sk,'<f4',4*n,start+4*n).reshape(-1,4)
    poses.verts=np.column_stack([np.array(verts),np.ones(n)])
    stride=64 if sk[1] else 68
    poses.inv=np.stack([np.frombuffer(sk,'<f4',16,start+20*n+stride-64+i*stride).reshape(4,4).T for i in range(24)]).copy()
    poses.inv[:,3,:]=[0,0,0,1]
    fr=sub(sub(cl,14),1)
    for i in range(25):poses.bind[i][:3,:]=np.frombuffer(fr,'<f4',12,4+i*56).reshape(4,3).T
    return n,uv,faces
def npc(name,out,player=False,fall=False):
    n,uv,faces=skinMesh(name)
    raw=next(sub(b,1) for t,b in chunks(sub(asset(name+'.txd'),22)) if t==21)
    width,height=st.unpack_from('<HH',raw,80)
    tex=Image.frombytes('RGBA',(width,height),raw[92:92+st.unpack_from('<I',raw,88)[0]],'bcn',raw[87]).resize((64,64))
    if player or name in ('player2','player3'):
        tex=Image.frombytes('RGBA',(width,height),raw[92:92+st.unpack_from('<I',raw,88)[0]],'bcn',raw[87]).resize((128,128))
        assert n<=1294 and len(faces)<=1392
        out.write(np.array(uv,dtype='<f4').tobytes())
        out.write(np.array(faces,dtype='<u2').tobytes())
        for r,g,b,a in tex.get_flattened_data():
            out.write(st.pack('>H',(r>>3)<<11|(g>>2)<<5|(b>>3)))
        for anim in (b'IDLE_stance',b'WALK_player',b'run_player',b'FIGHTpunch'):
            out.writelines(poses.clip(anim,16))
        return
    for data in poses.clip(b'KO_skid_back' if fall else b'WALK_civi',8):
        points=np.frombuffer(data,'<i2').reshape(-1,3)/4096.
        for d in ([2] if fall else range(8)):
            angle=d*math.pi/4;c=math.cos(angle);s=math.sin(angle)
            pts=[(16+(13 if fall else 24)*(x*c+y*s),46-24*z,x*s-y*c) for x,y,z in points]
            depth=[-100.]*(32*48);pic=bytearray(32*48)
            for b,a,_,k in faces:
                x,y,z=pts[a];u,v,w=pts[b];p,q,r=pts[k]
                det=(u-x)*(q-y)-(v-y)*(p-x)
                if abs(det)<.01:continue
                for j in range(max(0,int(min(y,v,q))),min(48,int(max(y,v,q))+1)):
                    for i in range(max(0,int(min(x,u,p))),min(32,int(max(x,u,p))+1)):
                        t=((i-x)*(q-y)-(j-y)*(p-x))/det
                        l=((j-y)*(u-x)-(i-x)*(v-y))/det
                        h=1-t-l
                        if min(h,t,l)<-.001:continue
                        dep=z*h+w*t+r*l;idx=j*32+i
                        if dep<depth[idx]:continue
                        depth[idx]=dep
                        tx,ty=[int(64*(uv[a][m]*h+uv[b][m]*t+uv[k][m]*l))%64 for m in range(2)]
                        pic[idx]=rgb(*tex.getpixel((tx,ty))[:3])
            assert sum(bool(v) for v in pic)>(40 if fall else 80)
            out.write(pic)
def material(name,b):
    col=sub(b,1)[4:7];key=string(sub(sub(b,6),2))
    im=textures(name,32).get(key)
    paint=col in (b'\x3c\xff\x00',b'\xff\x00\xaf')
    if im is None:im=Image.new('RGBA',(32,32),tuple(col)+(255,))
    data=indexed(im)
    if data not in atlas:atlas.append(data)
    return atlas.index(data)+128*paint
defaults=[[s.strip().lower() for s in line.split(',')] for line in (root/'data/default.ide').read_text('latin1').splitlines() if ',' in line]
wheelNames=[];wheelData=[];wheelFaces=[]
def wheelModel(name):
    if name in wheelNames:return wheelNames.index(name)
    cl=sub((root/'models/generic/wheels.DFF').read_bytes(),16)
    names=[string(sub(v,0x253f2fe)) for t,v in chunks(sub(cl,14)) if t==3]
    geoms=[v for t,v in chunks(sub(cl,26)) if t==15]
    geo=next(geoms[j] for i,j in [st.unpack_from('<II',sub(a,1)) for t,a in chunks(cl) if t==20] if names[i]==name+'_l0')
    mats=[material('generic/wheels',v) for t,v in chunks(sub(geo,8)) if t==7]
    g=sub(geo,1);_,nt,nv,_=st.unpack_from('<4I',g)
    assert nt==110
    start=len(g)-nv*32-nt*8-24
    uv=np.frombuffer(g,'<f4',nv*2,start).reshape(-1,2)
    start+=nv*8
    pts=np.frombuffer(g,'<f4',nv*3,len(g)-nv*24).reshape(-1,3)
    assert np.ptp(pts[:,0])>.4 and np.ptp(pts[:,1])>.9 and np.ptp(pts[:,2])>.9
    def vertex(i):
        return '{'+','.join(str(round(x*64)) for x in (*pts[i],*uv[i]))+'}'
    for b,a,m,c in st.iter_unpack('<4H',g[start:start+nt*8]):
        wheelFaces.append('{%d,255,{'%mats[m]+','.join(vertex(i) for i in (a,b,c))+'}}')
    wheelNames.append(name)
    return len(wheelNames)-1
def vehicle(name):
    cl=sub(asset(name+'.dff'),16);fr=sub(cl,14);geoms=[v for t,v in chunks(sub(cl,26)) if t==15]
    names=[string(sub(v,0x253f2fe)) for t,v in chunks(fr) if t==3]
    j=next(j for i,j in [st.unpack_from('<II',sub(a,1)) for t,a in chunks(cl) if t==20] if names[i]=='chassis_vlo')
    mats=[];base=len(atlas)
    for t,b in chunks(sub(geoms[j],8)):
        if t!=7:continue
        mats.append(material(name,b))
    g=sub(geoms[j],1);flags,nt,nv,_=st.unpack_from('<4I',g)
    start=len(g)-nv*32-nt*8-24
    uv=list(st.iter_unpack('<ff',g[start:start+nv*8]))
    start+=nv*8
    fs=list(st.iter_unpack('<4H',g[start:start+nt*8]))
    start+=nt*8+24
    pts=list(st.iter_unpack('<fff',g[start:start+nv*12]))
    wheels=[st.unpack_from('<3f',sub(fr,1),4+i*56+36) for i,s in enumerate(names) if 'wheel' in s]
    record=next(row for row in defaults if row[1]==name and row[3]=='car')
    wheelName=next(row[1] for row in defaults if row[0]==record[-2])
    scale=float(record[-1])
    bottom=min(p[2] for p in wheels)-scale*.5
    mounts=','.join('{%.6ff,%.6ff,%.6ff}'%(x,y,z-bottom) for x,y,z in wheels)
    wheelData.append('{%d,%.6ff,{'%(wheelModel(wheelName),scale)+mounts+'}}')
    assert len(wheels)==4
    def vertex(p,t):
        return '{'+','.join(str(round(x*64)) for x in (p[0],p[1],p[2]-bottom,*t))+'}'
    def face(tile,light,vs):
        triangles.append('{%d,%d,{'%(tile,light)+','.join(vs)+'}}')
    for b,a,m,c in fs:
        face(mats[m],248,[vertex(pts[i],uv[i]) for i in (a,b,c)])
    # Keep the original doors, bumpers and body panels for close views.
    frames=[];near=[]
    for i in range(len(names)):
        mat=np.eye(4)
        mat[:3,:]=np.frombuffer(sub(fr,1),'<f4',12,4+i*56).reshape(4,3).T
        parent=st.unpack_from('<i',sub(fr,1),52+i*56)[0]
        frames.append(frames[parent]@mat if parent>=0 else mat)
    for t,b in chunks(cl):
        if t!=20:continue
        i,j=st.unpack_from('<II',sub(b,1))
        if names[i]!='chassis_hi' and not names[i].endswith('_hi_ok'):continue
        g=sub(geoms[j],1);_,nt,nv,_=st.unpack_from('<4I',g)
        start=len(g)-nv*32-nt*8-24
        texcoords=np.frombuffer(g,'<f4',nv*2,start).reshape(-1,2)
        start+=nv*8
        vertices=np.frombuffer(g,'<f4',nv*3,start+nt*8+24).reshape(-1,3)
        vs=vertices@frames[i][:3,:3].T+frames[i][:3,3]
        vs[:,2]-=bottom
        packed=np.rint(np.column_stack([vs,texcoords])*64).astype('<i2')
        mats=[material(name,v) for typ,v in chunks(sub(geoms[j],8)) if typ==7]
        for b,a,m,c in st.iter_unpack('<4H',g[start:start+nt*8]):
            normal=np.cross(vs[b]-vs[a],vs[c]-vs[a])
            area=np.linalg.norm(normal)
            if area<.003:continue
            light=int(166+65*abs(normal[2])/area+24*normal[0]/area)
            near.append((area,bytes([mats[m],light])+packed[[a,b,c]].tobytes()))
    details.extend(d for _,d in sorted(near,reverse=True)[:1100])
    nearOffsets.append(len(details))
    print(name,len(fs),wheelName,scale,bottom,base)
    offsets.append(len(triangles))
atlas=[]
triangles=[];offsets=[0];details=[];nearOffsets=[0]
if __name__!='__main__':raise SystemExit('Run actors.py as a script')
if '--crowd' in sys.argv:
    # Keep the original sixteen slots identical. Add all other pedestrian DFFs
    # from default.ide and the named in-game models from gta3.img.
    original='wmyst bfyst igmerc2 chef igbuddy hmori bmybu spandxa spandxb iggonz courier fsfa igdiaz hna cla cop'.split()
    extra=[name for i,name,*rest in defaults if i.isdigit() and 0<int(i)<=106 and name not in original and name+'.dff' in idx and name+'.txd' in idx]
    extra+=sorted(s[:-4] for s in idx if s.startswith('ig') and s.endswith('.dff') and s[:-4]+'.txd' in idx and s[:-4] not in original)
    assert len(set(extra))==len(extra)
    with (sd/'crowd.bin').open('wb') as out:
        out.write((sd/'people.bin').read_bytes())
        for i,name in enumerate(extra,16):
            print(i,name,flush=True)
            npc(name,out)
            assert out.tell()==(i+1)*98304
    with (Path(__file__).parent/'main/crowd.inc').open('w') as f:
        print('namespace Ped { enum Model {',file=f)
        for i,name in enumerate(original+extra):print(name+'='+str(i)+',',file=f)
        print('count }; }',file=f)
    sys.exit(0)
if '--skins' in sys.argv:
    skins='igbuddy igcandy igken ighlary igjezz igphil igsonny igmerc igdick igdiaz'.split()
    with (sd/'skins.bin').open('wb') as out:
        out.write(b'VCS1'+bytes(80));table=[]
        for name in skins:
            v,_,f,_=mesh(name)
            table.append((out.tell(),len(v),len(f)))
            npc(name,out,True)
        out.seek(4)
        for r in table:out.write(st.pack('<IHH',*r))
    sys.exit(0)
for model in ['admiral','oceanic','sentinel','infernus','spand']:vehicle(model)
assert len(atlas)<128
(sd/'cars.bin').write_bytes(b''.join(details))
with (Path(__file__).parent/'main/cars.inc').open('w') as f:
    print('constexpr int nearOffsets[]={'+','.join(map(str,nearOffsets))+'};',file=f)
    print('constexpr uint8_t paintTextures[][544]={',file=f)
    for data in atlas:print('{'+','.join(map(str,data))+'},',file=f)
    print('};\nconstexpr int carOffsets[]={'+','.join(map(str,offsets))+'};',file=f)
    print('constexpr PackedFace bodies[]={\n'+',\n'.join(triangles)+'};',file=f)
    print('constexpr PackedFace wheelFaces[]={\n'+',\n'.join(wheelFaces)+'};',file=f)
    print('constexpr struct WheelSet{int model;float scale;XYZ mounts[4];} wheelSets[]={\n'+',\n'.join(wheelData)+'};',file=f)
with (sd/'people.bin').open('wb') as out:
    for name in ['wmyst','bfyst','igmerc2','chef','igbuddy','hmori','bmybu','spandxa','spandxb',
                 'iggonz','courier','fsfa','igdiaz','hna','cla','cop']:npc(name,out)
with (sd/'suit.bin').open('wb') as out:npc('player2',out)
with (sd/'work.bin').open('wb') as out:npc('player3',out)
