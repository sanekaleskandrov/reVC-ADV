// Standalone Cardputer ADV runtime. No flash mapping, flash writes or RTOS.
#include "game.h"
#include <cstdio>
#include <cstdarg>
#include <cstring>
extern "C" {
#include "board.h"
void gpio_matrix_in(uint32_t,uint32_t,bool);
void ets_update_cpu_frequency(uint32_t);
unsigned game_clock();
void sound_init();
unsigned sound_state();
bool sound_queue(const int16_t*,int);
void sound_pump();
bool sound_ready();
extern uint8_t bss_start[],bss_end[];
extern void (*init_start[])(),(*init_end[])();
int* __errno(){static int err;return &err;}
}
namespace {
constexpr unsigned sdBus=0x60024000,lcdBus=0x60025000;
void spi(unsigned bus,unsigned div){
    unsigned mask=bus==sdBus?BIT(6):BIT(16);
    REG(0x600c0018)|=mask;
    REG(0x600c0020)|=mask;REG(0x600c0020)&=~mask;
    REG(bus+0xe8)=7;
    REG(bus+8)=0;REG(bus+12)=((div-1)<<12)|((div/2-1)<<6)|(div-1);
    REG(bus+16)=BIT(27)|(bus==sdBus?(BIT(28)|1):0);
    REG(bus+20)=REG(bus+24)=0;REG(bus+32)=63;
    REG(bus+0x30)=7u<<29;REG(bus+0x30)=0;
}
INLINE void transfer(unsigned bus,int bits){
    REG(bus+28)=bits-1;REG(bus)=BIT(23);
    while(REG(bus)&BIT(23)){}
    REG(bus)=BIT(24);while(REG(bus)&BIT(24)){}
}
static uint8_t fastByte(uint8_t v){
    REG(sdBus+0x98)=v;transfer(sdBus,8);return REG(sdBus+0x98);
}
static void receiveBlock(uint8_t* out){
    sound_pump();
    for(int k=0;k<8;k++){
        for(int i=0;i<16;i++)REG(sdBus+0x98+4*i)=~0u;
        transfer(sdBus,512);
        for(int i=0;i<16;i++){
            uint32_t v=REG(sdBus+0x98+4*i);memcpy(out,&v,4);out+=4;
        }
    }
}
#include "sd.h"
// CMD18 keeps the card in a read transaction for a contiguous part of a
// cluster. CMD12 must be sent without deasserting CS, including its stuff byte.
static bool readMany(uint32_t first,uint8_t* out,unsigned n){
    feed();
    if(cmd(18,first)){deselect();return false;}
    unsigned k=0;
    for(;k<n;k++){
        int token=255;
        for(unsigned j=0;j<64000&&token==255;j++)token=fastByte(255);
        if(token!=254)break;
        receiveBlock(out+512*k);
        fastByte(255);fastByte(255);
    }
    fastByte(0x4c);
    for(int j=0;j<4;j++)fastByte(0);
    fastByte(1);fastByte(255);
    int r=255;
    for(int j=0;j<16&&(r&128);j++)r=fastByte(255);
    int busy=0;
    while(!fastByte(255)&&busy<64000)busy++;
    deselect();
    return k==n&&r==0&&busy<64000;
}
#include "fat.h"
#include "decklang.h"
int localeId;
#include "display.h"
void present(){
    low(SELECT);low(DC);REG(lcdBus+0x98)=0x2c;transfer(lcdBus,8);high(DC);
    auto p=reinterpret_cast<const uint32_t*>(screen);
    for(int left=sizeof screen/4;left>0;left-=16){
        if((left&255)<16)sound_pump();
        int n=left>16?16:left;
        for(int i=0;i<n;i++)REG(lcdBus+0x98+i*4)=*p++;
        transfer(lcdBus,n*32);
    }
    high(SELECT);high(LIGHT);
}
bool readKey(uint8_t& v){v=key();return true;}
#include "keys.inc"
// Index the short names once. Keep extents for seeks into city, voice and
// animation files. If the table fills, walk the remaining FAT chain on demand.
struct Extent {uint32_t first,n;};
struct Asset {char name[13];uint16_t begin,end;uint32_t size,first;};
struct Stream {Asset* a;uint32_t pos,cluster,index;};
Asset assets[54];
Extent runs[192];
Stream streams[14];
unsigned used,runCount;
bool indexDir(uint32_t c,int depth){
    if(depth==0)localeId=deckLanguage();
    for(unsigned hops=0;clusterOK(c)&&hops<64;hops++,c=next(c)){
        for(unsigned j=0;j<spc;j++){
            if(!sector(lba(c)+j,chunk))return false;
            for(unsigned k=0;k<512;k+=32){
                auto d=chunk+k;
                if(!*d)return depth==2;
                if(*d==229||(d[11]&14))continue;
                uint32_t first=((le16(d+20)&4095)<<16)|le16(d+26);
                if(!clusterOK(first))continue;
                char path[13];shortName(d,path);
                if(depth<2){
                    if((d[11]&16)&&equal(path,depth?"VC":"GAMES"))return indexDir(first,depth+1);
                    continue;
                }
                if((d[11]&16)||used>=54)continue;
                auto& a=assets[used++];strcpy(a.name,path);
                a.size=le32(d+28);a.first=first;a.begin=runCount;
                for(unsigned left=a.size?1+(a.size-1)/(512*spc):0;left&&clusterOK(first);--left){
                    if(runCount>a.begin&&runs[runCount-1].first+runs[runCount-1].n==first)runs[runCount-1].n++;
                    else if(runCount<192)runs[runCount++]={first,1};
                    else break;
                    if(left>1)first=next(first);
                }
                a.end=runCount;
            }
        }
    }
    return depth==2&&c>=0xffffff8;
}
uint32_t cluster(Stream& s,uint32_t idx){
    if(idx==s.index)return s.cluster;
    auto& a=*s.a;
    uint32_t off=idx;
    for(int j=a.begin;j<a.end;j++){
        auto& e=runs[j];
        if(off<e.n){s.index=idx;return s.cluster=e.first+off;}
        off-=e.n;
    }
    if(s.index>idx){s.index=0;s.cluster=a.first;}
    while(s.index<idx&&clusterOK(s.cluster)){s.cluster=next(s.cluster);s.index++;}
    return s.cluster;
}
uint32_t cached;
unsigned sdReads;
static unsigned multiReads,failedRuns,readCycles;
unsigned mhz;
unsigned cycles(){unsigned n;asm volatile("rsr.ccount %0":"=a"(n));return n;}
void status(const char* label,int n){
    char msg[60];strncpy(msg,label,40);msg[40]=0;
    strcat(msg," ");decimal(msg+strlen(msg),n);usb(msg);
}
}
int systemLocale(){return localeId;}
extern "C" FILE* fopen(const char* path,const char* mode){
    if(*mode!='r'||strncmp(path,"/games/VC/",10))return nullptr;
    for(unsigned i=0;i<used;i++)if(equal(assets[i].name,path+10)){
        for(auto& s:streams)if(!s.a){
            s={assets+i,0,assets[i].first,0};return reinterpret_cast<FILE*>(&s);
        }
    }
    return nullptr;
}
extern "C" int fclose(FILE* f){reinterpret_cast<Stream*>(f)->a=nullptr;return 0;}
extern "C" long ftell(FILE* f){return reinterpret_cast<Stream*>(f)->pos;}
extern "C" int fseek(FILE* f,long off,int whence){
    auto& s=*reinterpret_cast<Stream*>(f);
    auto pos=off+(whence==SEEK_SET?0:whence==SEEK_END?s.a->size:s.pos);
    if(pos>s.a->size)return -1;
    s.pos=pos;return 0;
}
extern "C" size_t fread(void* dst,size_t unit,size_t n,FILE* f){
    if(!unit)return 0;
    auto& s=*reinterpret_cast<Stream*>(f);
    auto out=static_cast<uint8_t*>(dst);
    auto avail=(s.a->size-s.pos)/unit;
    unsigned amount=(n<avail?n:avail)*unit,done=0;
#ifdef DECK_TEST
    unsigned start=cycles();
#endif
    while(done<amount){
        uint32_t i=s.pos/512,c=cluster(s,i/spc);
        if(!clusterOK(c))break;
        unsigned block=lba(c)+i%spc,offset=s.pos%512,take=512-offset;
        if(take>amount-done)take=amount-done;
        if(take==512){
            unsigned blocks=(amount-done)/512,left=spc-i%spc;
            if(blocks>left)blocks=left;
            if(blocks>32)blocks=32;
            if(blocks>1&&failedRuns<3&&readMany(block,out+done,blocks)){
                multiReads++;sdReads+=blocks;take=512*blocks;
            }else{
                if(blocks>1&&failedRuns<3)failedRuns++;
                sdReads++;
                if(!sector(block,out+done))break;
            }
        }else{
            if(cached!=block){
                sdReads++;
                cached=0;if(!sector(block,chunk))break;cached=block;
            }
            memcpy(out+done,chunk+offset,take);
        }
        done+=take;s.pos+=take;
    }
#ifdef DECK_TEST
    readCycles+=cycles()-start;
#endif
    return done/unit;
}
// Only touch two preallocated sectors with the expected private signatures.
// The FAT, directory, legacy saves and other assets are never written here.
bool saveRecord(int slot,const void* header,const void* inventory,bool english){
    if(unsigned(slot)>1||spc<2)return false;
    auto fp=fopen("/games/VC/ramvc.sav","rb");
    if(!fp)return false;
    auto a=reinterpret_cast<Stream*>(fp)->a;
    fclose(fp);
    if(a->size!=1024||!clusterOK(a->first)||next(a->first)<0xffffff8u)return false;
    uint32_t block=lba(a->first)+slot;
    alignas(4) uint8_t data[512];
    if(!sector(block,data)||memcmp(data+496,"REVC-ADV-RAM-V1",15)||data[511]!=slot)return false;
    memcpy(data,header,16);memcpy(data+16,inventory,160);
    memcpy(data+176,english?"VCEN":"VCRU",4);
    cached=0;
    if(cmd(24,block)){deselect();return false;}
    xfer(255);xfer(254);
    for(auto byte:data)xfer(byte);
    xfer(255);xfer(255);
    bool ok=(xfer(255)&31)==5;
    unsigned t=cycles();
    while(!xfer(255))if(cycles()-t>mhz*500000){ok=false;break;}
    deselect();
    return ok&&sector(block,chunk)&&!memcmp(data,chunk,512);
}
extern "C" int vc_format(char* dst,size_t n,const char* fmt,...){
    va_list ap;va_start(ap,fmt);unsigned len=0;
    auto put=[&](char c){if(len+1<n)dst[len]=c;len++;};
    while(*fmt){
        if(*fmt!='%'){put(*fmt++);continue;}
        ++fmt;int width=0;bool left=*fmt=='-';if(left)fmt++;
        char pad=*fmt=='0'?'0':' ';
        while(*fmt>='0'&&*fmt<='9')width=width*10+*fmt++-'0';
        char what=*fmt++;
        if(what=='s'){
            auto t=va_arg(ap,const char*);width-=strlen(t);
            if(!left)while(width-->0)put(' ');
            while(*t)put(*t++);
            if(left)while(width-->0)put(' ');
            continue;
        }
        if(what=='%'){put('%');continue;}
        unsigned v=va_arg(ap,unsigned),radix=what=='X'?16:10;
        if(what=='d'&&int(v)<0){put('-');v=0-v;width--;}
        char tmp[11];int i=0;
        do{tmp[i++]="0123456789ABCDEF"[v%radix];v/=radix;}while(v);
        while(width-->i)put(pad);
        while(i)put(tmp[--i]);
    }
    va_end(ap);if(n)dst[len<n?len:n-1]=0;return len;
}
// SCM uses these pages only until releaseNodes(). The same space is then
// handed out to the street cache, with no permanent heap reservation.
void* bootGraphPage(unsigned page){
    if(page>=2)return nullptr;
    uintptr_t base=reinterpret_cast<uintptr_t>(bss_end)+16384*page;
    return base+16384<=0x3fcec000?reinterpret_cast<void*>(base):nullptr;
}
void* cacheAlloc(size_t n){
    static uintptr_t top=reinterpret_cast<uintptr_t>(bss_end);
    if(n>8192||top+n>0x3fcec000)return nullptr;
    auto p=reinterpret_cast<void*>(top);top+=(n+3)&~3u;memset(p,0,n);return p;
}
void flushDisplay(int){}
static bool loadingGraph;
void progress(int pct){loadingGraph=pct==23;loading(pct);present();status("VC LOAD",pct);}
static bool speaker;
static unsigned sent;
static bool initSound(){
    if(mhz<160)return false;
    pin(41,true,false,false);pin(42,true,false,false);pin(43,true,false,false);
    gpio_matrix_out(41,28,0,0);gpio_matrix_out(43,29,0,0);gpio_matrix_out(42,30,0,0);
    sound_init();
    const uint8_t regs[][2]={{0,0x80},{1,0xb5},{2,0x18},{0x0d,1},{0x12,0},{0x13,0x10},{0x32,0xad},{0x37,8}};
    for(auto& r:regs){
        startI2C();
        bool ok=sendI2C(0x30)&&sendI2C(r[0])&&sendI2C(r[1]);
        stopI2C();
        if(!ok)return false;
    }
    return true;
}
bool playSamples(const int16_t* p,int n){
    if(!speaker)return false;
    unsigned t=cycles();
    while(!sound_queue(p,n)){
        if(cycles()-t>mhz*120000)return false;
        ets_delay_us(100);
    }
    sent+=n;return true;
}
namespace FX {bool canMix(){return speaker&&sound_ready();}}
int effectSamples(const int16_t* p,int n){
    if(!speaker)return n;
    if(!sound_queue(p,n))return 0;
    sent+=n;return n;
}
void voiceEvent(int n){usb(n<0?"VOICE OFF":"VOICE PLAY");}
void traceVC(int n){status("SCM",n);}
#ifdef DECK_TEST
extern "C" int debugVC(int);
static unsigned times[10],mark;
void markTime(int n){
    unsigned t=cycles();
    if(n>=0)times[n]=(t-mark)/mhz;
    mark=t;
}
#endif
extern "C" void vc_boot(){
    memset(bss_start,0,bss_end-bss_start);
    for(auto p=init_start;p<init_end;p++)(*p)();
    feed();
    mhz=game_clock();
    ets_update_cpu_frequency(mhz);
    status("VC RAM MHz",mhz);
    lcdInit();spi(lcdBus,2);gpio_matrix_out(SCK,66,0,0);gpio_matrix_out(DATA,68,0,0);
    progress(3);
    const char* fault=!initKeys()?"KEYBOARD":!startSD()?"SDHC INIT":nullptr;
    if(!fault){
        spi(sdBus,4);gpio_matrix_out(CLK,101,0,0);gpio_matrix_out(MOSI,103,0,0);gpio_matrix_in(MISO,102,0);
        if(!mount())fault="FAT32 REQUIRED";
        else if(!indexDir(root,0)||!used)fault="CHECK GAMES VC";
    }
    if(fault){bootError(fault);present();usb(fault);}
    else {progress(16);status("MHz",mhz);status("Files",used);
        speaker=initSound();status("Codec",speaker);}
    unsigned last=cycles(),start=last,frames=0,boot=last;
    bool started=false;
    for(;;){
        feed();sound_pump();unsigned now=cycles();
        unsigned buttons=input();
#ifdef DECK_TEST
        int cmdByte=rx();
        if(cmdByte=='~'){
            // ROM load-ram may leave forced download enabled. Model a
            // normal flash boot for this USB-only reset test.
            status("USB boot flag",REG(0x6000812c)&1u);
            REG(0x6000812c)&=~1u;
            buttons|=Pause|Reset;
        }
#endif
        if((buttons&(Pause|Reset))==(Pause|Reset))software_reset();
        if(fault){ets_delay_us(50000);continue;}
#ifndef DECK_TEST
        int cmdByte=rx();
#else
        if(cmdByte=='U'){
            status("road test",debugVC('U'));
            buttons=Pause;
        }
        if(cmdByte==' ')buttons|=Hand;
        if(cmdByte=='F')buttons|=Use;
        if(cmdByte=='W')buttons|=Gas;
        if(cmdByte=='P')buttons|=SaveGame;
        if(cmdByte=='E')buttons|=Pause;
        if(cmdByte=='I')buttons|=DoorKey;
        if(cmdByte=='A')buttons|=Action;
        if(cmdByte=='N')buttons|=Start;
        if(cmdByte=='J')buttons|=Brake;
        if(cmdByte=='K')buttons|=NextWeapon;
        static int heldFrames,heldButton;
        if(cmdByte=='['||cmdByte==']'){
            heldFrames=22;heldButton=cmdByte=='['?LookLeft:LookRight;
        }
        if(cmdByte=='V'||cmdByte=='L'||cmdByte=='D')status("Driver",debugVC(cmdByte));
        if(cmdByte=='Z'||cmdByte=='M'||cmdByte=='Y'){
            heldFrames=0;
            status("vehicle",debugVC(cmdByte));
            if(cmdByte=='Z')buttons|=Horn;
            if(cmdByte=='Y'){heldFrames=54;heldButton=Gas|Hand;}
        }
        if(cmdByte=='G'||cmdByte=='S'||cmdByte=='B'){
            heldFrames=cmdByte=='B'?48:96;
            heldButton=cmdByte=='S'?Brake:cmdByte=='B'?Right:Gas;
            start=cycles();frames=0;
        }
        if(heldFrames>0){buttons|=heldButton;heldFrames--;}
        if(cmdByte=='T'){
            for(int i=0;i<10;i++)status("us",times[i]);
            status("sectors",sdReads);
            status("SD us",readCycles/mhz);status("multi",multiReads);status("fail",failedRuns);
            status("runs",runCount);status("pose",debugVC('C'));status("cells",debugVC('H'));
            if(speaker){status("DMA",sound_state());status("samples",sent);}
            status("engine",debugVC('e'));status("siren",debugVC('s'));status("event",debugVC('f'));
            status("save",debugVC('T'));status("x10",debugVC('X'));status("room",debugVC('R'));
        }
#endif
        sdReads=multiReads=readCycles=0;
        tick(buttons,float(now-last)/(mhz*1000000.f));last=now;
        if(!started&&!loadingGraph){
            started=true;status("first frame ms",(cycles()-boot)/(mhz*1000));
            frames=0;start=cycles();
        }
        if(!loadingGraph)present();
        frames++;
#ifdef DECK_TEST
        markTime(9);
#endif
        if(cmdByte=='!' ){
            usb("VC RGB565");
            auto data=reinterpret_cast<uint8_t*>(screen);
            for(unsigned k=0;k<sizeof screen;k+=60){
                unsigned t=cycles();
                while(!(USB(4)&2)&&cycles()-t<mhz*50000){}
                if(!(USB(4)&2))break;
                for(int j=0;j<60;j++)USB(0)=data[k+j];
                USB(4)=1;
            }
        }else if(cmdByte=='?'||(started&&frames>=32)){
            status(gameStatus(),(cycles()-start)/(mhz*1000)/frames);start=cycles();frames=0;
        }
    }
}
