"""Convert the five PC handling records in the same order as actors.py."""
from pcmodels import root,Path,math

ide={}
for row in (root/'data/default.ide').read_text('latin1').splitlines():
    f=[s.strip() for s in row.split(',')]
    if len(f)>4 and f[3] in ('car','bike','boat','heli','plane'):ide[f[1].lower()]=f[4]
cfg={a[0]:a for row in (root/'data/handling.cfg').read_text('latin1').splitlines()
     if (a:=row.split()) and len(a)>=33 and not a[0].startswith(';')}
def convert(name):
    f=cfg[ide[name]]
    mass,width,length,height=map(float,f[1:5])
    accel=.4*float(f[14])
    # reVC HandlingMgr::ConvertDataToGameUnits, 50 physics steps per second.
    v=float(f[13])/180
    drag=.5*width*height/mass
    while v>0:
        v-=.01
        if v*(1-1/(1+drag*v*v))<=accel/15000:break
    params=[mass,width,length,float(f[6]),float(f[7]),*map(float,f[9:12]),
            v*60,accel,float(f[17]),float(f[18]),math.radians(float(f[20])),drag/50,
            (width**2+length**2)/12]
    return params,int(f[12]),f[15],int(f[30],16)&3
if __name__=='__main__':
    lines=['// handling.cfg via default.ide; metres, seconds, radians.']
    for name in 'admiral oceanic sentinel infernus spand'.split():
        params,n,drive,boost=convert(name)
        lines.append('{'+','.join(f'{x:.9f}f' for x in params)+f",{n},'{drive}',{boost}"+'}, // '+name)
    Path(__file__).with_name('main').joinpath('handling.inc').write_text('\n'.join(lines)+'\n')
