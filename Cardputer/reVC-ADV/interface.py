"""Reduce the PC installation's splash, menu and HUD to flash-resident sprites."""
from pcmodels import textures, Path, Image,root,sd,st
from PIL import ImageFont,ImageDraw

out = ['// Generated from the provided PC TXDs by interface.py.']
def array(name,data):
    out.append('static constexpr uint8_t '+name+'[]={')
    for i in range(0,len(data),32):
        out.append(','.join(map(str,data[i:i+32]))+',')
    out.append('};')

def sprite(name,im,w,h,colors=16):
    im=im.resize((w,h),Image.Resampling.LANCZOS)
    indexed=im.convert('RGB').quantize(colors=colors-1)
    pal=indexed.getpalette()+[0]*768
    rgb=[0]
    for i in range(colors-1):
        r,g,b=pal[3*i:3*i+3]
        v=(r>>3)<<11|(g>>2)<<5|(b>>3)
        rgb.append((v>>8)|((v&255)<<8))
    out.append('static constexpr uint16 '+name+'Colors[]={'+','.join(map(str,rgb))+'};')
    raw=[v+1 if a>=94 else 0 for v,a in zip(indexed.tobytes(),im.getchannel('A').tobytes())]
    if colors==16:raw=[a|b<<4 for a,b in zip(raw[::2],raw[1::2])]
    array(name,raw)
    return st.pack('<16H',*rgb)+bytes(raw) if colors==16 else None

art=textures('../txd/loadsc0',1024)['loadsc0']
with (sd/'front.bin').open('wb') as fp:
    fp.write(b'VCF1'+bytes(508))
    for r,g,b in art.crop((45,98,980,747)).resize((240,108),Image.Resampling.LANCZOS).convert('RGB').get_flattened_data():
        fp.write(st.pack('>H',(r>>3)<<11|(g>>2)<<5|(b>>3)))
    models={int(v[0]):v[2].strip().lower() for line in (root/'data/default.ide').read_text('latin1').splitlines()
            if len(v:=line.split(','))>3 and v[0].strip().isdigit()}
    for i in range(259,291):
        txd=models[287 if i==273 else i]
        start=len(out)
        fp.write(sprite('weapon',textures(txd,64)[txd],24,24))
        del out[start:]
    assert fp.tell()==512+51840+32*320
front=textures('fronten1',256)
sprite('vcLogo',front['vc_logo'].crop((0,0,256,136)),94,46)
noise=front['background'].convert('L').crop((0,0,64,64))
array('menuNoise',[sum(int(noise.getpixel((x+i,y))>100)<<i for i in range(8)) for y in range(64) for x in range(0,64,8)])
hud=textures('hud',128)
for name in ['fist','hammer','ruger','chnsaw']:
    sprite('icon_'+name,(hud if name=='fist' else textures(name,64))[name],24,24)
for name in ['radar_lawyer','radar_cortez','radar_north','radar_save']:
    sprite(name,hud[name],8,8)
sprite('disc',hud['radardisc'],36,36)
font=textures('fonts',512)['font1'].getchannel('A')
digits=[]
for c in '0123456789:$':
    i=ord(c)-32
    x,y=i%16*32,i//16*40
    cell=font.crop((x,y,x+32,y+40))
    w=2 if c in '1:' else 5
    cell=cell.crop(cell.getbbox()).resize((w,8),Image.Resampling.BOX)
    digits.extend(sum((cell.getpixel((a,b))>85)<<(a+(5-w)//2) for a in range(w)) for b in range(8))
array('hudDigits',digits)
zones={'DTOWN':'Downtown','BEACH3':'Vice Point','BEACH2':'Washington Beach','BEACH1':'Ocean Beach',
       'A_PORT':'Escobar International','STARI':'Starfish Island','PORNI':'Prawn Island','GOLFC':'Leaf Links',
       'JUNKY':'Junkyard','DOCKS':'Viceport','HAVANA':'Little Havana','HAITI':'Little Haiti'}
out.append('static constexpr struct District{float l,b,r,t;const char* name;} districts[]={')
for row in (root/'data/navig.zon').read_text('latin1').splitlines()[1:-1]:
    v=[s.strip() for s in row.split(',')]
    if v[0] in zones:
        coords=','.join(f'{float(v[i]):.3f}f' for i in [2,3,5,6])
        out.append('{'+coords+',"'+zones[v[0]].upper()+'"},')
out.append('};')
labels=['Продолжить','Карта','Статистика','Управление','Настройки','Повторить этап','Пауза','Загрузка']
for i,label in enumerate(labels):
    font=ImageFont.truetype('C:/Windows/Fonts/arialbi.ttf',13 if i<6 else 19)
    im=Image.new('1',(112,18))
    ImageDraw.Draw(im).text((1,0),label,font=font,fill=1,anchor='lt')
    array('label'+str(i),im.tobytes())
out.append('static constexpr const uint8_t* menuLabels[]={'+','.join('label'+str(i) for i in range(len(labels)))+'};')
Path(__file__).with_name('main').joinpath('interface.inc').write_text('\n'.join(out)+'\n')
