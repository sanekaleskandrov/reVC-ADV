import struct,hashlib,zipfile,sys,re
from pathlib import Path
from PIL import Image,ImageDraw,ImageFont
out=Image.new('RGB',(960,2700))
extra=['rifle','duck','chopper','rc','stunt','range','moremap']+['room%d'%i for i in range(21)]+['patrol','scope','flames','shore','sprint','language','english','hesoyam']
extra+=['gpswalk','gpsdrive','landing','fallen','wasted']
extra+=['conversation','cower','stride','armedwalk']
missions=['chef','lance','jury','riot','courier','diaz']
for j,n in enumerate(['spawn','walk','run','test']+['turn'+str(i) for i in range(8)]+['drive','map','suit','escort','intro','passed','day','evening','wheels','loading','pause']+missions+['bike','heli','boat']+extra):
    if not Path(n+'.rgb').exists() and '--release' not in sys.argv:continue
    im=Image.new('RGB',(240,135))
    raw=Path(n+'.rgb').read_bytes()
    assert len(raw)==240*135*2
    im.putdata([((x>>11)*255//31,((x>>5)&63)*255//63,(x&31)*255//31) for x, in struct.iter_unpack('>H',raw)])
    out.paste(im,(j%4*240,j//4*135))
    im.resize((720,405),0).save(('diagnostic' if n=='test' else n)+'.png')
out.save('angles.png')
out.crop((0,1080,960,((j+4)//4)*135)).save('extras.png')
shots=[n for n in missions if Path(n+'.rgb').exists()]
if shots:
    sheet=Image.new('RGB',(960,270*((len(shots)+1)//2)))
    for i,n in enumerate(shots):sheet.paste(Image.open(n+'.png').resize((480,270),0),(480*(i%2),270*(i//2)))
    sheet.save('missions.png')
if '--release' in sys.argv:
    b=Path('reVC-test.bin').read_bytes()
    assert b[0]==233 and b[12]==9 and b[23]==1 and hashlib.sha256(b[:-32]).digest()==b[-32:]
    assert b'VCW4' in b and b'GXT3' in b and b'mod.lua' in b and len(b)<=448*1024
    print(len(b),'bytes;',((len(b)+65535)//65536)*64,'KiB slot')
    files='city.bin cars.bin graph.bin horizon.bin intro.gxt main.scm map.bin people.bin player.dff player.raw poses.bin story.bin suit.bin work.bin voice.bin cuts.bin garage.bin skins.bin chapters.bin talk.bin movies.bin extra.bin front.bin effects.bin special.bin bonus.bin detail.bin events.bin action.bin rooms.bin blocks.bin crowd.bin english.bin'.split()
    files+=['motion.bin','drive.bin','core.bin','life.bin']
    import zlib
    core=Path('SD/VC/core.bin').read_bytes()
    assert b'core.bin' in b and len(core)==49664 and core[:4]==b'VCR1'
    assert struct.unpack_from('<III',core,4)==(len(core),59,zlib.crc32(core[512:]))
    assert core[:16] in b
    assert b'drive.bin' in b and b'VDR1' in b
    data=Path('SD/VC/drive.bin').read_bytes()
    assert len(data)==2104832 and data[:8]==struct.pack('<4sI',b'VDR1',107)
    assert hashlib.sha256(data).hexdigest()=='a417843a7ce973619602eef6dc81ba3c29dde3017779c7d173c7674957de14f4'
    life=Path('SD/VC/life.bin').read_bytes()
    assert b'life.bin' in b and len(life)==51644416
    assert struct.unpack_from('<4s6I',life)==(b'VCL1',132,64,160,34605056,len(life),zlib.crc32(life[512:1568]))
    assert hashlib.sha256(life).hexdigest()=='3a18462f925a6ab17cea509e0d850a14074c94b8c55cad1af488003544b9beb1'
    assert sum((Path('SD/VC')/n).stat().st_size for n in files)==392923418
    c=Path('main/citylife.inc').read_text().split('codes[]={')[1].split('};')[0]
    codes=re.findall(r'"([A-Z]+)"',c)
    assert len(set(codes))==65 and b'DRIVE MS' not in b and b'HESOYAM' in b
    with Path('CODES.md').open('w',encoding='utf8') as guide:
        print('# Чит-коды Cardputer ADV\n\nВ игре нажми `\\`, набери код латиницей и нажми Enter. Backspace стирает букву, Esc отменяет ввод. В диалогах и меню ввод отключён.\n',file=guide)
        effects=['Rhino','Bloodring A','Romero','Love Fist','Trashmaster','Bloodring B','Sabre Turbo','Caddy','Hotring A','Hotring B',
            'Ланс','Кэнди','Кен','Хилари','Джезз','Фил','Сонни','Мерседес','Дик','Диас','Ясно','Облачно','Дождь','Туман','Яркое солнце',
            'Оружие 1','Оружие 2','Оружие 3','Восстановить здоровье и отремонтировать текущую машину','Восстановить броню','Добавить две звезды','Снять розыск','Ускорить часы','Ускорить игру','Замедлить игру',
            'Только колёса','Усилить сцепление','Розовая краска','Чёрная краска','Ускорить трафик','Широкие колёса','Уничтожить машины поблизости','Следующий костюм','Шире','Тоньше',
            'Драки на улице','Агрессивные прохожие','Дальняя атака в драках','Привлечь прохожих','Таймер розыска','Гибель и повтор этапа','Дым',
            'Взлёт машины на скорости','Езда по воде','Взлёт лодки на скорости','Зелёный на перекрёстках','Вооружённые прохожие женской модели','Попутчица рядом с машиной']
        effects+=['Высокий прыжок (J)','Счётчик прохожих и упавших NPC','Машины набирают высоту при нажатии W, пробел снижает','Машины преодолевают ступени сетки высот']
        effects+=['Скрыть геометрию ниже уровня воды','Переключать отладочные режимы воды: ближний, дальний, без бликов, светлый, скрыть, обычный']
        effects+=['Полное здоровье и броня, ремонт текущего транспорта, +$250 000 в пределах лимита накоплений']
        assert len(effects)==len(codes)
        for i,(code,desc) in enumerate(zip(codes,effects)):
            if i==58:print('\n## Дополнительные режимы reVC (адаптация)\n',file=guide)
            if i==64:print('\n## Бонусный код\n',file=guide)
            print(f'- `{code}` — {desc}',file=guide)
        print('\n## Дополнительные команды порта\n\nДля лодки встань у воды. Если рядом нет места или отсутствует файл, появится CODE UNAVAILABLE.\n',file=guide)
        for tag,name,first,count in [('CAR','garage',0,71),('BIKE','extra',0,6),('BOAT','extra',6,10),('AIR','extra',16,7),('SPECIAL','special',0,8)]:
            data=Path(f'SD/VC/{name}.bin').read_bytes()
            for j in range(count):
                p=512+8192*(first+j)+152
                vehicle=data[p:p+12].split(b'\0')[0].decode()
                print(f'- `{tag}{j+1}` — {vehicle}',file=guide)
    with Path('CAMPAIGN.md').open('w',encoding='utf8') as guide:
        print('# После Guardian Angels\n\nСокращённые задания. Номер, название, ключ завершения SCM, награда и типы целей по порядку.\n',file=guide)
        print('## Как читать список\n',file=guide)
        print('- `MEET` — подойди пешком к маркеру и нажми Enter. `TAKE`, `SAVE`, `DROP` — нажми E пешком у цели. `ESCORT` — дождись спутника и остановись у цели.',file=guide)
        print('- `CAR` — забери транспорт через F. `DRIVE` и `RACE` — доедь до маркера, во втором случае следи за временем. `RAM CAR` — для тарана нужен разгон.',file=guide)
        print('- `HIT`, `SHOOT`, `BOSS`, `DEFEND`, `BREAK` — атакуй через E. Для `BREAK GLASS` нужны три попадания в каждой точке. Для `PHOTO` держи B и нажми E, глядя на цель.',file=guide)
        print('- `BOAT` — пройди по буям. `GUNNER`, `RC GOBLIN`, `RC BARON` — подлети к маркеру и нажми E. У Goblin снижайся пробелом. `SKIMMER` — лети через отметки.',file=guide)
        print('- При затруднениях нажми R: текущий этап начнётся заново. Розовая линия на мини-карте показывает путь к цели. Вне дорожной сети иногда нужен объезд.\n\n## Задания\n',file=guide)
        data=Path('SD/VC/chapters.bin').read_bytes()
        names='MEET TAKE HIT SHOOT CAR DRIVE RACE SAVE ESCORT BREAK DEFEND DROP BOSS PHOTO'.split()
        for p in range(512,len(data),512):
            _,_,_,amount,_,_,_,_,op,i,num,k,total,_,_,_,title,key=struct.unpack_from('<4I4h8B24s8s',data,p)
            if not k:tasks=[]
            stage=p//512+36
            tasks.append('BOAT' if stage in (52,55,122,123,124) else 'F BOARD' if stage in (54,121) else
                          'GUNNER' if stage in (42,43) else 'RC GOBLIN' if stage in (63,64) else
                          'SHOOTING RANGE' if stage==205 else 'RAM CAR' if stage==155 else 'BREAK GLASS' if 82<=stage<=84 else
                          'BOMB TIMER' if 117<=stage<=119 else 'DEFEND SAFE' if stage in (239,241) else
                          'LANCE' if stage==240 else 'SONNY' if stage==242 else
                         'RC BARON' if 140<=stage<=142 else 'SKIMMER' if 187<=stage<=189 else names[op])
            if k+1==total:
                print(f'{num+8}. {title.rstrip(bytes(1)).decode()} — `{key.rstrip(bytes(1)).decode()}`, ${amount}: '+ ' → '.join(tasks),file=guide)
    # Each source is the LCD framebuffer captured over USB, enlarged 3x.
    frames=[('intro','Вступление'),('hud','Вашингтон-Бич'),('gpsdrive','Маршрут к отелю'),
            ('night','Ночные фары'),('road','Поездка по городу'),('boat','Катер'),
            ('conversation','Разговор'),('cower','Реакция на выстрел'),('counter','Ответный удар'),
            ('fallen','Падение прохожего'),('wasted','Гибель персонажа'),('hotel','Ocean View')]
    overview=Image.new('RGB',(1496,1364),'#111324')
    pen=ImageDraw.Draw(overview)
    def font(n):return ImageFont.truetype('C:/Windows/Fonts/arialbd.ttf',n)
    pen.text((20,17),'reVC  /  Cardputer ADV',fill='#f775b9',font=font(34))
    pen.text((1473,26),'Кадры разных сборок на устройстве   •   240 × 135',anchor='ra',fill='#78e8e4',font=font(23))
    for j,(key,title) in enumerate(frames):
        x,y=16+488*(j%3),79+319*(j//3)
        frame=Image.open('cardputer-'+key+'.png')
        assert frame.size==(720,405)
        overview.paste(frame.resize((480,270),Image.Resampling.NEAREST),(x,y))
        pen.text((x+4,y+277),title,font=font(21),fill='#eef3f8')
    overview.save('Cardputer-ADV.png')
    name='../reVC-ADV-Display.zip'
    with zipfile.ZipFile(name,'w',zipfile.ZIP_DEFLATED) as z:
        z.writestr('Firmware/reVC.bin',b)
        manifest=[hashlib.sha256(b).hexdigest()+'  Firmware/reVC.bin']
        for n in files:
            f=Path('SD/VC')/n
            manifest.append(hashlib.sha256(f.read_bytes()).hexdigest()+'  games/VC/'+n)
            z.write(f,'games/VC/'+n)
        z.writestr('SHA256SUMS.txt','\n'.join(manifest)+'\n')
        for n in ['loading','pause','spawn','day','evening','turn4','drive','suit','map','passed','intro','diagnostic','wheels','missions','bike','heli','boat','extras']+missions+extra:
            z.write(n+'.png','PC/'+n+'.png')
        for n in ['cardputer-'+s+'.png' for s in ('intro','hud','drive','road','night','boat','flight','rc','taxi','race','rampage','rifle','stunt','hotel','range','police','scope','flames','codes','finale','ending','shore','sprint')]:
            z.write(n,'Cardputer/'+n)
        z.write('CODES.md')
        z.write('CAMPAIGN.md')
        z.write('Cardputer-ADV.png')
        if Path('cardputer-long.png').exists():z.write('cardputer-long.png','Cardputer/cardputer-long.png')
        for n in ('english0','english1','english2','hesoyam','gpsdrive','fallen','wasted','conversation','cower','counter','crowd'):
            path=Path('cardputer-'+n+'.png')
            if path.exists():z.write(path,'Cardputer/'+path.name)
        z.write('crowd.png','PC/crowd.png')
        for n in ('driving.csv','driving-8893c7d9.csv'):
            assert len(Path(n).read_text().splitlines())==85
            z.write(n,'PC/'+n)
        z.write('README.md')
        z.write('ram/README.md')
        z.write('example.lua')
        z.writestr('Lua-license.txt',Path('main/lua/lua.h').read_text().split('/******************************************************************************')[-1].split('****')[0])
    with zipfile.ZipFile(name) as z:
        assert z.testzip() is None and z.read('Firmware/reVC.bin')==b
        assert b'Permission is hereby granted' in z.read('Lua-license.txt')
        assert all(z.read('games/VC/'+n)==(Path('SD/VC')/n).read_bytes() for n in files)
    print('Verified',len(files),'SD files, archive bytes:',Path(name).stat().st_size)
    Path(name+'.sha256').write_text(hashlib.sha256(Path(name).read_bytes()).hexdigest()+'  '+Path(name).name+'\n')
    update=Path('../reVC-ADV-Update.zip')
    with zipfile.ZipFile(update,'w',zipfile.ZIP_DEFLATED) as z:
        z.writestr('Firmware/reVC.bin',b)
        patch=['english.bin','motion.bin','drive.bin','core.bin','life.bin']
        for n in patch:z.write(Path('SD/VC')/n,'Games/VC/'+n)
        for n in ['README.md','CODES.md','example.lua']:z.write(n)
    with zipfile.ZipFile(update) as z:
        assert z.testzip() is None and z.read('Firmware/reVC.bin')==b
        for n in patch:assert z.read('Games/VC/'+n)==(Path('SD/VC')/n).read_bytes()
    update.with_suffix('.zip.sha256').write_text(hashlib.sha256(update.read_bytes()).hexdigest()+'  '+update.name+'\n')
