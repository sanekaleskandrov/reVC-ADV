"""VMP1: stream additional poses, wheels, close paint, and a compact road graph."""
from pcmodels import *
import poses, collections
exec(Path(__file__).with_name('actors.py').read_text(encoding='utf8').split("if __name__!=")[0])
main=Path(__file__).parent/'main'
source=(main/'cars.inc').read_text()
def numbers(tag):
    return [list(map(int,re.findall(r'-?\d+',l))) for l in source.split(tag+'={')[1].split('};')[0].splitlines() if l]

def roads():
    data=(sd/'graph.bin').read_bytes()
    nodes=list(st.iter_unpack('<hhhH',data[:9642*8]))
    edges=st.unpack_from('<20350H',data,9642*8)
    graph={i:set(edges[n[3]&32767:nodes[i+1][3]&32767]) for i,n in enumerate(nodes[:3351])}
    # Only the main street network; the other components include boat tracks.
    ids=[0];seen={0}
    for i in ids:
        for j in sorted(graph[i]-seen):ids.append(j);seen.add(j)
    assert len(ids)==2498
    points={i:np.array(nodes[i][:3])/8 for i in ids}
    # Contract short, nearly straight sections, retaining every junction and bend.
    for i in ids:
        if len(graph[i])!=2:continue
        a,b=sorted(graph[i])
        delta=points[b]-points[a]
        if np.linalg.norm(delta)>53 or b in graph[a]:continue
        if np.linalg.norm(points[i]-points[a])+np.linalg.norm(points[i]-points[b])>np.linalg.norm(delta)+.52:continue
        for u,v in [(a,b),(b,a)]:graph[u].remove(i);graph[u].add(v)
        del points[i]
    index={k:i for i,k in enumerate(points)}
    assert 0<len(index)<=1800
    out=bytearray()
    for i,p in points.items():
        links=[index[j] for j in sorted(graph[i])]
        out+=st.pack('<hh4H',round(p[0]),round(p[1]),*(links+[65535]*(4-len(links))))
    print('Road nodes:',len(index))
    return out

def cars(f):
    wheels=numbers('wheelFaces[]')
    assert len(wheels)==440
    for i in range(4):
        for face in wheels[110*i:110*(i+1)]:f.write(st.pack('<BB15h',*face))
        f.write(bytes(64))
    atlas=numbers('paintTextures[][544]')
    body=(sd/'cars.bin').read_bytes()
    for i in range(5):
        items=[body[j:j+32] for j in range(i*35200,(i+1)*35200,32)]
        def rank(face):
            v=np.frombuffer(face,'<i2',offset=2).reshape(3,5)[:,:3].astype(float)
            n=np.abs(np.cross(v[1]-v[0],v[2]-v[0]))
            # Chase camera: prioritize upper panels, rear trim and glazing.
            return (n[1]+.55*n[2]+.12*n[0])*(4 if v[:,1].mean()<-74 else 1)*(1 if v[:,2].mean()>19 else .2)
        panels=sorted(items,key=rank,reverse=True)[:240]
        counts=collections.Counter(a[0]&127 for a in items)
        for a in panels:counts[a[0]&127]+=10
        ids=[j for j,_ in counts.most_common(4)]
        assert len(ids)==4
        f.write((bytes(ids)+b''.join(bytes(atlas[j]) for j in ids)).ljust(2560,b'\0'))
        f.write(b''.join(panels))

def build():
    graph=roads()
    with (sd/'motion.bin').open('wb') as f:
        f.write(st.pack('<4sI',b'VMP1',len(graph)//12).ljust(512,b'\0'))
        cars(f)
        assert f.tell()==66048
        f.write(graph.ljust(22016,b'\0'))
        assert f.tell()==88064
        outfits=['','player2','player3']+'igbuddy igcandy igken ighlary igjezz igphil igsonny igmerc igdick igdiaz'.split()
        for name in outfits:
            if name:skinMesh(name)
            for anim,n in [(b'KO_skid_back',12),(b'HIT_chest',7),(b'JUMP_land',5)]:
                for frame in poses.clip(anim,n):
                    assert len(frame)<=8192
                    f.write(frame.ljust(8192,b'\0'))
        assert f.tell()==2643968
        crowd=re.findall(r'^(\w+)=\d+,',(main/'crowd.inc').read_text(),re.M)
        assert len(crowd)==132
        for name in crowd:npc(name,f,fall=True)
        assert f.tell()==4265984
        print('Packed motion',f.tell())
if __name__=='__main__':build()
