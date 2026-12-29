"""Bake the provided VC cutscene splines, IFP tracks, DFF skins and IPL sets."""
from pcmodels import *
import ctypes as ct
sys.path.insert(0,os.environ['TEMP']+'/opencode/vc-tools')
import numpy as np
base=Path(os.environ['TEMP'])/'opencode'
draw=ct.CDLL(str(base/'cine.dll')).draw
draw.argtypes=[ct.c_void_p]*3+[ct.c_int]+[ct.c_void_p]*3
draw.restype=None
cuts={string(k):(o*2048,n*2048) for o,n,k in st.iter_unpack('<II24s',(root/'anim/cuts.dir').read_bytes())}
def cut(k):
    a,n=cuts[k]
    with (root/'anim/cuts.img').open('rb') as f:f.seek(a);return f.read(n)
def u(b,p=0):return st.unpack_from('<I',b,p)[0]
def floats(b,p,n):return np.frombuffer(b,'<f4',n,p)
def anim(name):
    b=cut(name+'.ifp')
    for m in re.finditer(rb'NAME',b):
        i=m.end();size=u(b,i);key=string(b[i+4:i+4+size])
        p=i+4+((size+3)&~3)
        if b[p:p+4]!=b'DGAN':continue
        n=u(b,p+16);p+=24;tracks={}
        for _ in range(n):
            assert b[p:p+4]==b'CPAN'
            q=p+16+u(b,p+12);bone=u(b,q-4)
            if bone==0xffffffff:bone=string(b[p+16:p+44])
            if q<p+8+u(b,p+4):
                stride={b'KRT0':8,b'KRTS':11,b'KR00':5}[b[q:q+4]]
                seq=floats(b,q+8,u(b,q+4)//4).reshape(-1,stride)
                if len(seq):tracks[bone]=seq
            p+=8+u(b,p+4)
        if tracks:yield key,tracks
def curves(name):
    result=[]
    for b in cut(name+'.dat').split(b';')[:4]:
        values=[float(v.strip().rstrip(b'f')) for v in b.strip().split(b',') if v.strip()]
        # Some exports repeat a key at a camera cut without counting it twice.
        keys=np.array(values[1:]).reshape(-1,4 if len(result)<2 else 10)
        result.append(keys[np.r_[np.diff(keys[:,0])>0,True]])
    return result
def bezier(a,t):
    i=max(0,min(len(a)-2,np.searchsorted(a[:,0],t)-1))
    s=np.clip((t-a[i,0])/max(.0001,a[i+1,0]-a[i,0]),0,1);z=1-s
    (p,_,q),(r,k,_)=a[i:i+2,1:].reshape(2,3,-1)
    return p*z**3+3*q*s*z*z+3*k*z*s*s+r*s**3
def unit(v):return v/max(.000001,np.linalg.norm(v))
def camera(curve,t):
    fov,roll,pos,target=[bezier(a,t) for a in curve]
    f=unit(target-pos);right=unit(np.cross(f,[0,0,1]));up=np.cross(right,f)
    angle=math.radians(roll[0]);c=math.cos(angle);s=math.sin(angle)
    scale=114/math.tan(math.radians(max(12,min(110,fov[0]))*.5))
    return pos,np.stack([(c*right+s*up)*scale,(c*up-s*right)*scale,f],1)
def interpolate(seq,t):
    j=min(len(seq)-1,np.searchsorted(seq[:,-1],t))
    a,b=seq[max(j-1,0)],seq[j]
    s=min(1.,max(0.,(t-a[-1])/max(.00001,b[-1]-a[-1])))
    q=unit(a[:4]*(1-s)+b[:4]*(s if a[:4]@b[:4]>=0 else -s))
    x,y,z,w=q
    rot=np.array([[1-2*(y*y+z*z),2*(x*y-z*w),2*(x*z+y*w)],
                  [2*(x*y+z*w),1-2*(x*x+z*z),2*(y*z-x*w)],
                  [2*(x*z-y*w),2*(y*z+x*w),1-2*(x*x+y*y)]]).T
    return rot,a[4:7]*(1-s)+b[4:7]*s if len(a)>5 else None
def skin(name,tracks):
    c=sub(asset(name+'.dff'),16);g=sub(sub(c,26),15);sk=sub(sub(g,3),278)
    if not sk:return None
    fl=list(chunks(sub(c,14)));fr=fl[0][1]
    parents=[];ids=[];bind=[];mapping={}
    for i,(_,ext) in enumerate(fl[1:]):
        h=sub(ext,0x11e);ids.append(u(h,4) if h else -1)
        if h and u(h,8):mapping={u(h,20+j*12):u(h,24+j*12) for j in range(u(h,8))}
        parents.append(st.unpack_from('<i',fr,52+56*i)[0])
        mat=np.eye(4);mat[:3]=floats(fr,4+56*i,12).reshape(4,3).T;bind.append(mat)
    n=u(sub(g,1),8);p=4+sk[1];stride=64 if sk[1] else 68
    bones=np.frombuffer(sk,'u1',4*n,p).reshape(-1,4)
    weights=floats(sk,p+4*n,n*4).reshape(-1,4)
    inv=np.stack([floats(sk,p+20*n+stride-64+i*stride,16).reshape(4,4).T for i in range(sk[0])])
    inv[:,3]=[0,0,0,1]
    def pose(v,t):
        mats=np.zeros_like(inv);chain=[]
        for i,bone in enumerate(ids):
            mat=bind[i].copy() if i else np.eye(4)
            if bone in tracks:
                mat[:3,:3],pos=interpolate(tracks[bone],t)
                if pos is not None:mat[:3,3]=pos
            chain.append(chain[parents[i]]@mat if parents[i]>=0 else mat)
            if bone in mapping:mats[mapping[bone]]=chain[-1]
        transforms=mats@inv
        return np.einsum('nkij,nj,nk->ni',transforms[bones],v,weights)[:,:3]
    return pose
def parts(name,tracks):
    c=sub(asset(name+'.dff'),16)
    atoms=[st.unpack_from('<2I',sub(x,1)) for t,x in chunks(c) if t==20]
    if len(atoms)<=1 or 0 in tracks:
        yield Model(name,tracks)
        return
    fl=list(chunks(sub(c,14)));fr=fl[0][1]
    nodes=[]
    for i,(_,ext) in enumerate(fl[1:]):
        mat=np.eye(4);mat[:3]=floats(fr,4+56*i,12).reshape(4,3).T
        seq=tracks.get(string(sub(ext,0x253f2fe)))
        nodes.append((st.unpack_from('<i',fr,52+56*i)[0],mat,seq))
    @lru_cache(1)
    def pose(t):
        chain=[]
        for parent,bind,seq in nodes:
            mat=bind.copy()
            if seq is not None:
                mat[:3,:3],pos=interpolate(seq,t)
                if pos is not None:mat[:3,3]=pos
            chain.append(chain[parent]@mat if parent>=0 else mat)
        return chain
    for i,part in atoms:
        m=Model(name,part=part)
        m.component=string(sub(fl[i+1][1],0x253f2fe))
        m.pose=lambda t,i=i:pose(t)[i]
        yield m
class Model:
    pose=None
    parent=None
    def __init__(self,name,tracks=None,row=None,offset=None,part=0):
        v,uv,faces,mats=mesh(name,part)
        self.valid=bool(v and faces and mats)
        if not self.valid:return
        self.skin=skin(name,tracks) if tracks else None
        self.track=next(iter(tracks.values())) if tracks else None
        if row is not None:v=np.array(list(transform(v,row)))+origin-offset
        self.v=np.array(v,dtype='f')
        if self.skin:self.v=np.column_stack([self.v,np.ones(len(v),'f')])
        self.uv=np.array(uv,dtype='f')
        self.faces=np.ascontiguousarray(np.array(faces,'H')[:,[0,1,3,2]])
        assert self.faces[:,:3].max()<len(v) and self.faces[:,3].max()<len(mats)
        tx=textures(ide.get(name,name),128)
        images=[]
        for mat in mats:
            im=tx.get(mat) or textures('generic',128).get(mat)
            if im is None and len(tx)==1:im=next(iter(tx.values()))
            if im is None:im=Image.new('RGBA',(128,128),(104,102,100,255))
            images.append(np.asarray(im))
        self.tex=np.stack(images)
    def show(self,t,pos,basis,pix,z):
        if not self.valid:return
        v=self.v
        if self.pose:
            mat=self.pose(t);v=v@mat[:3,:3].T+mat[:3,3]
        elif self.skin:v=self.skin(v,t)
        elif self.track is not None:
            rot,shift=interpolate(self.track,t)
            v=v@rot.T+(shift if shift is not None else 0)
        # CCutsceneMgr raises animated objects one metre after placing the camera.
        if self.parent:
            mat=self.parent.pose(t);v=v@mat[:3,:3].T+mat[:3,3]
        xyz=np.ascontiguousarray((v-pos+([0,0,1] if self.track is not None or self.pose else 0))@basis,dtype='f')
        draw(xyz.ctypes.data,self.uv.ctypes.data,self.faces.ctypes.data,len(self.faces),self.tex.ctypes.data,pix.ctypes.data,z.ctypes.data)
scm=(sd/'main.scm').read_bytes()
names='int_a int_m int_d int_b law_1a law_1b law_2a law_2b law_2c law_3 law_4 col_1 col_2 col_3a'.split()
pages=[0,28,38,50,71,92,145,156,179,190,204,222,232,249]
audio=(sd/'voice.bin').read_bytes()
def timing(i):
    a=u(audio,8+12*pages[i]);end=243 if i==12 else (pages+[257])[i+1]
    return a,(u(audio,8+12*(end-1)+8)-a)/16000
def scene(name):
    i=scm.index(b'\xe4\x02'+name.upper().encode()+b'\0',235182)+10
    models=[]
    coord=re.search(rb'\x44\x02\x06....\x06....\x06....',scm[i:scm.index(b'\xe7\x02',i)],re.S)
    if coord or name=='ass_1':
        if coord:i+=coord.start()
        offset=np.array([floats(scm,206131+10*j if name=='ass_1' else i+3+j*5,1)[0] for j in range(3)])
        group='hotel' if name in ('int_a','int_b') else 'lawyers' if name in ('law_1a','law_2a','law_3','law_4') else 'club' if name=='law_2b' else None
        if name.startswith(('cok_','bud_','fin','ass_')):group='mansion'
        if name.startswith(('bank_','resc_')) and name!='bank_2b':group='club'
        for path in (root/'data/maps').rglob('*.ipl'):
            if group and path.stem.lower()!=group:continue
            for line in path.read_text('latin1').splitlines():
                fields=[s.strip().lower() for s in line.split(',')]
                if len(fields)!=13 or not fields[0].isdigit():continue
                nm=fields[1]
                if nm.startswith('lod') or '_dy' in nm:continue
                if not group and fields[2] not in ('0','13'):continue
                row=list(map(float,fields[3:]))
                if np.linalg.norm(np.array(row[:3])-offset)>(42 if group else 180 if name=='int_m' else 90):continue
                models.append(Model(nm,row=row,offset=offset))
    else:
        for j in (8,9,10,11,13):
            nm=string(scm[34348+24*j:34372+24*j])
            models.append(Model(nm,row=[0,0,0,1,1,1,0,0,0,1],offset=np.array([.003,-1.381,3.149])))
    cast={}
    for key,tracks in anim(name):
        trackname=key
        if key.startswith('drink'):key='drink'
        if name=='law_1b' and key in ('csalsb','csplay','csmerc'):key+='2'
        cast[trackname]=[obj for obj in parts(key,tracks) if obj.valid]
        models.extend(cast[trackname])
    commands=scm[i:scm.index(b'\xe7\x02',i)]
    handles={handle:string(nm) for handle,nm in re.findall(rb'\xe6\x02\x02(..)(.{8})',commands,re.S)}
    for child,parent,component in re.findall(rb'\x25\x05\x02(..)\x02(..)(.{8})',commands,re.S):
        target=next((m for m in cast.get(handles.get(parent),[]) if getattr(m,'component',None)==string(component)),None)
        for obj in cast.get(handles.get(child),[]):obj.parent=target
    spline=curves(name)
    def frame(t):
        pos,basis=camera(spline,t)
        pix=np.empty((128,256,3),'u1');pix[:]=[33,38,62] if name.startswith('int') else [115,154,181]
        z=np.zeros((128,256),'f')
        for model in models:model.show(t,pos,basis,pix,z)
        return Image.fromarray(pix).resize((128,64),Image.Resampling.BOX)
    return frame
def build(i,full):
    name=names[i];off,seconds=timing(i);frame=scene(name)
    strip=Image.new('RGB',(128*4,64*2))
    for j in range(8):strip.paste(frame((j+.5)*seconds/8),(j%4*128,j//4*64))
    strip.resize((1024,256),0).save('cut-'+name+'.png')
    print(name,seconds,flush=True)
    if not full:return
    palette=strip.quantize(256,method=Image.Quantize.MEDIANCUT)
    with (base/(name+'.vcf')).open('wb') as out:
        p=palette.getpalette()+[0]*768
        for j in range(256):
            r,g,b=p[3*j:3*j+3];out.write(st.pack('>H',(r>>3)<<11|(g>>2)<<5|(b>>3)))
        for j in range(math.ceil(seconds/.12)):
            pic=frame(.04+j*.12)
            out.write(pic.quantize(palette=palette,dither=Image.Dither.NONE).tobytes())
def pack():
    with (sd/'cuts.bin').open('wb') as out:
        out.write(b'VCC1'+bytes(508));table=[]
        for i,name in enumerate(names):
            a,d=timing(i);frames=(base/(name+'.vcf')).read_bytes()
            assert len(frames)==512+8192*math.ceil(d/.12)
            table.append((a,a+round(d*16000),out.tell()))
            out.write(frames)
        out.seek(4)
        for entry in table:out.write(st.pack('<III',*entry))
if __name__=='__main__':
    if '--pack' in sys.argv:pack()
    else:
        for name in sys.argv[1:]:
            if name in names:build(names.index(name),'--full' in sys.argv)
