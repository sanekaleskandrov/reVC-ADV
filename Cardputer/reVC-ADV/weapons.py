from pcmodels import *
weapons={}
for row in (root/'data/weapon.dat').read_text('latin1').splitlines():
    f=row.split()
    if len(f)!=26 or f[1] not in ('MELEE','PROJECTILE','AREA_EFFECT','INSTANT_HIT'):continue
    ident=int(f[-4])
    if 259<=ident<=290 or ident==-1:weapons.setdefault(max(258,ident),f)
with (Path(__file__).parent/'main/weapons.inc').open('w') as out:
    print('constexpr struct Weapon{const char* name;float range;int damage,delay,clip;} weapons[]={',file=out)
    for i in range(258,291):
        f=weapons[i]
        print('{"%s",%sf,%s,%s,%s},'%(f[0].upper(),f[2],f[6],f[3],f[5]),file=out)
    print('};',file=out)
