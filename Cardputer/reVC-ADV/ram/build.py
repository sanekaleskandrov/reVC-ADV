"""Build a standalone E9 RAM image, using the same game sources as the flash edition."""
from pathlib import Path
import os,subprocess,sys,struct,hashlib,shutil,re,json
here=Path(__file__).resolve().parent
project=here.parent
tmp=Path(os.environ['TEMP'])/'opencode'
work=tmp/('vc-deck-test' if '--test' in sys.argv else 'vc-deck-host' if '--host' in sys.argv else 'vc-deck')
pkg=tmp/'cru-pio/packages'
rom=pkg/'framework-espidf/components/esp_rom/esp32s3/ld'
tools=pkg/'toolchain-xtensa-esp-elf/bin'
if not tools.exists():tools=tmp/'s3gcc/xtensa-esp-elf/bin'
esp=tmp/'cardputer-esptool-570/esptool-windows-amd64/esptool.exe'
work.mkdir(exist_ok=True)
os.chdir(work)
src=project/'main'
deck=project.parent/'BinDeck/loader'
for name in ['board.h','sd.h','display.h','fat.h','image.h','decklang.h']:
    shutil.copyfile(deck/name,name)
def tool(name):return tools/('xtensa-esp32s3-elf-'+name+'.exe')
def run(cmd):subprocess.run(cmd,check=True)
for f in src.iterdir():
    if f.is_file():shutil.copyfile(f,f.name)
def edit(file,old,new):
    p=Path(file);s=p.read_text('utf8')
    if s.count(old)!=1:raise RuntimeError((file,old))
    p.write_text(s.replace(old,new),'utf8')
def section(file,start,end,body):
    p=Path(file);s=p.read_text('utf8')
    a=s.index(start);b=s.index(end,a+len(start));p.write_text(s[:a]+body+s[b:],'utf8')
edit('game.cpp','#define SD_ROOT "SD/"','#define SD_ROOT "/"')
edit('game.cpp','#include "game.h"','#include "game.h"\n#include "runtime.h"')
edit('game.h','#ifdef ESP_PLATFORM','#if defined(ESP_PLATFORM) || defined(VC_RAM)')
edit('story.inc','|| defined(TEST_SAVE)','|| defined(TEST_SAVE) || defined(VC_RAM)')
edit('story.inc','        fclose(fp);\n        if(ok&&c.serial>saveSerial)', '''        if(!systemLocale()&&slot>=2&&ok&&c.serial>saveSerial){
            uint32 lang;
            if(bulkRead(fp,&lang,4,512*(slot-2)+176)){
                if(!memcmp(&lang,"VCRU",4))english=false;
                else if(!memcmp(&lang,"VCEN",4))english=readEnglish(&lang,4,0);
            }
        }
        fclose(fp);
        if(ok&&c.serial>saveSerial)''')
edit('frontend.inc','static void loadLanguage(){','''static void loadLanguage(){
    if(int lang=systemLocale()){
        uint32 header;
        english=lang==1&&readEnglish(&header,4,0);
        return;
    }''')
edit('story.inc','for(int slot=0;slot<2;slot++){\n        FILE* fp=openData(savePath(slot));','''for(int slot=0;slot<4;slot++){
        FILE* fp=openData(slot<2?savePath(slot):"ramvc.sav");
        if(slot>=2&&fp&&fseek(fp,512*(slot-2),SEEK_SET)){fclose(fp);continue;}''')
section('story.inc','    FILE* fp=openData(savePath(c.serial&1),"wb");','    if(!saveWarning)saveSerial=c.serial;', '''    saveWarning=!saveRecord(c.serial&1,&c,&inv,english);
''')
edit('sd.h','static uint8_t xfer(uint8_t value){','static uint8_t xfer(uint8_t value){\n    if(!slow)return fastByte(value);')
edit('sd.h','for(int i=0;i<512;++i)buf[i]=xfer(255);','receiveBlock(buf);')
edit('board.h','if(!v)return 0;','return v;')
edit('viewer.inc','#include "mods.inc"','namespace Mods {void start(){} void run(unsigned,float){}}')
edit('viewer.inc','#ifndef ESP_PLATFORM','#if !defined(ESP_PLATFORM) && !defined(VC_RAM)')
edit('game.cpp','static uint16 tex[128*128];','''static uint16 tex[64*64];
static bool readTexture(FILE* fp,long pos=-1){
    auto buf=reinterpret_cast<uint16*>(scratch.tiles);
    for(int i=0;i<2;i++){
        if(!bulkRead(fp,buf,16384,i?-1:pos))return false;
        for(int y=0;y<32;y++)for(int x=0;x<64;x++)tex[i*2048+y*64+x]=buf[256*y+2*x];
    }
    return true;
}''')
edit('game.cpp','static_assert(8*(ARRAY_SIZE(uv)+ARRAY_SIZE(faces))<=sizeof tex);','auto tex=reinterpret_cast<uint16*>(screen[85]);')
edit('game.cpp','bulkRead(fp,tex,1153*sizeof(XYZ)','bulkRead(fp,screen[85],1153*sizeof(XYZ)')
edit('game.cpp','reinterpret_cast<uint8_t*>(tex)+i*sizeof(XYZ)','reinterpret_cast<uint8_t*>(screen[85])+i*sizeof(XYZ)')
edit('game.cpp','fread(tex,1,sizeof tex,fp)==sizeof tex','readTexture(fp)')
edit('story.inc','+sizeof tex;','+32768;')
edit('story.inc','!bulkRead(poseFile,tex,sizeof tex)','!readTexture(poseFile)')
edit('street.inc','bulkRead(fp,tex,sizeof tex,vertices==1153?0:poseOffset-sizeof tex)','readTexture(fp,vertices==1153?0:poseOffset-32768)')
edit('street.inc','ExtraCell slot[3];PaintSet paint;','PaintSet paint;FastCell spare;')
edit('street.inc','#ifdef ESP_PLATFORM\n#define RASTER','#if defined(ESP_PLATFORM) || defined(__XTENSA__)\n#define RASTER')
edit('street.inc','if(!p)return drawChunk(i,j,t,140);','''if(!p){
            // After projection scratch, before player pixels, this space is
            // idle. Reuse it for uncached distant cells on each pass.
            static_assert(sizeof scratch<=36*480&&sizeof(FastCell)<=39*480);
            FastCell* tmp;
            if(roadView&&!roadView->spare.n){tmp=&roadView->spare;tmp->n=1;}
            else tmp=new(reinterpret_cast<uint8_t*>(&screen)+96*480) FastCell{};
            if(Blocks::render(*tmp,i==1&&j==1&&!Room::lobby,nullptr,pos,x+64*y,t))return true;
            return drawChunk(i,j,t,140);
        }''')
section('street.inc','    if(roadView&&!center','    if(Blocks::render','')
v=Path('viewer.inc');v.write_text(v.read_text('utf8').replace('tex[ty*128+tx]','tex[(ty>>1)*64+(tx>>1)]'),'utf8')
# Single CPU: world scratch fits in the unused part of the unscaled framebuffer.
edit('game.cpp','static RenderScratch scratch;', 'static auto& scratch=*reinterpret_cast<RenderScratch*>(screen[60]);')
edit('paths.inc','    bootNodes[0]=reinterpret_cast<PathNode*>(scratch.tiles);','''    // Loading screen is already on LCD. First 28 KiB stay untouched by
    // loadPlayer; release this copy before repainting the loading screen.
    bootNodes[0]=reinterpret_cast<PathNode*>(screen);''')
edit('paths.inc','bootNodes[i]=(PathNode*)malloc(bytes);','bootNodes[i]=(PathNode*)bootGraphPage(i-2);')
edit('game.cpp','    ::progress(36);','')
edit('viewer.inc','if(script.waiting){loading(55);return;}','if(script.waiting)return;')
edit('frontend.inc','    static bool art=false;','    static bool art=false;if(percent==65)art=false;')
edit('frontend.inc','reinterpret_cast<Core::Menu*>(scratch.tiles)','reinterpret_cast<Core::Menu*>(zBuffer+7500)')
edit('navigation.inc','auto work=reinterpret_cast<Search*>(&scratch);','if(roadCount>1440)return;auto work=reinterpret_cast<Search*>(roads+roadCount);')
v=Path('dialogue.inc');v.write_text(v.read_text('utf8').replace('scratch.tiles','reinterpret_cast<uint8_t*>(zBuffer+7500)'),'utf8')
edit('viewer.inc','buffer=scratch.tiles','buffer=reinterpret_cast<uint8_t*>(zBuffer)')
edit('viewer.inc','    for(int k=0;k<faceCount;k++){\n        auto f=unpackFace(faces[k]);\n        auto a=projectPoint(f.a),b=projectPoint(f.b),c=projectPoint(f.c);','''    for(int i=0;i<vertices;i++)screenPoints[i]=projectPoint(i);
    for(int k=0;k<faceCount;k++){
        auto f=unpackFace(faces[k]);
        auto a=screenPoints[f.a],b=screenPoints[f.b],c=screenPoints[f.c];''')
section('viewer.inc','static void startPlayer(){','static void text(int y',r'''static void syncActors(){}
static void finishPlayer(){
    if(driver>=0||zoom||!ready)return;
    paintPlayer();
    markTime(6);
    if(!playerOK){ready=false;error="Player data";return;}
    for(int y=oy;y<oy+ph;y++)for(int x=ox;x<ox+pw;x++)
        zBuffer[(y-oy)*pw+x-ox]=zBuffer[(y*2/3)*160+x*2/3];
    static_assert(pw*ph*(sizeof(Pixel)+2)<=sizeof zBuffer);
    memcpy(zBuffer+pw*ph,playerPixels(),pw*ph*sizeof(Pixel));
}
static void render(){
    drawStreet();
    if(!ready||driver>=0||zoom)return;
    auto p=reinterpret_cast<Pixel*>(zBuffer+pw*ph);
    for(int y=oy;y<oy+ph;y++)for(int x=ox;x<ox+pw;x++,p++){
        if(p->depth>zBuffer[(y-oy)*pw+x-ox])screen[y][x]=lit(p->color,p->depth);
    }
}
''')
# Keep the exact key matrix and tap handling from the installed application.
b=(src/'board.cpp').read_text('utf8')
k=b[b.index('unsigned input(){'):b.index('\n}',b.index('unsigned input(){'))+2]
k=k.replace('i2c_master_transmit_receive(keypad,&a,1,&v,1,20)!=ESP_OK','!readKey(v)').replace('i2c_master_transmit(keypad,clear,2,20);','keyReg(2,1);')
Path('keys.inc').write_text(k,'utf8')
shutil.copyfile(here/'runtime.h','runtime.h')
opts=['-Os','-std=c++17','-DVC_RAM','-ffunction-sections','-fdata-sections','-fno-exceptions','-fno-rtti','-fno-threadsafe-statics','-fno-strict-aliasing','-fno-math-errno','-fno-unwind-tables','-fno-asynchronous-unwind-tables','-mlongcalls','-mtext-section-literals','-I.']
if '--test' in sys.argv:
    opts+=['-DDECK_TEST']
    with open('game.cpp','a') as f:f.write('''
#include "roadtest.inc"
extern "C" int debugVC(int op){
    if(!ready)return 0;
    if(op=='U')return roadTest()+1;
    if(op=='C')return playerOK&&driver<0?lastPose+1:0;
    if(op=='H'){int n=0;for(auto p:cacheCells)if(p)n++;return n;}
    if(op=='e'||op=='s'||op=='f')return FX::channels[op=='e'?0:op=='s'?1:3].id;
    if(op=='Z'||op=='M'||op=='Y'){
        Voice::stop();FX::stop();held=0;restartStage(Hotel);script.hour=12;
        if(op=='Y')return 0;
        typeKey(27);
        for(auto p=op=='Z'?"CAR11":"BIKE1";*p;p++){
            int i=0;while(i<56&&letters[i]!=*p)i++;
            typeKey(i);
        }
        typeKey(41);
        if(!actors[1].active||rideId(actors[1].model)!=(op=='Z'?10:71))return -1;
        actors[0].active=false;useCar();
        return driver==1?catalogId(actors[1].model):-1;
    }
    if(op=='V')dialogue(0);
    if(op=='L'||op=='D'){
        Voice::stop();held=0;restartStage(op=='L'?243:Hotel);script.hour=12;
        if(op=='L'){px=235;py=-1277.5f;yaw=-1.57079633f;foot=11;loadCell(cellFor(px,py));}
        else useCar();
    }
    return op=='T'?saveSerial:op=='X'?int(px*10):op=='R'?Room::id+1:driver+1;
}
''')
    edit('game.cpp','static void markTime(int){}','void markTime(int);')
    edit('game.cpp','    while(!error&&count<10000){','    while(!error&&count<10000){\n        if(!(count%128))traceVC(count);')
    edit('game.cpp','    blockEnd=mainSize;','    traceVC(mainSize);blockEnd=mainSize;')
    edit('game.cpp','static void loadPlayer(){','static void loadPlayer(){traceVC(9001);')
    edit('game.cpp','if(!loaded)fail("Short texture");','if(!loaded)fail("Short texture");traceVC(9002);')
if '--poses' in sys.argv:
    p=project/'BinDeck/Games/VC/body.bin'
    p.parent.mkdir(parents=True,exist_ok=True)
    subprocess.run([tmp/'cru-zig/ziglang/zig.exe','c++','-std=c++20','-O2','-fno-exceptions','-fno-rtti','-o',work/'poses.exe','ram/poses.cpp',tmp/'revc-lua.lib'],cwd=project,check=True)
    subprocess.run([work/'poses.exe',p],cwd=project,check=True)
    sys.exit()
def windows():
    # Use IDF's standard window handlers. The standalone exception vector
    # reports EXCCAUSE, EPC1 and EXCVADDR over USB before stopping.
    code=(pkg/'framework-espidf/components/xtensa/xtensa_vectors.S').read_text('utf8')
    out=[]
    for i in [4,8,12]:
        for what in ('Overflow','Underflow'):
            name=f'_Window{what}{i}:'
            body=code.split(name,1)[1].split('rfw'+('o' if what=='Overflow' else 'u'),1)[0]
            body=re.sub(r'/\*.*?\*/','',body,flags=re.S)
            out.append(f'.org {64*len(out)}\n'+body+'rfw'+('o' if what=='Overflow' else 'u'))
    Path('windows.inc').write_text('\n'.join(out).replace('.org 0\n',''))
windows()
for name in ['entry.S','platform.cpp','ram.ld','audio.c','clock.c','roadtest.inc']:
    if (here/name).exists():shutil.copyfile(here/name,name)
if '--host' in sys.argv:
    edit('game.cpp','#define SD_ROOT "/"','#define SD_ROOT "SD/"')
    edit('game.cpp','    char path[48];','''    extern FILE* testSaveFile();
    extern int testBank;
    if(!strcmp(name,"ramvc.sav"))return testSaveFile();
    if(!strcmp(name,"adv0.sav")||!strcmp(name,"adv1.sav"))return nullptr;
    if(!strcmp(name,"ped3d.bin")){
        if(testBank==1)return nullptr;
        if(testBank==2)return testSaveFile();
        return fopen("SD/VC/ped3d.bin","rb");
    }
    char path[48];''')
    edit('runtime.h','#define snprintf vc_format','')
    shutil.copyfile(here/'host.cpp','host.cpp')
    run([tmp/'cru-zig/ziglang/zig.exe','c++','-DVC_RAM','-O2','-fno-exceptions','-fno-rtti','-fno-strict-aliasing','-std=c++20','-o','ramtest.exe','host.cpp'])
    for mode in (('preview',) if '--preview' in sys.argv else ('normal','missing','damaged')):
        subprocess.run([work/'ramtest.exe',mode],cwd=project,check=True)
    sys.exit()
components=pkg/'framework-espidf/components'
dbfile=tmp/'vc-copy-ram/build/compile_commands.json'
if dbfile.exists():
    db=json.loads(dbfile.read_text('utf8'))
    inc=re.findall(r'-I[^ ]+',next(e['command'] for e in db if e['file'].endswith('copy.c')))
else:
    # Standalone RAM target: no RTOS, Wi-Fi or IDF project generation.
    Path('sdkconfig.h').write_text('''#pragma once
#define CONFIG_IDF_TARGET_ESP32S3 1
#define CONFIG_IDF_TARGET_ARCH_XTENSA 1
#define CONFIG_IDF_TARGET "esp32s3"
#define CONFIG_XTAL_FREQ 40
#define CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ 240
#define CONFIG_ESP_REV_MIN_FULL 0
#define CONFIG_LOG_DEFAULT_LEVEL 0
#define CONFIG_LOG_MAXIMUM_LEVEL 0
#define CONFIG_LOG_VERSION 1
#define CONFIG_ESP32S3_REV_MIN_FULL 0
#define CONFIG_SOC_XTAL_FREQ_MHZ 40
''')
    inc=['-I.','-I'+str(components/'esp_rom/esp32s3/include/esp32s3')]+['-I'+str(components/name/d) for name in
        'soc hal esp_common esp_rom esp_hw_support esp_system esp_hal_mspi log esp_mm xtensa heap esp_pm efuse'.split()
        for d in ['include','esp32s3/include','esp32s3/register','include/esp32s3','port/esp32s3/include','platform_port/include','esp32s3','include/port','mspi_timing_tuning/include']
        if (components/name/d).is_dir()]
run([tool('gcc'),'-Os','-std=gnu17','-DIDF_TARGET_ESP32S3','-DESP_PLATFORM','-DNDEBUG','-ffunction-sections','-fdata-sections','-mtext-section-literals','-mlongcalls',*inc,
     '-I'+str(components/'esp_hw_support/port/esp32s3'),'-I'+str(components/'esp_hw_support/port/include'),
     '-I'+str(components/'esp_hw_support/include/esp_private'),'-c','audio.c','clock.c'])
run([tool('g++'),*opts,'-c','game.cpp','entry.S'])
run([tool('size'),'game.o'])
run([tool('g++'),*opts,'-c','platform.cpp'])
run([tool('g++'),'-nostdlib','-Wl,--gc-sections,-Map=vc.map','-T','ram.ld','entry.o','platform.o','game.o','audio.o','clock.o','-L'+str(rom),'-T'+str(components/'soc/esp32s3/ld/esp32s3.peripherals.ld'),*['-Tesp32s3.rom'+x+'.ld' for x in ('','.libc','.libgcc','.newlib','.api')],'-lm','-lgcc','-o','vc.elf'])
run([tool('size'),'-A','vc.elf'])
if not esp.exists():os.environ['PYTHONPATH']=str(tmp/'ddtools')
run(([esp] if esp.exists() else [sys.executable,'-m','esptool'])+['--chip','esp32s3','elf2image','-o','VC-RAM.bin','vc.elf'])
raw=Path('VC-RAM.bin').read_bytes()
magic,n,_,_,entry=struct.unpack_from('<4BI',raw)
assert magic==233 and raw[12]==9 and n==2 and raw[23]==1 and hashlib.sha256(raw[:-32]).digest()==raw[-32:]
at=24;segments=[]
for i in range(n):
    a,size=struct.unpack_from('<II',raw,at);at+=8
    assert size%4==0 and at+size<=len(raw)
    if 0x40374000<=a<0x403cb700:
        assert a<=entry<a+size and a+size<=0x403cb700
    else:
        assert 0x3fc88000<=a<a+size<=0x3fcdb700
        a+=0x6f0000
    segments.append((a,a+size));at+=size
assert sorted(segments)[0][1]<=sorted(segments)[1][0]
print(len(raw),hashlib.sha256(raw).hexdigest())
if '--test' not in sys.argv:
    out=project/'BinDeck/Firmware';out.mkdir(parents=True,exist_ok=True)
    shutil.copy('VC-RAM.bin',out/'VC-RAM.bin')
