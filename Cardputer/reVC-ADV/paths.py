"""Bake detached path groups using Potato's external-node matching rules."""
from pathlib import Path
from collections import defaultdict
import sys,struct
root=Path(sys.argv[1]) if len(sys.argv)>1 else Path('G:/GTA - Vice City')
lines=(root/'data/maps/paths.ipl').read_text('latin1').splitlines()
lines=lines[lines.index('path')+1:]
groups=[[],[]]
for i in range(0,len(lines),13):
    if lines[i].strip()=='end':break
    typ,owner=map(int,lines[i].split(','))
    assert owner==-1
    groups[int(typ==0)].append([list(map(float,row.split(','))) for row in lines[i+1:i+13]])
nodes=[]
links=defaultdict(set)
def connect(a,b):
    if a!=b:links[a].add(b);links[b].add(a)
for kind,tiles in enumerate(groups):
    pending=[]
    start=len(nodes)
    for tile in tiles:
        ids={}
        for i,row in enumerate(tile):
            if row[0]==2:
                ids[i]=len(nodes)
                nodes.append((*[int(r/2) for r in row[3:6]],int(row[10])&1))
        for i,row in enumerate(tile):
            dest=int(row[1])
            if row[0]==2 and dest in ids:connect(ids[i],ids[dest])
            if row[0]!=1:continue
            if dest<0:dest=next(j for j in ids if tile[j][1]==i)
            a=ids[dest]
            x,y=row[3:5]
            best,dist=None,16
            for idx,(u,v,b) in enumerate(pending):
                d=max(abs(x-u),abs(y-v))
                if d<dist:best,dist=idx,d
            if best is None:pending.append((x,y,a))
            else:connect(a,pending.pop(best)[2])
    if not kind:cars=len(nodes)
    print(('vehicles','pedestrians')[kind],len(nodes)-start,'unpaired connectors',len(pending))
edges=[];rows=bytearray()
with (Path(__file__).parent/'main/graph.inc').open('w') as f:
    for i,(x,y,z,off) in enumerate(nodes):
        assert len(edges)<32768
        rows.extend(struct.pack('<hhhH',x,y,z,len(edges)+off*32768))
        edges.extend(sorted(links[i]))
    print('constexpr int carNodes=%d,nodeCount=%d,edgeCount=%d;'%(cars,len(nodes),len(edges)),file=f)
rows.extend(struct.pack('<%dH'%len(edges),*edges))
rows.extend(bytes(-len(rows)%512))
(Path(__file__).parent/'SD/VC/graph.bin').write_bytes(rows)
print('nodes',len(nodes),'directed connections',len(edges))
path=(root/'data/paths/spath0.dat').read_text('latin1').split()
assert len(path)==1+3*int(path[0])
with (Path(__file__).parent/'main/graph.inc').open('a') as f:
    print('constexpr float spath[][3]={',file=f)
    for i in range(1,len(path),3):
        print('{'+','.join('%.6ff'%float(x) for x in path[i:i+3])+'},',file=f)
    print('};',file=f)
