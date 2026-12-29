"""Compact walkable interiors using the installation's IPL, DFF and TXD files."""
from pathlib import Path
from pcmodels import *
from collections import defaultdict
from PIL import ImageDraw
exec(Path(__file__).with_name('chapters.py').read_text(encoding='utf8').split('# Each tuple:')[0].replace('idx=', 'cityindex=').replace('zip(idx,idx[1:])','zip(cityindex,cityindex[1:])'))
# Area, name, street entrance, view centre, floor, initial heading in degrees.
rooms=[
 (1,'OCEAN VIEW',230,-1278,219,-1283,11,45),
 (1,'ROOM 317',230,-1278,228,-1267,18.25,180),
 (6,'KEN ROSENBERG',117,-1460,141,-1366,12,0),
 (11,'APARTMENT',27,-1328,27,-1330,12,0),
 (2,'DIAZ MANSION',-347,-579,-378,-569,18.5,0),
 (2,'MANSION OFFICE',-347,-579,-378,-592,24.5,180),
 (3,'BANK',-897,-341,-913,-341,12.25,45),
 (4,'NORTH POINT MALL',449,1000,446,1090,18.25,45),
 (4,'MALL WEST',353,1124,383,1127,18.25,90),
 (5,'POLE POSITION',95,-1468,82,-1459,9.5,-90),
 (7,'CAFE ROBINA',-1170,-609,-1169,-618,10.75,45),
 (8,'CONCERT HALL',-938,1047,-925,1041,10,0),
 (9,'RECORDING STUDIO',-879,1156,-880,1156,16.75,0),
 (10,'SHOOTING RANGE',-668,1212,-668,1233,9.75,-135),
 (11,'BIKER BAR',-598,637,-596,642,10.75,135),
 (12,'POLICE HQ',397,-472,377,-486,12.75,-45),
 (17,'MALIBU CLUB',491,-78,475,-69,9,0),
 (18,'PRINT WORKS',-1059,-275,-1074,-279,11,90),
 (14,'DIRTRING',-1306,1330,-1428,1550,298,90),
 (15,'HOTRING',-1306,1330,-1383,895,276.4,0),
 (16,'BLOODRING',-1306,1330,-1383,1145,276.4,45)]
objects=defaultdict(list)
for file in (root/'data/maps').rglob('*.ipl'):
    for row in file.read_text('latin1').splitlines():
        s=[k.strip().lower() for k in row.split(',')]
        if len(s)!=13 or not s[0].isdigit() or int(s[2])<=0 or 'lod' in s[1] or s[1].endswith('_nt'):continue
        objects[int(s[2])].append((s[1],list(map(float,s[3:]))))
def tile(key,n):
    name,mat=key
    im=textures(name,32).get(mat) or textures('generic',32).get(mat)
    if im is None:im=Image.new('RGBA',(n,n),(143,134,132,255))
    return indexed(im.resize((n,n)))
def bake(area,name,ex,ey,cx,cy,floor,angle):
    faces=[]
    ground=Image.new('L',(64,64));walls=ground.copy()
    pen=ImageDraw.Draw(ground);barrier=ImageDraw.Draw(walls)
    levels=defaultdict(float)
    for model,row in objects[area]:
        v,uv,f,mats=mesh(model)
        pts=[(x+origin[0]-cx,y+origin[1]-cy,z+origin[2]-floor) for x,y,z in transform(v,row)]
        for i,j,m,k in f:
            p,q,r=(pts[t] for t in (j,i,k))
            if any(min(u)>limit or max(u)<-limit for u,limit in zip(zip(p,q,r),(83,83,60))):continue
            x,y,z=p;a,d,h=q;u,w,l=r
            nx=(d-y)*(l-z)-(h-z)*(w-y)
            ny=(h-z)*(u-x)-(a-x)*(l-z)
            nz=(a-x)*(w-y)-(d-y)*(u-x)
            size=math.sqrt(nx*nx+ny*ny+nz*nz)
            if not math.isfinite(size) or size<.006:continue
            low,high=min(z,h,l),max(z,h,l)
            if high< -3:continue
            footprint=[(round(t[0]*2+31.5),round(t[1]*2+31.5)) for t in (p,q,r)]
            if abs(nz)>.87*size and high-low<.6:
                levels[round((z+floor)*4)*.25]+=size
                if -.46<low and high<.55:pen.polygon(footprint,255)
            if abs(nz)<.1*size and low<.65 and high>1.3:barrier.line(footprint+footprint[:1],255)
            dist=sum((t[0]**2+t[1]**2+4*(t[2]-1)**2) for t in (p,q,r))/3
            priority=size/(24+dist)
            light=min(255,int(190+45*abs(nz)/size+18*nx/size))
            key=ide.get(model,model),mats[m] if m<len(mats) else ''
            rec=bytes([light])+b''.join(st.pack('<5h',*(max(-32767,min(32767,round(t*64))) if math.isfinite(t) else 0 for t in (*pts[v],*uv[v]))) for v in (j,i,k))
            faces.append((priority,key,rec))
    faces.sort(reverse=True)
    mask=(np.array(ground)>0)&(np.array(walls)==0)
    mask[[0,-1],:]=False;mask[:,[0,-1]]=False
    best=-1
    for y,x in zip(*np.nonzero(mask)):
        if not mask[y,x]:continue
        todo=[(int(x),int(y))];group=[]
        while todo:
            i,j=todo.pop()
            if not mask[j,i]:continue
            group.append((i,j));mask[j,i]=False
            todo.extend(((i+1,j),(i-1,j),(i,j+1),(i,j-1)))
        rank=len(group)/(1+.01*min((i-32)**2+(j-32)**2 for i,j in group))
        if rank>best:best=rank;chosen=group
    if best<0 or len(chosen)<15:
        print('NO FLOOR',name,sorted(levels,key=levels.get,reverse=True)[:8])
        return None
    mask[:]=False
    for i,j in chosen:mask[j,i]=True
    def view(p):
        x,y=p
        return sum(mask[max(0,y-2):y+3,max(0,x-2):x+3].flat)-.018*((x-32)**2+(y-32)**2)
    x,y=max(chosen,key=view)
    ex,ey=xy(grid.snap(pos(ex,ey)))
    faces=faces[:2074]
    keys=list(dict.fromkeys(t[1] for t in faces))[:110]
    lookup={k:i for i,k in enumerate(keys)}
    data=st.pack('<4sHBBh',b'VCR2',len(faces),x,y,angle).ljust(512,b'\0')+mask.astype('u1').tobytes()
    data+=b''.join(tile(k,16) for k in keys[:38]).ljust(6080,b'\0')
    data+=b''.join(tile(k,8) for k in keys[38:]).ljust(4608,b'\0')
    data+=b''.join(bytes([lookup.get(key,255)])+record for _,key,record in faces)
    print(name,len(faces),len(chosen),x,y,ex,ey,sorted(levels,key=levels.get,reverse=True)[:4])
    assert len(data)<=81920
    return data.ljust(81920,b'\0'),(ex,ey,name)
results=[bake(*r) for r in rooms]
assert all(results)
with (sd/'rooms.bin').open('wb') as out,(base/'main/doors.inc').open('w') as f:
    print('constexpr struct Door{int16 x,y;const char* title;} doors[]={',file=f)
    for block,door in results:
        out.write(block)
        print('{%d,%d,"%s"},'%door,file=f)
    print('};',file=f)
