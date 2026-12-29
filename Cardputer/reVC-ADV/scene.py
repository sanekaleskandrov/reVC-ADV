from pcmodels import *
items=[];phones=[]
for file in (root/'data/gta_vc.dat').read_text('latin1').splitlines():
    if not file.startswith('IPL '):continue
    for line in (root/file[4:].strip()).read_text('latin1').splitlines():
        f=[s.strip().lower() for s in line.split(',')]
        if len(f)!=13 or f[2] not in ('0','13') or f[1].startswith('lod'):continue
        row=list(map(float,f[3:]))
        if f[1]=='phonebooth1':phones.append(row[:2])
        if math.hypot(row[0]-83,row[1]+849.8)>180:continue
        name=f[1];tex=ide.get(name,'generic')
        verts,uv,faces,mats=mesh(name)
        pts=list(transform(verts,row))
        for ib,ia,m,ic in faces:
            p,q,r=[pts[j] for j in (ia,ib,ic)]
            center=tuple(sum(z)/3 for z in zip(p,q,r))
            dist=math.hypot(*center[:2])
            if min(x[0] for x in (p,q,r))>92 or max(x[0] for x in (p,q,r))<-92 or min(x[1] for x in (p,q,r))>92 or max(x[1] for x in (p,q,r))<-92:continue
            u=[q[i]-p[i] for i in range(3)];v=[r[i]-p[i] for i in range(3)]
            norm=[u[i-2]*v[i-1]-v[i-2]*u[i-1] for i in range(3)]
            area=math.sqrt(sum(x*x for x in norm))
            if area<.005:continue
            light=int(170+70*abs(norm[2])/area+30*norm[0]/area)
            weight=area/(1+max(0,dist-22)**2*.012)
            if 'palm' in name:weight*=12
            if 'road' in name:weight*=6
            key=(tex,mats[m] if m<len(mats) else '')
            items.append((weight,key,min(light,255),[(pts[j],uv[j]) for j in (ia,ib,ic)]))
items.sort(reverse=True,key=lambda e:e[0])
# Keep the walkable surface and walls in a compact height field.
N=160
heights=[-128]*(N*N)
walls=set()
for _,_,_,points in items:
    (x,y,z),(a,b,c),(d,e,f)=[p for p,t in points]
    if min(z,c,f)>2 or max(z,c,f)<-2:continue
    det=(a-x)*(e-y)-(b-y)*(d-x)
    if abs(det)<.01 or max(z,c,f)-min(z,c,f)>2.0:
        if min(z,c,f)<1.2 and max(z,c,f)>.6:
            for ax,ay,bx,by in [(x,y,a,b),(a,b,d,e),(d,e,x,y)]:
                n=max(1,int(math.hypot(ax-bx,ay-by)*6))
                for j in range(n+1):
                    i,k=[round((u+(v-u)*j/n)*2)+80 for u,v in [(ax,bx),(ay,by)]]
                    if 0<=i<N and 0<=k<N:walls.add(i+k*N)
        continue
    for j in range(max(-80,math.floor(min(y,b,e)*2)),min(80,math.ceil(max(y,b,e)*2)+1)):
        for i in range(max(-80,math.floor(min(x,a,d)*2)),min(80,math.ceil(max(x,a,d)*2)+1)):
            u=((i*.5-x)*(e-y)-(j*.5-y)*(d-x))/det
            v=((j*.5-y)*(a-x)-(i*.5-x)*(b-y))/det
            if min(u,v,1-u-v)<-.0001:continue
            h=z+u*(c-z)+v*(f-z);k=i+80+(j+80)*N
            if -1.6<h<1.6:heights[k]=max(heights[k],round(h*32))
for i in walls:heights[i]=-128
print('ground',heights[12880],sum(h!=-128 for h in heights))
assert heights[12880]!=-128
with (Path(__file__).parent/'main/ground.inc').open('w') as f:
    print('constexpr int8_t ground[]={',file=f)
    for j in range(0,N*N,N):print(','.join(map(str,heights[j:j+N]))+',',file=f)
    print('};',file=f)
atlas={};triangles=bytearray()
for score,key,shade,pts in items[:3600]:
    if key not in atlas:
        lib,name=key
        im=textures(lib).get(name) or textures('generic').get(name)
        if not im:im=Image.new('RGBA',(16,16),(165,154,146,255))
        atlas[key]=(len(atlas),im)
    texid=atlas[key][0]
    if texid>254:texid=0
    triangles+=bytes((texid,shade))
    for p,t in pts:
        triangles+=st.pack('<5h',*(max(-32767,min(32767,round(x*128))) for x in (*p,*t)))
sheet=Image.new('RGBA',(16,16*len(atlas)))
for i,im in atlas.values():sheet.paste(im,(0,i*16))
quant=sheet.convert('RGB').quantize(255)
pal=quant.getpalette()
with (Path(__file__).parent/'main/scenedata.inc').open('w') as f:
    print('static float phones[][2]={',file=f)
    for x,y in phones:print('{%.5ff,%.5ff},'%(x,y),file=f)
    print('};\nconstexpr uint16 palette[]={',file=f)
    for i in range(256):
        r,g,b=(pal+[0]*768)[3*i:3*i+3]
        print((r>>3)<<11|(g>>2)<<5|(b>>3),',',file=f)
    print('};\nconstexpr uint8_t surface[][256]={',file=f)
    data=bytes(i if a>=95 else 255 for i,a in zip(quant.tobytes(),sheet.getchannel('A').tobytes()))
    for j in range(len(atlas)):print('{'+','.join(map(str,data[j*256:j*256+256]))+'},',file=f)
    print('};',file=f)
    print('constexpr uint16 radar[48][48]={',file=f)
    for y in range(48):
        row=[]
        for x in range(48):
            i,j=round((2083+(x-24)*4)*.256),round((2849.8+(y-24)*4)*.256)
            tile=8*(j//128)+i//128
            if x==0 or tile!=last:
                raw=asset('radar%02d.txd'%tile)
                image=Image.frombytes('RGBA',(128,128),raw[144:144+8192],'bcn',1)
                last=tile
            r,g,b,a=image.getpixel((i%128,j%128))
            row.append((r>>3)<<11|(g>>2)<<5|(b>>3))
        print('{'+','.join(map(str,row))+'},',file=f)
    print('};',file=f)
with (sd/'start.bin').open('wb') as out:
    out.write(st.pack('<4sII',b'VCS2',len(atlas),len(triangles)//32))
    out.write(triangles)
print('surfaces',len(items),'packed',len(triangles)//32,'textures',len(atlas))
