"""Read side activity points and rules from this installation's SCM."""
from pathlib import Path
exec(Path(__file__).with_name('chapters.py').read_text(encoding='utf8').split('# Each tuple:')[0])
def script(i):
    return b[table[i]:table[i+1] if i<96 else len(b)]
def floats(i,offset,count):
    code=script(i)[offset:offset+count*30]
    assert re.fullmatch(rb'(?:[\x05\x07]\x00[\x02\x03]..\x06....)+',code,re.S)
    return [tuple(round(st.unpack_from('<f',code,j*30+10*k+6)[0]) for k in range(3)) for j in range(count)]
def street(x,y):
    k=grid.snap(pos(x,y))
    assert k>=0
    return (*xy(k),round((int(height.flat[k])-32)/4))
code=script(82)
amounts=[int.from_bytes(p[1] or p[2] or p[3],'little',signed=True)
         for p in re.finditer(rb'\x09\x01\x02\x08\x00(?:\x04(.)|\x05(..)|\x01(....))',code,re.S)]
assert len(amounts)>=12
trials=[]
for i,offset in enumerate([6130,7044,8018,9112,10746,12440]):
    n=code[offset-1]
    route=floats(82,offset,n+1)
    trials.append((route,-amounts[i],amounts[i+6]))
for i,offset,n in [(88,164,20),(89,133,19),(90,364,25),(91,741,5),(93,287,20),(94,101,51),(95,133,30)]:
    trials.append((floats(i,offset,n),0,100 if i>=93 else 200))
route=[(round(st.unpack('<f',p[1])[0]),round(st.unpack('<f',p[2])[0]),6)
       for p in re.finditer(rb'\x02\x08\x00\x06(....)\x06(....)\x06....\x06\x00\x00\xa0\x40\x06\x00\x00\xa0\x40',script(96),re.S)]
assert len(route)==26
marine={}
exec(Path(__file__).with_name('marine.py').read_text(encoding='utf8').split('routes={')[0],marine)
wet=marine['wet']
good=wet.copy()
for i in (-6,0,6):
    for j in (-6,0,6):good&=np.roll(wet,(i,j),(0,1))
good=good[::4,::4]
connected=np.zeros_like(good)
stack=[(377,130)] # South of the boatyard
while stack:
    i,j=stack.pop()
    if 0<i<1023 and 0<j<1023 and good[j,i] and not connected[j,i]:
        connected[j,i]=True
        stack.extend(((i+1,j),(i-1,j),(i,j-1),(i,j+1)))
y,x=np.nonzero(connected)
x=x*4-2048;y=y*4-2048
course=[]
for u,v,z in route:
    ix=np.argmin((x-u)**2+(y-v)**2)
    pt=int(x[ix]),int(y[ix])
    if not course:course.append(pt)
    else:
        import heapq,math
        begin=course[-1]
        parent={begin:None};cost={begin:0}
        todo=[(0,begin)]
        while todo:
            _,a=heapq.heappop(todo)
            if a==pt:break
            for dx,dy in ((4,0),(-4,0),(0,4),(0,-4)):
                q=a[0]+dx,a[1]+dy
                if not connected[(q[1]+2048)//4,(q[0]+2048)//4]:continue
                if cost.get(q,1e9)<=cost[a]+4:continue
                parent[q]=a;cost[q]=cost[a]+4
                heapq.heappush(todo,(cost[q]+math.dist(q,pt),q))
        tail=[pt]
        while tail[-1]!=begin:tail.append(parent[tail[-1]])
        while course[-1]!=pt:
            j=next(j for j,p in enumerate(tail) if marine['clear'](course[-1],p,3))
            assert j<len(tail)-1
            course.append(tail[j]);tail=tail[:j+1]
trials.append(([(x,y,6) for x,y in course],0,5000))
with (sd/'events.bin').open('wb') as out:
    for i,(route,fee,prize) in enumerate(trials):
        if i not in (10,12,13):route=[street(x,y) for x,y,z in route]
        assert 1<len(route)<=120 and 0<=fee<prize<=65535
        out.write(st.pack('<4sHHH',b'VCR1',len(route),fee,prize).ljust(512,b'\0'))
        out.write(b''.join(st.pack('<hhh',*p) for p in route).ljust(1024,b'\0'))
        print(i,len(route),route[0],fee,prize)
print('Trial points',sum(len(t[0]) for t in trials))
c=b[189245:196460]
locations=re.findall(rb'\x13\x02\x04\xc9\x04\x03\x06(....)\x06(....)\x06....',c,re.S)
assert len(locations)==35
with (base/'main/rampage.inc').open('w') as f:
    print('constexpr struct Frenzy{int16 x,y;uint8_t weapon,kind,goal;} rampages[]={',file=f)
    for i,(x,y) in enumerate(locations):
        x,y,_=street(*[round(st.unpack('<f',v)[0]) for v in (x,y)])
        p=c.index(b'\x84\x00\x02\xb4\x17\x02'+st.pack('<H',0x15f0+4*i))+8
        w=st.unpack_from('<H',c,p+6)[0]-258 if c[p]==174 else 0
        kind=2 if not w else 1 if c[p+14]==42 else 3 if i in (1,15,16,24) else 0
        goal=c[1126+7*i]
        assert 0<=w<=32 and 5<=goal<=50
        print('{%d,%d,%d,%d,%d},'%(x,y,w,kind,goal),file=f)
    print('};',file=f)
