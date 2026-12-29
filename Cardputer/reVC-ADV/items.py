"""Use locations from the initial SCM script, adjusting inaccessible pickups to street level."""
import math
from pathlib import Path
exec(Path(__file__).with_name('chapters.py').read_text(encoding='utf8').split("b=(sd/'main.scm')")[0])
items=subprocess.check_output([tmp/'revc-test.exe','pickups'],cwd=base).decode().splitlines()
adjust=[]
for line in items:
    if not line.startswith('ITEM '):continue
    _,n,k,model,x,y,z,*_=line.split()
    if k=='-2':continue
    x,y,z=map(float,(x,y,z))
    pt=grid.snap(pos(math.floor(x),math.floor(y)))
    assert pt>=0
    u,v=xy(pt)
    w=int(height.flat[pt])
    if math.hypot(u+.5-x,v+.5-y)>1 or abs((w-32)*.25-z)>2.8:
        adjust.append((int(n),w,u,v))
assert 60<len(adjust)<130
b=(sd/'main.scm').read_bytes()
prices=[]
for m in re.finditer(rb'\x18\x05(?:\x02..){3}\x02(..)([A-Z_]{3,8})',b,re.S):
    if m.start()<700000:continue
    off=st.unpack('<H',m[1])[0]
    def value(addr):
        j=re.search(rb'\x04\x00\x02'+re.escape(st.pack('<H',addr))+rb'(?:\x05(.{2})|\x01(.{4}))',b[:45000],re.S)
        return int.from_bytes(j[1] or j[2],'little',signed=True) if j else 0
    prices.append((value(off),value(off+(12 if m[2]==b'STRP_L' else 4))))
assert len(prices)==8 and all(p>0 for p,_ in prices)
with (base/'main/items.inc').open('w') as f:
    print('constexpr struct StreetItem{uint8_t id,h;int16 x,y;} movedItems[]={',file=f)
    for row in adjust:print('{%d,%d,%d,%d},'%row,file=f)
    print('};\nconstexpr int businesses[][2]={'+','.join('{%d,%d}'%r for r in prices)+'};',file=f)
print(len(adjust),'adjustments',prices)
models=[175,197,135,141,213]
for name,n in [('garage',71),('extra',23),('special',8)]:
    data=(sd/(name+'.bin')).read_bytes()
    models.extend(st.unpack_from('<i',data,512+8192*i+168)[0] for i in range(n))
park=[]
for line in items:
    if not line.startswith('GEN '):continue
    _,model,active,x,y,z,heading=line.split()
    x,y,z,heading=map(float,(x,y,z,heading))
    if model=='-1':m=255
    elif int(model) in models:m=models.index(int(model))
    else:continue
    if 82<=m<92 or m==98:
        z=6
    else:
        t=grid.snap(pos(math.floor(x),math.floor(y)))
        u,v=xy(t)
        if math.hypot(u-x,v-y)>35:continue
        x,y,z=u+.5,v+.5,(int(height.flat[t])-32)*.25
    park.append((round(x*4),round(y*4),round(z*4),round(-heading*256/360)%256,m,active=='0'))
with (base/'main/parked.inc').open('w') as f:
    print('constexpr struct Parking{int16 x,y,z;uint8_t heading,model,locked;} parking[]={',file=f)
    for row in park:print('{%d,%d,%d,%d,%d,%d},'%row,file=f)
    print('};',file=f)
print(len(park),'SCM parking places')
