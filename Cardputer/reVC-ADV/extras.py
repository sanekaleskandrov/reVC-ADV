"""Use the USJ, SHOPS, JUNKFUD and IMPORT records from the supplied game."""
from pathlib import Path
import zipfile,math
exec(Path(__file__).with_name('chapters.py').read_text(encoding='utf8').split('# Each tuple:')[0])
def street(x,y):
    p=grid.snap(pos(round(x),round(y)))
    assert p>=0
    return xy(p)
def xyz(code):
    return [st.unpack('<f',f)[0] for f in re.findall(rb'\x06(....)',code,re.S)]
def stores(code,op):
    return [street(*xyz(m[1])[:2]) for m in re.finditer(op+rb'\x00\x02\x08\x00((?:\x06....){3})',code,re.S)]
food=stores(b[179566:189245],b'\xf6')
shops=stores(b[196460:196460+4300],b'\xf5')
shops=list(dict.fromkeys(shops))
food=list(dict.fromkeys(food))
assert len(shops)==12 and len(food)==10
with zipfile.ZipFile(tmp/'potato-base.zip') as ar:
    garage=ar.read(next(k for k in ar.namelist() if k.endswith('/Garages.cpp'))).decode('latin1')
models=re.findall(r'MI_([A-Z0-9]+)',garage.split('const int32 gaCarsToCollectInCraigsGarages')[1].split('};')[0])
assert len(models)==24
names=['ADMIRAL','OCEANIC','SENTINEL','INFERNUS','SPAND']
for name in ['garage','extra','special']:
    data=(sd/(name+'.bin')).read_bytes()
    names.extend(data[i:i+12].split(b'\0')[0].decode() for i in range(664,len(data),8192))
usj=b[80053:87679]
jumps={}
for m in re.finditer(rb'\xf7\x00\x02\x08\x00((?:\x06....){6}).{9}\x04\x00\x02\x60\x0c\x04(.)((?:\x05\x00\x02..\x06....){6})',usj,re.S):
    x,y=xyz(m[1])[:2];u,v=xyz(m[3])[3:5]
    a,b0=street(x,y);c,d=street(u,v)
    angle=math.atan2(v-y,u-x)
    if math.hypot(a-c,b0-d)<12 or math.hypot(a-c,b0-d)>90:
        for step in (0,-1,1,-2,2,-3,3,4):
            th=angle+step*math.pi/4
            c,d=street(a+32*math.cos(th),b0+32*math.sin(th))
            if math.hypot(a-c,b0-d)>=15:break
    assert math.hypot(a-c,b0-d)>5
    jumps[m[2][0]]=a,b0,c,d
assert sorted(jumps)==list(range(1,37))
with (base/'main/extras.inc').open('w') as f:
    print('constexpr struct StreetPos{int16 x,y;} foodStops[]={',file=f)
    for x,y in food:print('{%d,%d},'%(x,y),file=f)
    print('},shopkeepers[]={',file=f)
    for x,y in shops:print('{%d,%d},'%(x,y),file=f)
    print('};\nconstexpr struct RampPoint{int16 x,y,u,v;} stuntJumps[]={',file=f)
    for i in sorted(jumps):print('{%d,%d,%d,%d},'%jumps[i],file=f)
    print('};\nconstexpr struct Delivery{int model;const char* name;} imports[]={',file=f)
    for name in models:print('{%d,"%s"},'%(names.index(name),name),file=f)
    print('};',file=f)
    print('constexpr StreetPos importBay={%d,%d};'%street(*xyz(b[141579:141594])[:2]),file=f)
    for name in ('IMPORT_REWARD','IMPORT_ALLCARS_REWARD'):
        print('constexpr int %s=%s;'%(name,re.search(r'#define '+name+r' \((\d+)\)',garage)[1]),file=f)
print(len(jumps),'jumps,',len(food),'food stops,',len(shops),'shopkeepers and',len(models),'imports')
