"""Check walking access between the early mission targets and prepare radar hints."""
from pathlib import Path
import struct as st,heapq,math
root=Path(__file__).parent
b=(root/'SD/VC/city.bin').read_bytes()
offsets=st.unpack_from('<4097I',b,4)
for i,(a,z) in enumerate(zip(offsets,offsets[1:])):
    if a==z:continue
    n,t=st.unpack_from('<HH',b,a)
    assert n<=1152 and t<=48 and z-a==8196+160*t+384*min(t,24)+32*n
assert offsets[-1]==len(b)
def height(x,y):
    cell=(x+2048)//64+64*((y+2048)//64)
    if not 0<=cell<4096 or offsets[cell]==offsets[cell+1]:return 0
    return b[offsets[cell]+4+(y&63)*64+(x&63)]
def route(start,finish):
    assert height(*start) and height(*finish),(start,finish)
    queue=[(0,0,start)]
    best={start:0}
    prev={}
    while queue:
        _,d,p=heapq.heappop(queue)
        if p==finish:break
        if d!=best[p]:continue
        x,y=p;z=height(x,y)
        for i,j in [(x-1,y),(x+1,y),(x,y-1),(x,y+1)]:
            h=height(i,j)
            if not h or abs(z-h)>2:continue
            cost=d+1+abs(z-h)*.75
            if cost>=best.get((i,j),1e8):continue
            best[i,j]=cost;prev[i,j]=p
            heapq.heappush(queue,(cost+abs(i-finish[0])+abs(j-finish[1]),cost,(i,j)))
    if finish not in best:raise ValueError((finish,len(best),min(best,key=lambda q:math.dist(q,finish))))
    steps=[finish]
    while steps[-1]!=start:steps.append(prev[steps[-1]])
    print(start,finish,len(steps))
    return steps[::-1]
targets=[(83,-850),(225,-1278),(119,-827),(95,-1136),(-237,-1361),(101,-1480)]
targets.extend([(119,-827),(491,-78),(433,-576),(433,-576),(431,-656),(-54,-1483),(242,-1282),
                (119,-827),(113,-825),(189,-1033),(536,217),(119,-827),(95,-1136),(299,-315),(312,-301)])
targets.extend([(-247,-1361),(476,30),(474,29),(327,429),(-247,-1361),(6,-938),(41,-898),(41,-898),
                (-246,-1361),(-247,-1361),(170,-1194),(457,-513),(456,-504),(456,-504),(465,-431),
                (465,-431),(462,-489)])
paths=[route(a,b) for a,b in zip(targets,targets[1:])]
workers=[(299,-315),(304,-317),(302,-319),(301,-317),(299,-319)]
vans=[workers[-1],(286,-303),(312,-305),(312,-301)]
for i,points in [(18,workers),(19,vans)]:
    paths[i]=paths[i][:-1] if i==18 else []
    for a,z in zip(points,points[1:]):paths[i].extend(route(a,z))
with (root/'main/routes.inc').open('w') as f:
    print('constexpr int16 routes[][2]={',file=f)
    off=[0]
    for path in paths:
        simple=[p for i,p in enumerate(path) if i%10==0 or i==len(path)-1]
        for x,y in simple:print('{%d,%d},'%(x,y),file=f)
        off.append(off[-1]+len(simple))
    print('};\nconstexpr int routeStart[]={'+','.join(map(str,off))+'};',file=f)
with (root/'routes.test').open('wb') as f:
    for path in paths:
        f.write(st.pack('<I',len(path)))
        for p in path:f.write(st.pack('<hh',*p))
