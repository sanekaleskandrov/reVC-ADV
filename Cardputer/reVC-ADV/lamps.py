"""Use the same DFF reference frame and wheel contact plane as fleet.py."""
from pcmodels import *

models='admiral oceanic sentinel infernus spand'.split()
for pack,count in [('garage',71),('extra',6)]:
    data=(sd/(pack+'.bin')).read_bytes()
    for i in range(count):
        offset=664+8192*i
        models.append(string(data[offset:offset+12]))
rows={r[1]:r for line in (root/'data/default.ide').read_text('latin1').splitlines()
      if len(r:=[s.strip().lower() for s in line.split(',')])>5 and r[3] in ('car','bike')}
with (sd.parent.parent/'main/lamps.inc').open('w') as f:
    print('constexpr struct Lamp{int16 x,y,z;} lamps[][2]={',file=f)
    count=0
    for name in models:
        fr=sub(sub(asset(name+'.dff'),16),14)
        names=[string(sub(x,0x253f2fe)) for k,x in chunks(fr) if k==3]
        def world(i):
            p=(0,0,0)
            while i>0:
                *a,i=st.unpack_from('<12fi',sub(fr,1),4+i*56)
                p=tuple(sum(a[3*j+k]*p[j] for j in range(3))+a[9+k] for k in range(3))
            return p
        scale=float(rows[name][-1]) or 1
        floor=min((world(i)[2] for i,s in enumerate(names) if s.startswith('wheel')),default=0)-scale*.5
        values=[]
        for mount in ['headlights','taillights']:
            if mount in names:
                x,y,z=world(names.index(mount))
                values.append('{%d,%d,%d}'%(round(abs(x)*64),round(y*64),round((z-floor)*64)))
                count+=1
            else:values.append('{}')
        print('{'+','.join(values)+'}, // '+name,file=f)
    print('};',file=f)
print(len(models),'vehicles,',count,'lamp mounts')
