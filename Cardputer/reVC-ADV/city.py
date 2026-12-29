"""Batch the PC map by 64 m cells. All expensive sorting is done off-device."""
from pcmodels import *
from collections import defaultdict,Counter
from PIL import ImageDraw
import heapq
sys.path.insert(0,os.environ.get('TEMP','')+'/opencode/vc-tools')
import numpy as np
N=4096
ground=np.zeros((N,N),dtype=np.uint8)
rank=np.zeros_like(ground)
walls=Image.new('L',(N,N));wallpen=ImageDraw.Draw(walls)
tiles=defaultdict(list)
names=Counter()
def point(a):return (int(a[0]+2048),int(a[1]+2048))
def floorface(p,q,r,priority,det):
    x,y,z=p;a,b,c=q;d,e,f=r
    x0=max(-2048,math.floor(min(x,a,d)));x1=min(2048,math.ceil(max(x,a,d)))
    y0=max(-2048,math.floor(min(y,b,e)));y1=min(2048,math.ceil(max(y,b,e)))
    if x0>=x1 or y0>=y1:return
    if (x1-x0)*(y1-y0)<95:
        for j in range(y0,y1):
            for i in range(x0,x1):
                u=((i+.5-x)*(e-y)-(j+.5-y)*(d-x))/det
                v=((j+.5-y)*(a-x)-(i+.5-x)*(b-y))/det
                if min(u,v,1-u-v)<-.00001:continue
                h=round((z+u*(c-z)+v*(f-z))*4)+32
                if not 0<h<256:continue
                key=(j+2048,i+2048)
                if rank[key]<priority or (rank[key]==priority and ground[key]<h):
                    ground[key]=h;rank[key]=priority
    else:
        yy,xx=np.ogrid[y0:y1,x0:x1]
        u=((xx+.5-x)*(e-y)-(yy+.5-y)*(d-x))/det
        v=((yy+.5-y)*(a-x)-(xx+.5-x)*(b-y))/det
        h=np.rint((z+u*(c-z)+v*(f-z))*4)+32
        subg=ground[y0+2048:y1+2048,x0+2048:x1+2048]
        subr=rank[y0+2048:y1+2048,x0+2048:x1+2048]
        ok=(u>=-.00001)&(v>=-.00001)&(u+v<=1.00001)&(h>0)&(h<256)&((subr<priority)|((subr==priority)&(subg<h)))
        subg[ok]=h[ok];subr[ok]=priority
def collect():
    total=objects=0
    for file in (root/'data/gta_vc.dat').read_text('latin1').splitlines():
        if not file.startswith('IPL '):continue
        for line in (root/file[4:].strip()).read_text('latin1').splitlines():
            f=[s.strip().lower() for s in line.split(',')]
            if len(f)!=13 or f[2] not in ('0','13') or 'lod' in f[1]:continue
            row=list(map(float,f[3:]))
            name=f[1];tex=ide.get(name,'generic')
            verts,uv,faces,mats=mesh(name)
            if not verts or any(not math.isfinite(x) or abs(x)>5000 for p in verts for x in p):continue
            uv=[(u if math.isfinite(u) else 0,v if math.isfinite(v) else 0) for u,v in uv]
            objects+=1
            pts=[tuple(v+o for v,o in zip(p,origin)) for p in transform(verts,row)]
            road=any(w in name for w in ('road','bridg','rdway','pave','pavm','sidewalk','hiway','freeway'))
            plant=any(w in name for w in ('veg_','palm','tree','bush'))
            base=any(w in name for w in ('grnd','ground','land','beach','grass','sand','terrain','park'))
            for ib,ia,m,ic in faces:
                if max(ia,ib,ic)>=len(pts):continue
                p,q,r=pts[ia],pts[ib],pts[ic]
                ax,ay,az=q[0]-p[0],q[1]-p[1],q[2]-p[2]
                bx,by,bz=r[0]-p[0],r[1]-p[1],r[2]-p[2]
                nx,ny,nz=ay*bz-az*by,az*bx-ax*bz,ax*by-ay*bx
                area=math.sqrt(nx*nx+ny*ny+nz*nz)
                if area<.12:continue
                cx=(p[0]+q[0]+r[0])/3;cy=(p[1]+q[1]+r[1])/3
                i,j=int((cx+2048)//64),int((cy+2048)//64)
                if not(0<=i<64 and 0<=j<64):continue
                low=min(p[2],q[2],r[2]);high=max(p[2],q[2],r[2])
                if not plant and low<55 and high>-7:
                    if abs(nz)>.77*area and (road or base or high<23):
                        floorface(p,q,r,4 if road else 3 if base else 2 if high<14 else 1,nz)
                    elif not road and abs(nz)<.12*area and high-low>1.8 and low<20:
                        wallpen.line([point(p),point(q),point(r),point(p)],fill=max(1,min(255,round(low*4)+32)))
                weight=area*(4 if road else 10 if plant else 1)
                bucket=tiles[j*64+i]
                if len(bucket)>=1152 and weight<=bucket[0][0]:continue
                shade=int(170+70*abs(nz)/area+30*nx/area)
                key=tex,mats[m] if m<len(mats) else ''
                data=bytearray([min(shade,255)])
                for k in (ia,ib,ic):
                    x,y,z=pts[k];u,v=uv[k]
                    data+=st.pack('<5h',*(max(-32767,min(32767,round(value*64))) for value in (x+2016-i*64,y+2016-j*64,z,u,v)))
                item=(weight,total,key,bytes(data))
                if len(bucket)<1152:heapq.heappush(bucket,item)
                else:heapq.heapreplace(bucket,item)
                total+=1
    print('exterior objects',objects,'occupied cells',len(tiles),'kept faces',sum(map(len,tiles.values())))
def pathways():
    # Protect the road surface from roofs and misplaced walls, using explicit node heights.
    code=(Path(__file__).parent/'main/graph.inc').read_text()
    nodes=[list(map(int,re.findall('-?\\d+',l))) for l in code.split('constexpr uint16 links')[0].splitlines() if l.startswith('{')]
    edges=list(map(int,re.findall(r'\d+',code.split('constexpr uint16 links[]={')[1].split('};')[0])))
    mask=Image.new('L',(N,N));pen=ImageDraw.Draw(mask)
    for i in reversed(range(len(nodes))):
        x,y,z,start=nodes[i]
        end=nodes[i+1][3]&32767 if i+1<len(nodes) else len(edges)
        if (start&32768) or z<20:continue
        for j in edges[start&32767:end]:
            if j<i:continue
            a,b,c,_=nodes[j]
            if c<20:continue
            n=1+int(abs(c-z)/3)
            def at(k):return (round(2047.5+(x+(a-x)*k/n)/8),round(2047.5+(y+(b-y)*k/n)/8))
            for k in range(n):
                h=round((z+(c-z)*(k+.5)/n)/2)+32
                pen.line([at(k),at(k+1)],fill=min(255,h),width=7 if i<3351 else 2)
    w=np.asarray(walls);g=np.asarray(mask)
    ground[(w!=0)&(w.astype(int)<=ground.astype(int)+5)&(rank<4)]=0
    use=(g!=0)&((ground==0)|(np.abs(ground.astype(int)-g)>3))
    ground[use]=g[use]
    # The hotel interior is a separate area, so keep its entrance at street level.
    # The start and end points are the exterior check and the sidewalk on Ocean Drive.
    ground[2048-1280:2048-1275,2048+223:2048+235]=76
    ground[2048-829:2048-825,2048+117:2048+121]=70
    ground[2048-1137:2048-1134,2048+92:2048+97]=70
    print('spawn',ground[1198,2131],'walkable metres',np.count_nonzero(ground))
    assert 60<=ground[1198,2131]<=78
def colour(r,g,b,a):
    return 0 if a<90 else max(1,(r&224)|((g>>3)&28)|(b>>6))
@lru_cache(12000)
def texture(key,size):
    tex,n=key
    im=textures(tex,32).get(n) or textures('generic',32).get(n)
    if not im:im=Image.new('RGBA',(size,size),(144,144,144,255))
    return indexed(im if size==32 else im.resize((size,size)))
def write():
    radar=Image.new('RGB',(1024,1024))
    for i in range(64):
        b=asset('radar%02d.txd'%i)
        radar.paste(Image.frombytes('RGBA',(128,128),b[144:8336],'bcn',1),((i%8)*128,(i//8)*128))
    radar=radar.resize((1000,1000),Image.Resampling.NEAREST)
    offsets=[]
    with (sd/'city.bin').open('wb') as out:
        out.write(b'VCW4'+bytes(4097*4))
        for cell in range(4096):
            offsets.append(out.tell())
            faces=sorted(tiles.get(cell,[]),reverse=True)
            i,j=cell%64,cell//64
            data=ground[j*64:j*64+64,i*64:i*64+64]
            if not faces and not data.any():continue
            keys=list(dict.fromkeys(t[2] for t in faces))[:48]
            lookup={k:l for l,k in enumerate(keys)}
            out.write(st.pack('<HH',len(faces),len(keys)))
            out.write(data.tobytes())
            im=radar.crop((i*16-36,972-j*16,i*16+28,1036-j*16))
            out.write(bytes(colour(r,g,b,255) for r,g,b in im.get_flattened_data()))
            for j,k in enumerate(keys):out.write(texture(k,32 if j<24 else 16))
            for score,serial,key,face in faces:out.write(bytes([lookup.get(key,255)])+face)
        offsets.append(out.tell())
        out.seek(4);out.write(st.pack('<4097I',*offsets))
    print('city.bin',offsets[-1],len(set(offsets))-1,'chunks')
collect()
pathways()
write()
