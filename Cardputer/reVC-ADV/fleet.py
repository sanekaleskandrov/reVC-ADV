"""Compact shared wheel and chassis vertices, stream extra models from the card."""
from pcmodels import *
import handling
main=Path(__file__).parent/'main'
source=(main/'cars.inc').read_text()
def numbers(tag):
    part=source.split(tag+'={')[1].split('};')[0]
    return [list(map(int,re.findall(r'-?\d+',l))) for l in part.splitlines() if l]
with (main/'fleet.inc').open('w') as out:
    print(source.split('constexpr uint8_t paintTextures')[0],file=out)
    print('constexpr uint8_t paintTextures[][160]={',file=out)
    for tile in numbers('paintTextures[][544]'):
        values=[(t>>shift)&15 for t in tile[32:] for shift in (0,4)]
        p=[values[(2*y+1)*32+2*x+1] for y in range(16) for x in range(16)]
        print('{'+','.join(map(str,tile[:32]+[x+y*16 for x,y in zip(p[::2],p[1::2])]))+'},',file=out)
    print('};\nconstexpr int carOffsets[]='+source.split('constexpr int carOffsets[]=')[1].split(';')[0]+';',file=out)
    print('struct SmallPoint{int16 y;int8_t x;uint8_t z,u,v;};',file=out)
    print('struct SmallFace{uint16 a,b,c;uint8_t tile,light;};',file=out)
    for name in ['bodies','wheelFaces']:
        points={};fs=[]
        for mat,light,*v in numbers(name+'[]'):
            ids=[]
            for i in range(0,15,5):
                x,y,z,u,w=v[i:i+5]
                ids.append(points.setdefault((y,x,z+32,u,w),len(points)))
            fs.append([*ids,mat,light])
        for kind,tag,items in [('SmallPoint',name+'Pts',points),('SmallFace',name,fs)]:
            print('constexpr '+kind+' '+tag+'[]={',file=out)
            for row in items:print('{'+','.join(map(str,row))+'},',file=out)
            print('};',file=out)
    print('struct WheelSet{int model;float scale;XYZ mounts[6];};\nconstexpr WheelSet wheelSets[]='+source.split('wheelSets[]=')[1],file=out)
    time=[l.split() for l in (root/'data/timecyc.dat').read_text('latin1').splitlines() if l.strip() and not l.strip().startswith('//')]
    print('constexpr uint8_t climate[][9]={',file=out)
    for w in range(5):
        for row in time[w*24:w*24+24]:print('{'+','.join(str(int(x)) for x in row[:3]+row[15:21])+'},',file=out)
    print('};',file=out)
special='rhino bloodra romero lovefist trash bloodrb sabretur caddy hotrina hotrinb police taxi'.split()
rows={r[1]:r for line in (root/'data/default.ide').read_text('latin1').splitlines()
      if len(r:=[s.strip().lower() for s in line.split(',')])>5 and r[3] in ('car','bike','boat','heli','plane')}
exclude='admiral oceanic sentinel infernus spand bfinject rcbaron hunter seaspar maverick polmav vcnmav sparrow rcraider rcgoblin rcbandit'.split()
models=special+[s for s in rows if rows[s][3]=='car' and s not in exclude+special]
file='garage.bin'
if '--plus' in sys.argv:
    file='extra.bin'
    models='pcj600 sanchez angel freeway pizzaboy faggio squalo speeder predator jetmax dinghy rio reefer tropic coastg marquis hunter maverick polmav vcnmav sparrow seaspar skimmer'.split()
    mask=(root/'data/WATERPRO.DAT').read_bytes()[-16384:]
    bits=[sum((mask[k+i]<128)<<i for i in range(8)) for k in range(0,len(mask),8)]
    (main/'water.inc').write_text('constexpr uint8_t waterBits[]={'+','.join(map(str,bits))+'};\n')
if '--special' in sys.argv:
    file='special.bin'
    models='bfinject rcbandit rcbaron rcraider rcgoblin chopper airtrain deaddodo'.split()
with (sd/file).open('wb') as out:
    out.write(b'VCG1'+st.pack('<I',len(models))+bytes(504))
    for index,name in enumerate(models):
        cl=sub(asset(name+'.dff'),16);fr=sub(cl,14)
        names=[string(sub(x,0x253f2fe)) for k,x in chunks(fr) if k==3]
        lod=('chassis_hi',) if name in ('rcbaron','chopper') else ('chassis_vlo','boat_vlo')
        j=next(j for i,j in [st.unpack_from('<II',sub(x,1)) for t,x in chunks(cl) if t==20] if names[i] in lod)
        v,uv,faces,mats=mesh(name,j)
        wheels=[st.unpack_from('<3f',sub(fr,1),4+i*56+36) for i,s in enumerate(names) if s.startswith('wheel')]
        r=rows[name];scale=(float(r[-1]) or 1) if r[3] not in ('plane','heli') else 1
        floor=min((p[2] for p in wheels),default=0)-scale*.5
        model={254:0,253:1,237:2,255:3}.get(int(r[-2]),1)
        h,n,drive,boost=handling.convert(name)
        if file!='garage.bin':
            if file=='special.bin':
                if index>=2:wheels=[];floor=min(p[2] for p in v)
            elif index<6:
                # Resolve local transforms of the low-detail chassis and both axles.
                def world(i,p):
                    while i>0:
                        *a,i=st.unpack_from('<12fi',sub(fr,1),4+i*56)
                        p=tuple(sum(a[3*j+k]*p[j] for j in range(3))+a[9+k] for k in range(3))
                    return p
                v=[world(names.index('chassis_vlo'),p) for p in v]
                wheels=[world(i,(0,0,0)) for i,s in enumerate(names) if 'wheel' in s]
                floor=min(p[2] for p in wheels)-scale*.5
            else:
                wheels=[];floor=-.35 if index<16 else min(p[2] for p in v)
            if len(faces)>220:
                def area(f):
                    a,b,_,c=f
                    x,y,z=[j-i for i,j in zip(v[a],v[b])]
                    u,w,t=[j-i for i,j in zip(v[a],v[c])]
                    return (x*w-y*u)**2+(x*t-z*u)**2+(y*t-z*w)**2
                faces=sorted(faces,key=area,reverse=True)[:240-2*len(mats)]
            print(name,len(faces),n,drive,round(h[8],2),[tuple(round(q,2) for q in p) for p in wheels])
        assert 1<=n<=6 and drive in 'FR4' and len(wheels) in (0,2,4,6)
        record=st.pack('<15f3iif',*h,n,ord(drive),boost,model,scale)
        record+=b''.join(st.pack('<fff',x,y,z-floor) for x,y,z in wheels).ljust(72,b'\0')
        record+=st.pack('<12sHHI',name.upper().encode(),len(faces),len(mats),int(r[0]))
        assert len(record)==172
        data=bytearray();flags=[]
        geom=[g for t,g in chunks(sub(cl,26)) if t==15][j]
        for t,b in chunks(sub(geom,8)):
            if t!=7:continue
            col=sub(b,1)[4:7];key=string(sub(sub(b,6),2))
            im=textures(name,8).get(key) or textures('generic',8).get(key)
            flags.append(128 if col in (b'\x3c\xff\x00',b'\xff\x00\xaf') else 0)
            data+=indexed(im or Image.new('RGBA',(8,8),tuple(col)+(255,)))
        for b,a,m,c in faces:
            data.extend([m|flags[m],245])
            for i in (a,b,c):
                x,y,z=v[i];data+=st.pack('<5h',*(round(64*t) if abs(t)<500 else 0 for t in (x,y,z-floor,*uv[i])))
        assert len(data)==64*len(mats)+32*len(faces) and len(data)<=7680,name
        out.write(record.ljust(512,b'\0'));out.write(data.ljust(7680,b'\0'))
print(len(models),'extra vehicles', (sd/file).stat().st_size)
print(' '.join(f'{i+1}:{s}' for i,s in enumerate(models)))
