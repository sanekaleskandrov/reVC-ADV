"""Verify boat routes against the water mask, including under-bridge passages."""
from pathlib import Path
import os,sys,struct as st,math,heapq
sys.path.append(str(Path(os.environ['TEMP'])/'opencode/vc-tools'))
import numpy as np
from pcmodels import root,sd
b=(sd/'city.bin').read_bytes()
height=np.zeros((4096,4096),np.uint8)
idx=st.unpack_from('<4097I',b,4)
for i,(a,z) in enumerate(zip(idx,idx[1:])):
    if z>a:
        x,y=i%64*64,i//64*64
        height[y:y+64,x:x+64]=np.frombuffer(b,'u1',4096,a+4).reshape(64,64)
mask=np.fromfile(root/'data/WATERPRO.DAT',np.uint8)[-16384:].reshape(128,128).T
water=np.roll(mask.repeat(32,0).repeat(32,1),-400,axis=1)==0
wet=water&(height<=58)
bridges=[(-610,-960,-370,-905),(-150,-490,-70,-420),(-575,0,-270,70),(293,25,345,74)]
for x,y,u,v in bridges:
    area=np.s_[2048+y:2048+v,2048+x:2048+u]
    wet[area]|=water[area]
def clear(a,b,w=4):
    n=2+int(math.dist(a,b)*2)
    x,y=np.linspace(a,b,n).round().astype(int).T+2048
    return all(wet[y+j,x+i].all() for i in (-w,0,w) for j in (-w,0,w))
def path(a,b):
    if clear(a,b):return [a,b]
    good=wet.copy()
    for i in (-5,0,5):
        for j in (-5,0,5):good&=np.roll(wet,(i,j),(0,1))
    heap=[(0,0,a)];dist={a:0};parent={}
    while heap:
        _,d,p=heapq.heappop(heap)
        if d>dist[p]:continue
        if math.dist(p,b)<22 and clear(p,b):break
        for i,j in [(0,4),(0,-4),(-4,0),(4,0),(4,4),(4,-4),(-4,4),(-4,-4)]:
            q=p[0]+i,p[1]+j
            if max(abs(q[0]),abs(q[1]))>1950 or not good[q[1]+2048,q[0]+2048]:continue
            cost=d+math.hypot(i,j)
            if cost>=dist.get(q,1e9):continue
            dist[q]=cost;parent[q]=p
            heapq.heappush(heap,(cost+math.dist(q,b),cost,q))
    else:raise ValueError((a,b,'no path',len(dist)))
    route=[b,p]
    while route[-1]!=a:route.append(parent[route[-1]])
    result=[a]
    while result[-1]!=b:
        j=next(j for j,p in enumerate(route) if clear(result[-1],p))
        assert j<len(route)-1
        result.append(route[j]);route=route[:j+1]
    return result
routes={52:[(-556,-1518),(-480,-1100),(-453,-813),(-378,-670)],
        55:[(-378,-670),(-229,-688),(-115,-540),(-125,-245),(-332,-85),(-345,498),(-297,640),(-45,701),(90,690),(178,614),(335,604)],
        122:[(-21,-655),(-96,-676),(-115,-519),(-117,-244),(-442,-128)],
        123:[(-442,-128),(-488,157),(-173,350)],124:[(-173,350),(-351,404),(-310,607),(-225,675),(-198,636)]}
with Path('main/marine.inc').open('w') as f:
    print('constexpr int16 bridges[][4]={'+','.join('{%d,%d,%d,%d}'%r for r in bridges)+'};',file=f)
    for stage,points in routes.items():
        route=points[:1]
        for a,b in zip(points,points[1:]):
            assert clear(a,a) and clear(b,b),(a,b,clear(a,a),clear(b,b))
            route+=path(a,b)[1:]
        print(stage,route)
        print('constexpr int16 sea%d[][2]={'%stage+','.join('{%d,%d}'%p for p in route)+'};',file=f)
