"""Short exterior adaptations. Read mission IDs, completion keys and payouts from this installation's SCM."""
from pathlib import Path
import re,struct as st,ctypes as ct,os,subprocess
import sys
sys.path.append(str(Path(os.environ['TEMP'])/'opencode/vc-tools'))
import numpy as np
base=Path(__file__).parent
sd=base/'SD/VC'
tmp=Path(os.environ['TEMP'])/'opencode'
dll=tmp/'vc-grid.dll'
if not dll.exists() or dll.stat().st_mtime<(base/'reachable.c').stat().st_mtime:
    subprocess.run([tmp/'cru-zig/ziglang/zig.exe','cc','-O3','-shared',base/'reachable.c','-o',dll],check=True)
grid=ct.CDLL(str(dll))
b=(sd/'city.bin').read_bytes()
height=np.zeros((4096,4096),np.uint8)
idx=st.unpack_from('<4097I',b,4)
for i,(a,z) in enumerate(zip(idx,idx[1:])):
    if z>a:
        x,y=i%64*64,i//64*64
        height[y:y+64,x:x+64]=np.frombuffer(b,'u1',4096,a+4).reshape(64,64)
def pos(x,y):return (y+2048)*4096+x+2048
def xy(k):return k%4096-2048,k//4096-2048
start=pos(462,-489)
print('Connected cells',grid.startGrid(ct.c_void_p(height.ctypes.data),start),flush=True)
b=(sd/'main.scm').read_bytes()
u=lambda i:st.unpack_from('<I',b,i)[0]
t=u(u(3)+3)
table=[u(t+20+4*j) for j in range(97)]
# Each tuple: mission index, title, then action and map anchor. Locations which
# depend on interiors or water are projected onto the nearest connected ground.
V=(-378,-592);C=(-247,-1361);K=(513,-75);A=(307,-242);P=(-1046,-292)
F=(-1004,311);B=(-610,659);L=(-861,1170);H=(-958,123);U=(-1174,-600)
T=(-1021,191);S=(21,966)
ops='MEET TAKE HIT SHOOT CAR DRIVE RACE SAVE ESCORT BREAK DEFEND DROP BOSS PHOTO'.split()
chapters=[]
def add(i,title,at,*steps):
    chapters.append((i,title,[('MEET',*at),*steps]))
add(12,'THE CHASE',V,('TAKE',380,247),('CAR',355,424),('RACE',35,1087))
add(13,'PHNOM PENH 86',V,('SHOOT',-264,46),('SHOOT',18,1036),('TAKE',71,1106))
add(10,'SIR YES SIR',C,('SHOOT',-751,114),('CAR',-749,123),('RACE',-1054,-478))
add(14,'THE FASTEST BOAT',V,('SHOOT',-665,-1485),('TAKE',-598,-1508),('DROP',-378,-660))
add(15,'SUPPLY AND DEMAND',V,('CAR',-378,-660),('RACE',324,604),('DEFEND',401,-171),('DROP',*V))
add(18,'FOUR IRON',A,('TAKE',108,228),('HIT',226,469))
add(19,'DEMOLITION MAN',A,('TAKE',209,-355),('BREAK',121,-372),('BREAK',27,-353))
add(20,'TWO BIT HIT',A,('TAKE',95,-1136),('BOSS',-1063,40),('DROP',-872,-284))
add(17,'DEATH ROW',K,('SHOOT',-1066,-55),('SAVE',-1220,9),('ESCORT',-830,1157))
add(11,'ALL HANDS ON DECK',C,('DEFEND',-327,-1207),('SHOOT',-238,-1361),('DEFEND',*C))
add(16,'RUB OUT',(-240,-582),('SHOOT',-303,-556),('SHOOT',-374,-518),('BOSS',-396,-584))
add(31,'SHAKEDOWN',V,('BREAK',460,1004),('BREAK',458,1198),('BREAK',370,1222))
add(32,'BAR BRAWL',V,('HIT',347,-727),('BREAK',241,-1242),('SHOOT',234,-1326))
add(33,'COP LAND',V,('CAR',157,-1277),('DRIVE',471,1028),('TAKE',479,1126),('DROP',*V))
add(63,'LOVE JUICE',L,('TAKE',308,-621),('SAVE',298,290),('ESCORT',*L))
add(64,'PSYCHO KILLER',L,('CAR',-871,1053),('RACE',-662,738),('BOSS',-869,770))
add(53,'ALLOY WHEELS OF STEEL',B,('CAR',*B),('RACE',-676,1116),('RACE',-858,1138),('RACE',*B))
add(54,'MESSING WITH THE MAN',B,('BREAK',-519,694),('SHOOT',-610,659),('BREAK',-605,681))
add(55,'HOG TIED',B,('SHOOT',-702,1215),('CAR',-700,1300),('DRIVE',*B))
add(65,'PUBLICITY TOUR',L,('CAR',-871,1053),('RACE',-662,738),('RACE',-655,1172),('DRIVE',*L))
add(56,'STUNT BOAT CHALLENGE',U,('CAR',-116,-632),('RACE',312,108),('RACE',130,368),('RACE',-228,724))
add(57,'CANNON FODDER',U,('SAVE',-1071,-608),('ESCORT',-1130,66),('SHOOT',-1064,65),('DROP',*U))
add(58,'NAVAL ENGAGEMENT',U,('SHOOT',-754,-426),('TAKE',-660,-269),('DROP',*U))
add(60,'JUJU SCRAMBLE',H,('TAKE',-1168,-9),('TAKE',-1064,65),('TAKE',-985,-73),('DROP',*H))
add(61,'BOMBS AWAY',H,('BREAK',-809,-163),('BREAK',-524,-228),('BREAK',-509,-312))
add(62,'DIRTY LICKINS',H,('TAKE',-887,41),('DEFEND',-890,52))
add(59,'TROJAN VOODOO',U,('CAR',-1071,-608),('DRIVE',-1181,84),('TAKE',-1084,70),('DROP',*U))
add(67,'ROAD KILL',(38,-1024),('BOSS',119,-827))
add(68,'WASTE THE WIFE',(482,244),('CAR',397,220),('BREAK',307,179))
add(69,'AUTOCIDE',(38,-1026),('SHOOT',-43,-1052),('BOSS',-30,-897),('SHOOT',51,-641))
add(70,'CHECK OUT AT CHECK IN',(-1475,-833),('BOSS',-1424,-877),('TAKE',-1369,-1257),('DROP',-1202,-937))
add(71,'LOOSE ENDS',(-977,-531),('SHOOT',-888,-517),('TAKE',-899,-606),('DROP',-1368,-1256))
add(72,'V I P',T,('CAR',*T),('SAVE',-464,-434),('ESCORT',-1438,-834))
add(73,'FRIENDLY RIVALRY',T,('BREAK',-893,-653),('BREAK',-979,-606),('BREAK',-1059,-335))
add(74,'CABMAGGEDON',T,('CAR',*T),('DRIVE',-1094,-1292),('DEFEND',-1066,-1224),('BREAK',-1120,-1381))
add(27,'RECRUITMENT DRIVE',S,('SHOOT',-448,1325),('SAVE',-585,1321),('ESCORT',*S))
add(28,'DILDO DODO',S,('CAR',-141,1030),('RACE',-830,1157),('RACE',-893,-653),('RACE',*S))
add(29,'MARTHAS MUG SHOT',S,('PHOTO',462,31),('PHOTO',569,-5),('DROP',*S))
add(30,'G SPOTLIGHT',S,('CAR',-484,853),('RACE',-553,1075),('RACE',-801,1142),('TAKE',-792,1299))
add(21,'NO ESCAPE',K,('TAKE',371,-503),('SAVE',408,-486),('ESCORT',-848,-902))
add(22,'THE SHOOTIST',K,('TAKE',-668,1212),('SHOOT',-670,1291))
add(23,'THE DRIVER',K,('CAR',450,-116),('RACE',440,-319),('RACE',533,139),('RACE',*K))
add(24,'THE JOB',K,('DRIVE',-833,-348),('DEFEND',-904,-377),('TAKE',-963,-337),('DROP',-845,-901))
add(25,'GUN RUNNER',F,('BREAK',-758,24),('TAKE',-675,788),('BREAK',-844,-325),('DROP',*F))
add(26,'BOOMSHINE SAIGON',F,('SAVE',-1100,327),('ESCORT',-1183,-664),('DROP',-872,-470))
add(34,'SPILLING THE BEANS',P,('TAKE',491,-78),('SHOOT',-687,-1245),('TAKE',-662,-1327),('DROP',*P))
add(35,'HIT THE COURIER',P,('SHOOT',-683,-1567),('TAKE',-707,-1550),('DROP',*P))
add(51,'CAP THE COLLECTOR',P,('SHOOT',-867,-449),('SHOOT',-830,756),('BOSS',-302,1246))
add(52,'KEEP YOUR FRIENDS CLOSE',V,('DEFEND',-354,-570),('BOSS',-458,-607),('DEFEND',-374,-518),('BOSS',*V))
buf=(ct.c_int*16384)()
rows=[];cash=0;worst=0
with (base/'chapters.test').open('wb') as test:
    for number,(i,title,steps) in enumerate(chapters):
        a,z=table[i:i+2]
        passed=list(re.finditer(rb'\x18\x03([A-Z_0-9]{3,8})',b[a:z]))[-1]
        rewards=list(re.finditer(rb'\x09\x01\x02\x08\x00(?:\x05(..)|\x01(....)|\x04(.))',b[a:z],re.S))
        reward=next((x for x in reversed(rewards) if int.from_bytes(b''.join(x.groups(b'')),'little',signed=True)>0),None)
        amount=int.from_bytes(b''.join(reward.groups(b'')),'little') if reward else 0
        print(i,passed[1].decode(),amount,title,flush=True)
        for k,(action,x,y) in enumerate(steps):
            end=grid.snap(pos(x,y));assert end>=0,(x,y)
            tx,ty=xy(end);worst=max(worst,((tx-x)**2+(ty-y)**2)**.5)
            n=grid.pathTo(start,end,buf);assert 0<n<16384 and buf[n-1]==start
            test.write(st.pack('<I',n))
            path=[xy(j) for j in buf[:n][::-1]]
            test.write(np.array(path,dtype='<i2').tobytes())
            dots=path[::max(10,(n+94)//95)]
            if dots[-1]!=path[-1]:dots.append(path[-1])
            assert len(dots)<=96
            head=st.pack('<4I4h8B24s8s',a+passed.start(),a+reward.start() if reward else 0,cash,amount,*xy(start),tx,ty,ops.index(action),i,number,k,len(steps),len(dots),int(height.flat[end]),0,title.encode(),passed[1])
            assert len(head)==64
            rows.append((head+np.array(dots,dtype='<i2').tobytes()).ljust(512,b'\0'))
            start=end
        cash+=amount
(sd/'chapters.bin').write_bytes(st.pack('<4sIII',b'VCE1',len(rows),len(chapters),cash).ljust(512,b'\0')+b''.join(rows))
print(len(chapters),'missions,',len(rows),'stages,',cash,'USD; maximum anchor adjustment',round(worst,1))
