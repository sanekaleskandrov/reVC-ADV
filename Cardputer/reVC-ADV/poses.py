"""Bake a few key poses from the PC IFP onto the supplied skinned player mesh."""
import struct,sys,os
from pathlib import Path
sys.path.insert(0,os.environ.get('TEMP','')+'/opencode/vc-tools')
import numpy as np
sd=Path(__file__).parent/'SD/VC'
d=(sd/'player.dff').read_bytes()
anim=Path(sys.argv[1] if __name__=='__main__' and len(sys.argv)>1 else os.environ.get('VC_GAME','G:/GTA - Vice City')+'/anim/ped.ifp').read_bytes()
def array(at,n,t='<f4'):return np.frombuffer(d,t,n,at)
def u32(buf,p):return struct.unpack_from('<I',buf,p)[0]
skin=array(61409,1153*4,'u1').reshape(-1,4)
w=array(61409+1153*4,1153*4).reshape(-1,4)
verts=np.column_stack([array(23309,1153*3).reshape(-1,3),np.ones(1153)])
parents=[];bind=[];ids=[]
off=1464
for i in range(25):
    p=64+i*56
    r=np.eye(4);r[:3,:]=array(p,12).reshape(4,3).T
    parents.append(int(array(p+48,1,'<i4')[0]));bind.append(r)
    size=u32(d,off+4)+12
    j=d.index(b'\x1e\x01\0\0',off,off+size)
    ids.append(u32(d,j+16))
    off+=size
mapping={u32(d,1576+i*12):u32(d,1580+i*12) for i in range(24)}
inv=np.stack([array(84473+i*68,16).reshape(4,4).T for i in range(24)]).copy()
inv[:,3,:]=[0,0,0,1]
def rot(q):
    x,y,z,w=q/np.linalg.norm(q)
    return np.array([[1-2*(y*y+z*z),2*(x*y-z*w),2*(x*z+y*w)],
                     [2*(x*y+z*w),1-2*(x*x+z*z),2*(y*z-x*w)],
                     [2*(x*z-y*w),2*(y*z+x*w),1-2*(x*x+y*y)]]).T
# Older IFP nodes use two hierarchy links instead of an HAnim ID.
boneNames={b'root':0,b'pelvis':1,b'spine':2,b'spine1':3,b'neck':4,b'head':5}
for side,arm,leg in [(b'r ',21,51),(b'l ',31,41)]:
    for j,key in enumerate((b'clavicle',b'upperarm',b'forearm',b'hand',b'finger')):
        boneNames[side+key]=arm+j
    for j,key in enumerate((b'thigh',b'calf',b'foot')):
        boneNames[side+key]=leg+j
def tracksFor(name):
    p=anim.index(name+b'\0')
    p=anim.index(b'DGAN',p)
    count=u32(anim,p+16)
    p+=24
    tracks={}
    for j in range(count):
        assert anim[p:p+4]==b'CPAN'
        q=p+16+u32(anim,p+12)
        if q-p==64:
            label=anim[p+16:p+44].partition(b'\0')[0].lower().removeprefix(b'bip01 ').replace(b'fingers',b'finger')
            bone=boneNames[label]
        else:bone=u32(anim,q-4)
        size={b'KRT0':8,b'KRTS':11,b'KR00':5}[anim[q:q+4]]
        data=np.frombuffer(anim,'<f4',u32(anim,q+4)//4,q+8).reshape(-1,size)
        if len(data):tracks[bone]=data
        p+=8+u32(anim,p+4)
    return tracks
def clip(name,n,hands=None,base=None):
    tracks=tracksFor(name)
    duration=max(t[-1,-1] for t in tracks.values())
    if base:
        for bone,t in base.items():
            if bone not in tracks:tracks[bone]=t[:1]
    print(name,len(tracks),duration)
    for frame in range(n):
        pose=[np.eye(4)]
        matrices=np.zeros_like(inv)
        for i in range(1,25):
            local=bind[i].copy()
            if ids[i] in tracks:
                seq=tracks[ids[i]]
                now=duration*frame/n
                k=min(len(seq)-1,np.searchsorted(seq[:,-1],now))
                lo,hi=seq[max(k-1,0)],seq[k]
                t=max(0,min(1,(now-lo[-1])/max(.000001,hi[-1]-lo[-1])))
                local[:3,:3]=rot(lo[:4]*(1-t)+hi[:4]*t*(-1 if lo[:4]@hi[:4]<0 else 1))
                if i==1 and len(lo)>=8:local[:3,3]=[0,0,lo[6]*(1-t)+hi[6]*t]
            pose.append(pose[parents[i]]@local)
            matrices[mapping[ids[i]]]=pose[i]@inv[mapping[ids[i]]]
        xyz=np.einsum('nkij,nj,nk->ni',matrices[skin],verts,w)[:,:3]
        floor=xyz[:,2].min()
        xyz[:,2]-=floor
        if hands is not None:
            hand=pose[ids.index(24)][:3].copy()
            hand[2,3]-=floor
            hands.append(hand)
        if not frame:print(np.round(xyz.min(0),3),np.round(xyz.max(0),3))
        assert np.isfinite(xyz).all() and np.abs(xyz).max()<3
        yield np.round(xyz*4096).astype('<i2').tobytes()
if __name__=='__main__':
    with (sd/'poses.bin').open('wb') as out:
        for name in (b'IDLE_stance',b'WALK_player',b'run_player',b'FIGHTpunch'):
            out.writelines(clip(name,16))
