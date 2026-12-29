"""Bake PC IFP action frames and sample each held model in right-hand space."""
from pcmodels import *
import poses
import numpy as np
exec(Path(__file__).with_name('actors.py').read_text(encoding='utf8').split("if __name__!=")[0])
ped=poses.anim
names=['','player2','player3']+'igbuddy igcandy igken ighlary igjezz igphil igsonny igmerc igdick igdiaz'.split()
clips=[
    ('ped','JUMP_glide'),('ped','FIGHTkick'),('knife','WEAPON_knife_1'),('baseball','WEAPON_bat_h'),
    ('chainsaw','WEAPON_csaw'),('grenade','WEAPON_throw'),('python','python_fire'),('uzi','UZI_fire'),
    ('shotgun','shotgun_fire'),('rifle','RIFLE_fire'),('m60','M60_fire'),('flame','FLAME_fire'),
    ('rifle','RIFLE_load'),('python','python_reload'),('rifle','RIFLE_crouchfire'),('ped','WEAPON_crouch')]
def model(i):
    name=re.search('^'+str(258+i)+', ([^,]+)',(root/'data/default.ide').read_text('latin1'),re.M)[1].lower()
    vertices,uv,faces,mats=mesh(name)
    xyz=np.array(vertices)
    tex=textures(name,32)
    # Allocate more samples to the bigger surfaces; keep one per 2 cm voxel.
    faces=np.array(faces)
    tri=faces[:,[1,0,3]]
    a,b,c=xyz[tri].transpose(1,0,2)
    area=np.linalg.norm(np.cross(b-a,c-a),axis=1)
    rng=np.random.default_rng(i)
    j=rng.choice(len(tri),8192,p=area/area.sum())
    w=rng.dirichlet([1,1,1],len(j))
    v=np.einsum('ijk,ij->ik',xyz[tri[j]],w)
    t=np.einsum('ijk,ij->ik',np.array(uv)[tri[j]],w)
    seen=set();points=bytearray()
    for (x,y,z),(u,v),m in zip(np.rint(v*64).astype(int),t,faces[j,2]):
        if (x,y,z) in seen:continue
        seen.add((x,y,z))
        im=tex.get(mats[m])
        r,g,b,a=im.getpixel((int(32*u)%32,int(32*v)%32)) if im else (108,110,115,255)
        if a<64:continue
        points+=st.pack('<bbbB',x,y,z,rgb(r,g,b))
        if len(points)>=1024:break
    assert len(points)>0
    return points.ljust(1024,b'\0')
hands=[]
with (sd/'action.bin').open('wb') as out:
    out.write(st.pack('<4sIII',b'VCA2',len(names),len(clips),8192).ljust(512,b'\0'))
    for i in range(1,33):out.write(model(i))
    for i,name in enumerate(names):
        if i:skinMesh(name)
        poses.anim=ped
        ref=poses.clip(b'IDLE_stance',16)
        next(ref)
        neutral=ref.gi_frame.f_locals['tracks']
        if not i:
            for anim in (b'IDLE_stance',b'WALK_player',b'run_player',b'FIGHTpunch'):
                list(poses.clip(anim,16,hands))
        for file,anim in clips:
            poses.anim=ped if file=='ped' else asset(file+'.ifp')
            for data in poses.clip(anim.encode(),8,None if i else hands,neutral):
                assert len(data)<=8192
                out.write(data.ljust(8192,b'\0'))
assert len(hands)==192
with Path(__file__).with_name('main').joinpath('hands.inc').open('w') as f:
    print('constexpr int16 handPos[][12]={',file=f)
    for m in hands:
        print('{'+','.join(str(round(x*4096)) for x in m.flat)+'},',file=f)
    print('};',file=f)
print('Action bytes:',(sd/'action.bin').stat().st_size)
