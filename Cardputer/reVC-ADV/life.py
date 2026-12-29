"""VCL1. Derive pedestrian motion groups, stats and player clips from the local game."""
from pcmodels import *
import poses, ctypes as ct, subprocess, contextlib, io, tempfile, zlib
from poses import np
exec(Path(__file__).with_name('actors.py').read_text(encoding='utf8').split("if __name__!=")[0])
base=Path(os.environ['TEMP'])/'opencode'
models=re.findall(r'^(\w+)=\d+,',Path('main/crowd.inc').read_text(),re.M)
assert len(models)==132
ideRows={r[1]:r for r in defaults if len(r)>5 and r[4].startswith('stat_')}
stats={r[0].lower():[float(t) for t in r[1:10]] for l in (root/'data/pedstats.dat').read_text('latin1').splitlines()
       if (r:=l.split()) and r[0].startswith('STAT_')}
player=[('WALK_start',4),('Run_stop',8),('Run_stopR',8),('walk_back',12),('run_back',12),
        ('sprint_civi',12),('IDLE_tired',8),('IDLE_time',16),('FIGHTjab',8),('FIGHTLhook',8),
        ('FIGHTIDLE',8),('IDLE_armed',8),('WALK_armed',12),('run_armed',12),('run_1armed',8),
        ('IDLE_ROCKET',4),('WALK_rocket',6),('run_rocket',6)]
assert sum(n for _,n in player)==160
walk=dict(man='WALK_civi',gang1='WALK_gang1',gang2='WALK_gang2',fatman='WALK_fat',oldfatman='WALK_fatold',
          shuffle='WALK_shuffle',oldman='WALK_old',jogger='JOG_maleA',woman='WOMAN_walknorm',
          shopping='WOMAN_walkshop',busywoman='WOMAN_walkbusy',sexywoman='WOMAN_walksexy',fatwoman='WALK_fat',
          oldwoman='WOMAN_walkold',jogwoman='JOG_maleB',skate='JOG_maleA')
def profile(name):
    if name in ideRows:return ideRows[name][4:6]
    female=name in ('igmerc2','igmerc','igcandy')
    return ('stat_street_girl','woman') if female else ('stat_street_guy','man')
def traits(name):
    key,g=profile(name)
    flee,turn,fear,temper,law,_,attack,defence,flags=stats[key]
    return bytes(round(x) for x in (flee,turn*10,fear,temper,law,attack*32,defence*32,flags))
def clips(name):
    _,g=profile(name)
    female='woman' in g or g=='shopping'
    run='woman_run' if female else 'run_gang1' if g.startswith('gang') else 'run_fatold' if g=='oldfatman' else 'run_civi'
    panic='woman_run' if g=='shopping' else 'woman_runpanic' if female or 'fat' in g else 'sprint_panic'
    return [(walk[g],8),('woman_idlestance' if female else 'IDLE_stance',4),(run,8),(panic,8),
            ('HIT_chest',4),('IDLE_chat',6),('cower',4),('roadcross',4),('FIGHTpunch',6),
            ('EV_step',4),('ARRESTgun',4),('getup',4)]
def frames(tag,count,hands=None):
    with contextlib.redirect_stdout(io.StringIO()):
        return list(poses.clip(tag.encode(),count,hands,poses.tracksFor(b'IDLE_stance')))
def build():
    folder=Path(__file__).parent
    with tempfile.TemporaryDirectory(dir=base) as tmp:
        lib=Path(tmp)/'life.dll'
        subprocess.run([base/'cru-zig/ziglang/zig.exe','c++','-std=c++20','-O3','-shared','-o',lib,'lifesprite.cpp'],check=True)
        native=ct.CDLL(str(lib))
        bake=native.bake
        bake.argtypes=[ct.c_char_p,ct.c_int,ct.c_void_p,ct.c_void_p,ct.c_int,ct.c_char_p,ct.c_char_p,ct.c_void_p]
        target=sd/'life.tmp'
        with target.open('wb') as out:
            table=b''.join(map(traits,models))
            out.write(st.pack('<4s6I',b'VCL1',132,64,160,34605056,51644416,zlib.crc32(table)).ljust(512,b'\0'))
            out.write(table.ljust(1536,b'\0'))
            # Player mesh is still bound at import. Bake it before skinMesh mutates the skeleton.
            out.seek(34605056)
            for i,name in enumerate(['','player2','player3']+'igbuddy igcandy igken ighlary igjezz igphil igsonny igmerc igdick igdiaz'.split()):
                if i:skinMesh(name)
                for tag,n in player:
                    hands=[]
                    for j,data in enumerate(frames(tag,n,hands)):
                        mat=np.rint(hands[j]*4096).astype('<i2').tobytes()
                        assert len(data)<=7764 and len(mat)==24
                        out.write((mat+data).ljust(8192,b'\0'))
            assert out.tell()==51644416
            out.seek(2048)
            dest=ct.create_string_buffer(4096)
            for i,name in enumerate(models):
                n,uv,faces=skinMesh(name)
                uv=np.asarray(uv,dtype='<f4');faces=np.asarray(faces,dtype='<u2')
                tex=next(iter(textures(name,128).values())).convert('RGB').quantize(15)
                col=tex.getpalette()+[0]*45
                palette=b''.join(st.pack('>H',(col[j]>>3)<<11|(col[j+1]>>2)<<5|(col[j+2]>>3)) for j in range(0,45,3))
                pixels=tex.tobytes()
                for tag,count in clips(name):
                    for data in frames(tag,count):
                        result=bake(data,n,uv.ctypes.data,faces.ctypes.data,len(faces),pixels,palette,dest)
                        assert not result,(name,tag,result)
                        out.write(dest.raw)
                assert out.tell()==2048+(i+1)*262144
                if not i%20:print(i,name,flush=True)
            assert out.tell()==34605056
        import _ctypes
        _ctypes.FreeLibrary(native._handle)
        target.replace(sd/'life.bin')
        print('VCL1',target.with_suffix('.bin').stat().st_size,'CRC32 %08x'%zlib.crc32((sd/'life.bin').read_bytes()))
if __name__=='__main__':build()
