#include "game.h"
#include <cstdio>
#include <cstring>
#include <cmath>
#include <algorithm>
#include <new>
#define GTA_PC
#include "ScriptCommands.h"
using namespace std;
using int32=int32_t;using uint32=uint32_t;using int16=int16_t;using uint16=uint16_t;
#ifdef ESP_PLATFORM
#include <unistd.h>
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#define SD_ROOT "/sd/"
#else
#define SD_ROOT "SD/"
#endif
// Select one complete directory once. Do not mix assets or saves between copies.
static const char* dataDir;
#ifdef ESP_PLATFORM
uint32_t timings[10];
static unsigned stamp;
static void markTime(int n){
    unsigned t=esp_timer_get_time();
    if(n>=0)timings[n]+=t-stamp;
    stamp=t;
}
struct ReadTime{
    unsigned start=esp_timer_get_time();
    ~ReadTime(){if(xPortGetCoreID()==0)timings[9]+=unsigned(esp_timer_get_time())-start;}
};
#else
static void markTime(int){}
#endif
static FILE* openData(const char* name,const char* mode="rb"){
    char path[48];
    if(!dataDir||snprintf(path,sizeof path,"%s%s",dataDir,name)>=int(sizeof path))return nullptr;
    return fopen(path,mode);
}
// Use the card's multi-sector read path for bulk assets. Each stream here
// uses only the descriptor API on-device, so stdio cannot retain a stale offset.
static bool bulkRead(FILE* f,void* dest,size_t n,long pos=-1){
    if(!f)return false;
#ifdef ESP_PLATFORM
    ReadTime rt;
    int fd=fileno(f);
    return (pos<0||lseek(fd,pos,SEEK_SET)==pos)&&read(fd,dest,n)==ssize_t(n);
#else
    return (pos<0||!fseek(f,pos,SEEK_SET))&&fread(dest,1,n,f)==n;
#endif
}
static bool missingCore;
static bool findData(){
    missingCore=false;
    for(auto dir:{SD_ROOT "games/VC/",SD_ROOT "games/",SD_ROOT "VC/"}){
        dataDir=dir;
        bool complete=true;
        for(auto name:{"main.scm","city.bin","cars.bin","graph.bin","horizon.bin","intro.gxt","map.bin","people.bin",
                       "player.dff","player.raw","poses.bin","story.bin","suit.bin","work.bin","core.bin"}){
            FILE* f=openData(name);
            if(!f){missingCore|=!strcmp(name,"core.bin");complete=false;break;}
            fclose(f);
        }
        if(complete)return true;
    }
    dataDir=nullptr;return false;
}
alignas(4) uint16 screen[135][240];
static const char* error=nullptr;
static void fail(const char* msg){if(!error)error=msg;}
struct CTheScripts {
    static inline FILE* file;
    static inline uint32 base=~0u,end=0,limit=0,globals=0;
    static inline uint8_t page[1024];
    static uint32 GetSizeOfVariableSpace(){return globals;}
    static int8_t Read1ByteFromScript(uint32* ip){
        if(error||*ip>=limit){fail("SCM bounds");return 0;}
        if(*ip<base||*ip>=end){
            base=*ip&~1023u;
            if(fseek(file,base,SEEK_SET)){fail("SCM seek");return 0;}
            end=base+fread(page,1,sizeof page,file);
            if(*ip>=end){fail("SCM short");return 0;}
        }
        return int8_t(page[(*ip)++-base]);
    }
    static int16 Read2BytesFromScript(uint32* p){
        uint16 a=uint8_t(Read1ByteFromScript(p));
        return int16(a|(uint16(uint8_t(Read1ByteFromScript(p)))<<8));
    }
    static int32 Read4BytesFromScript(uint32* p){
        uint32 a=uint16(Read2BytesFromScript(p));
        return int32(a|(uint32(uint16(Read2BytesFromScript(p)))<<16));
    }
    static uint32 word(uint32 p){return Read4BytesFromScript(&p);}
};
using S=CTheScripts;
static int32 vars[8600],ScriptParams[13];
static bool cacheActive;
constexpr int liveGlobals=10240;
struct Marker{float pos[3];int sprite;};
static Marker markers[32];
static int numMarkers;
struct Restart{float pos[3],heading;};
static Restart restarts[3][16];
static int numRestarts[3];
struct Zone{char label[9];int16 values[2][4][11];};
static Zone zones[48];
static int numZones;
static int gangVehicle[9];
static int gangWeapons[9][2],gangAttack[9],threat[32];
#include "scenedata.inc"
static int phoneCount,missionFlag;
static uint16 markerGen[32];
static bool liveSlot(uint16 i){
    return !cacheActive||i<1280||(i>=8440&&i<8464);
}
static int32 readVar(uint16 idx){
    if(idx%4||idx>=S::globals||!liveSlot(idx)){fail("Bad variable");return 0;}
    return vars[idx/4];
}
struct CRunningScript{
    uint32 ip=0,at=0,cmd=0,count=0,missionTable=0,missionCount=0,mainSize=0;
    uint32 blockEnd=0,resume=0,waitMs=0;
    bool waiting=false,ignorePlayer=false,playerControl=true,streaming=true,rubbish=true,adapted=false;
    int32 m_anLocalVariables[18]={};
    char name[9]={};
    bool m_bNotFlag=false,death=false;
    int hour=0,minute=0,wanted=0,total=0,progress=0,packages=0;
    float scene[3]={},spawn[3]={},collision[2]={},fade=0;
    void CollectParameters(uint32*,int16);
    uint32 dest(){
        if(S::Read1ByteFromScript(&ip)!=2)fail("Bad output");
        uint16 i=S::Read2BytesFromScript(&ip);
        if(i<8||i%4||i>=S::globals||!liveSlot(i)){fail("Bad output index");return 0;}
        return i/4;
    }
    void run();
    void execute();
} script;
#define ARRAY_SIZE(x) (sizeof(x)/sizeof(*x))
#define script_assert(x) do{if(!(x)){fail("SCM argument");return;}}while(0)
#include "args.inc"
struct XYZ{float x,y,z;};
#include "core.inc"
struct UV{uint16 u,v;};
struct Face{int a,b,c;};
// All supplied meshes have |b-a| and |c-a| <= 462. Bias the deltas by
// 512 to keep shifts unsigned and preserve the original winding and order.
static Face unpackFace(uint32 bits){
    int a=bits&2047;
    return {a,a+int((bits>>11)&1023)-512,a+int(bits>>21)-512};
}
// The player is projected only after the city and the pedestrians have been drawn.
union RenderScratch{XYZ points[1294];uint8_t tiles[24*544+24*160];uint8_t sprite[48][32];};
static RenderScratch scratch;
alignas(4) static uint16 zBuffer[160*90];
#include "paths.inc"
static auto& screenPoints=scratch.points;
static UV uv[1294];
static uint32 faces[1392];
static int vertices=1153,faceCount=1355;
alignas(4) static uint16 tex[128*128];
static bool loaded;
// Use the texture buffer as staging space before the skin texture arrives.
// RW UVs in all 13 supplied skins fit in [0,2); store 15 fractional bits.
static bool geometry(FILE* fp,long offset){
    static_assert(8*(ARRAY_SIZE(uv)+ARRAY_SIZE(faces))<=sizeof tex);
    if(!bulkRead(fp,tex,8*(vertices+faceCount),offset))return false;
    for(int i=0;i<vertices;i++){
        float xy[2];memcpy(xy,tex+4*i,8);
        if(!(xy[0]>=0&&xy[0]<2&&xy[1]>=0&&xy[1]<2))return false;
        uv[i]={uint16(min(65535.f,xy[0]*32768+.5f)),uint16(min(65535.f,xy[1]*32768+.5f))};
    }
    for(int i=0;i<faceCount;i++){
        auto p=tex+4*(vertices+i);
        int a=p[1],b=p[0],c=p[3];
        if(max({a,b,c})>=vertices||unsigned(b-a+512)>=1024||unsigned(c-a+512)>=1024)return false;
        faces[i]=uint32(a)|(uint32(b-a+512)<<11)|(uint32(c-a+512)<<21);
    }
    return true;
}
static void loadPlayer(){
    auto fp=openData("player.dff");
    if(!fp){fail("player.dff missing");return;}
    // Classic PC player clump, RW 3.3 geometry with surface properties.
    uint32 info[4]={};
    bool ok=bulkRead(fp,info,16,3193)&&info[0]==0x10037&&
        info[1]==1355&&info[2]==1153&&info[3]==1&&geometry(fp,3221)&&
        bulkRead(fp,tex,1153*sizeof(XYZ),3221+8*(1153+1355)+24);
    fclose(fp);
    if(!ok){fail("DFF layout");return;}
    for(int i=0;i<1153;i++){
        XYZ p;memcpy(&p,reinterpret_cast<uint8_t*>(tex)+i*sizeof(XYZ),sizeof p);
        if(!(fabsf(p.x)<4&&fabsf(p.y)<4&&fabsf(p.z)<4)){fail("DFF vertex");return;}
    }
    fp=openData("player.raw");
    if(!fp){fail("player.raw missing");return;}
    loaded=fread(tex,1,sizeof tex,fp)==sizeof tex;fclose(fp);
    if(!loaded)fail("Short texture");
}
static float scalar(int32 v){float f;memcpy(&f,&v,4);return f;}
struct MissionObject{XYZ pos;float heading;int16 model;uint8_t area;bool cleanup,collision,dynamic;};
static MissionObject objects[56];
struct Generator{XYZ pos;float heading;int16 model,settings[7],uses;};
static Generator generators[176];
struct Garage{float coords[8];int kind,capacity;bool rotate,noCamera;};
static Garage garages[24];
static int garageCount;
struct Pickup{XYZ pos;int16 model,kind,ammo;};
static Pickup pickups[240];
struct Property{char key[9];int price;};
static Property properties[16];
static int propertyCount;
struct SetPiece{int type;float coordinates[12];};
static SetPiece pieces[36];
static int pieceCount;
static bool initialDone;
struct TextKey{uint32 offset;char key[8];};
static TextKey textKeys[80];
static int keyCount;
static void openText(const char* label){
    if(strcmp(label,"INTRO")){fail("Text label");return;}
    FILE* fp=openData("intro.gxt");
    if(!fp){fail("Missing GXT");return;}
    uint32 head[4],data[2];
    bool ok=fread(head,1,16,fp)==16&&!memcmp(head,"INTRO\0\0\0TKEY",12)
        &&head[3]<=sizeof textKeys&&head[3]%12==0&&fread(textKeys,1,head[3],fp)==head[3]
        &&fread(data,1,8,fp)==8&&!memcmp(data,"TDAT",4)&&data[1]<=65536;
    if(ok){
        keyCount=head[3]/12;
        ok=!fseek(fp,0,SEEK_END)&&ftell(fp)==long(24+head[3]+data[1]);
        for(int i=0;i<keyCount;i++)if(textKeys[i].offset>=data[1]||textKeys[i].offset%2)ok=false;
    }
    fclose(fp);if(!ok)fail("Bad GXT");
}
struct ObjectPath{
    float length=0,speed=1,total=0;
    int handles[6]={},used=0;
} path;
static int objectCount,genCount,pickCount;
static void loadLanguage();
void CRunningScript::run(){
    if(!findData()){fail(missingCore?"MISSING CORE.BIN":"SD CHECK GAMES VC");return;}
    if(!Core::header()){fail("Bad core.bin");return;}
    loadLanguage();
    ::progress(23);
    if(!startGraph()){fail("Bad graph.bin");return;}
    ::progress(36);
    S::file=openData("main.scm");
    if(!S::file){fail("No main.scm");return;}
    fseek(S::file,0,SEEK_END);
    long length=ftell(S::file);
    if(length!=1269133)fail("SCM version");
    S::limit=1269133;
    S::globals=S::word(3);
    if(S::globals<8||S::globals>sizeof vars||S::globals%4)fail("Globals size");
    uint32 table=S::word(S::globals+3);
    // Negative model parameters index the SCM's 24-byte model names.
    for(int id:{18,86}){
        uint32 pos=S::globals+12+24*id;
        const char* name=id==18?"BODYARMOUR":"HEALTH";
        for(size_t j=0;j<=strlen(name);j++)if(S::Read1ByteFromScript(&pos)!=name[j])fail("SCM models");
    }
    mainSize=S::word(table+8);missionCount=S::word(table+16)&65535;missionTable=table+20;
    if(mainSize>=S::limit||missionCount>120||missionTable+4*missionCount>mainSize)fail("SCM table");
    for(uint32 i=0;i<missionCount&&!error;i++){
        auto a=S::word(missionTable+4*i);
        if(a<mainSize||a>=S::limit||(i&&a<=S::word(missionTable+4*i-4)))fail("Mission offset");
    }
    if(!error&&(fseek(S::file,8,SEEK_SET)||fread(vars+2,1,S::globals-8,S::file)!=S::globals-8))fail("SCM globals");
    blockEnd=mainSize;
    execute();
}
void CRunningScript::execute(){
    waiting=false;
    while(!error&&count<10000){
        if(ip>=blockEnd){fail("Script end");break;}
        at=ip;
        cmd=uint16(S::Read2BytesFromScript(&ip));
        m_bNotFlag=cmd&0x8000;cmd&=0x7fff;
        auto get=[&](int n){CollectParameters(&ip,n);return ScriptParams[0];};
        switch(cmd){
        case COMMAND_NOP:break;
        case COMMAND_LOAD_SPLASH_SCREEN:{
            char label[9]={};for(int i=0;i<8;i++)label[i]=S::Read1ByteFromScript(&ip);
            if(strcmp(label,"INTRO1")||at!=235253||strcmp(name,"INTRO")){fail("Splash label");break;}
            // Suspend normal execution here. story.inc dispatches only verified
            // gameplay sections; it never runs the PC cinematic instructions.
            adapted=!error;
            fclose(S::file);S::file=nullptr;
#ifndef ESP_PLATFORM
            printf("SCM %u: INTRO1, adapted mode after %u instructions\n",unsigned(at),unsigned(count));
#endif
            return;}
        case COMMAND_LOAD_MISSION_TEXT:{
            char label[9]={};for(int i=0;i<8;i++)label[i]=S::Read1ByteFromScript(&ip);
            openText(label);break;}
        case COMMAND_MAKE_PLAYER_SAFE_FOR_CUTSCENE:
            if(get(1)!=0)fail("Player index");
            else{ignorePlayer=true;playerControl=false;}
            break;
        case COMMAND_WAIT:{
            int ms=get(1);
            if(!error){waitMs=max(0,ms);count++;waiting=true;return;}
            break;}
        case COMMAND_SET_EVERYONE_IGNORE_PLAYER:get(2);ignorePlayer=ScriptParams[1]!=0;break;
        case COMMAND_SET_PLAYER_CONTROL:get(2);playerControl=ScriptParams[1]!=0;break;
        case COMMAND_SWITCH_STREAMING:streaming=get(1)!=0;break;
        case COMMAND_SWITCH_RUBBISH:rubbish=get(1)!=0;break;
        case COMMAND_GOTO:{int v=get(1);if(v<0)fail("Local goto");else ip=v;break;}
        case COMMAND_SCRIPT_NAME:
            for(int i=0;i<8;i++)name[i]=S::Read1ByteFromScript(&ip);
#ifndef ESP_PLATFORM
            printf("Script %.8s @ %u\n",name,unsigned(at));
#endif
            break;
        case COMMAND_DO_FADE:get(2);fade=ScriptParams[1];break;
        case COMMAND_SET_TOTAL_NUMBER_OF_MISSIONS:total=get(1);break;
        case COMMAND_SET_PROGRESS_TOTAL:progress=get(1);break;
        case COMMAND_SET_MAX_WANTED_LEVEL:wanted=get(1);break;
        case COMMAND_SET_COLLECTABLE1_TOTAL:packages=get(1);break;
        case COMMAND_SET_DEATHARREST_STATE:death=get(1)==1;break;
        case COMMAND_SET_TIME_OF_DAY:hour=get(2);minute=ScriptParams[1];break;
        case COMMAND_REQUEST_COLLISION:get(2);memcpy(collision,ScriptParams,8);break;
        case COMMAND_LOAD_SCENE:get(3);memcpy(scene,ScriptParams,12);break;
        case COMMAND_CREATE_PLAYER:{
            int id=get(4);if(id!=0){fail("Player index");break;}
            memcpy(spawn,ScriptParams+1,12);loadPlayer();vars[dest()]=id;break;}
        case COMMAND_GET_PLAYER_CHAR:if(get(1)!=0||!loaded)fail("Player handle");else vars[dest()]=1;break;
        case COMMAND_LOAD_AND_LAUNCH_MISSION_INTERNAL:{
            uint32 i=get(1);
            if(i>=missionCount||resume){fail("Mission index");break;}
            resume=ip;
            memset(m_anLocalVariables,0,sizeof m_anLocalVariables);
            ip=S::word(missionTable+4*i);
            blockEnd=i+1<missionCount?S::word(missionTable+4*i+4):S::limit;
            break;}
        case COMMAND_TERMINATE_THIS_SCRIPT:
            if(!resume){fail("Main ended");break;}
            if(!strcmp(name,"INITIAL"))initialDone=true;
            ip=resume;resume=0;blockEnd=mainSize;strcpy(name,"MAIN");break;
        case COMMAND_ADD_SET_PIECE:
            if(pieceCount>=int(ARRAY_SIZE(pieces))){fail("Set piece pool");break;}
            pieces[pieceCount].type=get(13);
            memcpy(pieces[pieceCount++].coordinates,ScriptParams+1,48);break;
        case COMMAND_GRAB_PHONE:{
            get(2);auto d=dest();float best=10000.f;int nearest=-1;
            for(int i=phoneCount;i<int(ARRAY_SIZE(phones));i++){
                float x=phones[i][0]-scalar(ScriptParams[0]),y=phones[i][1]-scalar(ScriptParams[1]);
                if(x*x+y*y<best){nearest=i;best=x*x+y*y;}
            }
            if(nearest<0){fail("Phone position");break;}
            swap(phones[nearest],phones[phoneCount]);vars[d]=phoneCount++;break;}
        case COMMAND_DECLARE_MISSION_FLAG:missionFlag=4*dest();break;
        case COMMAND_SET_VAR_INT_TO_CONSTANT:
        case COMMAND_SET_VAR_INT:case COMMAND_SET_VAR_FLOAT:case COMMAND_SET_VAR_FLOAT_TO_VAR_FLOAT:{
            auto d=dest();vars[d]=get(1);break;}
        case COMMAND_DIV_FLOAT_VAR_BY_VAL:{
            auto d=dest();float divisor=scalar(get(1));
            if(!divisor){fail("Divide by zero");break;}
            float value=scalar(vars[d])/divisor;memcpy(vars+d,&value,4);break;}
        case COMMAND_REMOVE_BLIP:{
            uint32 handle=get(1),index=handle&65535;
            if(index<ARRAY_SIZE(markers)&&markerGen[index]==handle>>16&&markers[index].sprite){
                markers[index].sprite=0;numMarkers--;}
            break;}
        case COMMAND_ADD_SPRITE_BLIP_FOR_COORD:
        case COMMAND_ADD_SPRITE_BLIP_FOR_CONTACT_POINT:case COMMAND_ADD_SHORT_RANGE_SPRITE_BLIP_FOR_CONTACT_POINT:
        case COMMAND_ADD_SHORT_RANGE_SPRITE_BLIP_FOR_COORD:{
            get(4);auto d=dest();
            if(numMarkers>=32){fail("Radar full");break;}
            int i=0;while(i<32&&markers[i].sprite)i++;
            if(i==32){fail("Radar index");break;}
            Marker& m=markers[i];
            memcpy(m.pos,ScriptParams,12);m.sprite=ScriptParams[3];
            vars[d]=(++markerGen[i]<<16)|i;numMarkers++;break;}
        case COMMAND_ADD_HOSPITAL_RESTART:case COMMAND_ADD_POLICE_RESTART:case COMMAND_SET_SHORTCUT_PICKUP_POINT:{
            int kind=cmd==COMMAND_ADD_HOSPITAL_RESTART?0:cmd==COMMAND_ADD_POLICE_RESTART?1:2;
            if(numRestarts[kind]>=16){fail("Restarts full");break;}
            get(4);memcpy(&restarts[kind][numRestarts[kind]++],ScriptParams,16);break;}
        case COMMAND_SET_ZONE_PED_INFO:case COMMAND_SET_ZONE_CAR_INFO:
        case COMMAND_SET_ZONE_CIVILIAN_CAR_INFO:case COMMAND_SET_ZONE_GROUP:{
            char label[9]={};for(int i=0;i<8;i++)label[i]=S::Read1ByteFromScript(&ip);
            int id=0;while(id<numZones&&strcmp(zones[id].label,label))id++;
            if(id==int(ARRAY_SIZE(zones))){fail("Zones full");break;}
            if(id==numZones){memcpy(zones[id].label,label,9);numZones++;}
            int kind=cmd==COMMAND_SET_ZONE_PED_INFO?0:cmd==COMMAND_SET_ZONE_CAR_INFO?1:cmd==COMMAND_SET_ZONE_CIVILIAN_CAR_INFO?2:3;
            int n=kind==3?2:12,day=get(n);
            if(day<0||day>1){fail("Zone time");break;}
            for(int i=1;i<n;i++)zones[id].values[day][kind][i-1]=ScriptParams[i];
            break;}
        case COMMAND_SWITCH_PED_ROADS_OFF:case COMMAND_SWITCH_PED_ROADS_ON:
        case COMMAND_SWITCH_ROADS_OFF:case COMMAND_SWITCH_ROADS_ON:
            get(6);
            if(!error)switchArea(cmd==COMMAND_SWITCH_PED_ROADS_OFF||cmd==COMMAND_SWITCH_PED_ROADS_ON,
                                cmd==COMMAND_SWITCH_PED_ROADS_OFF||cmd==COMMAND_SWITCH_ROADS_OFF);
            break;
        case COMMAND_SET_GANG_WEAPONS:case COMMAND_SET_GANG_ATTACK_PLAYER_WITH_COPS:{
            int g=get(cmd==COMMAND_SET_GANG_WEAPONS?3:2);
            if(unsigned(g)>=9){fail("Gang index");break;}
            if(cmd==COMMAND_SET_GANG_WEAPONS)memcpy(gangWeapons[g],ScriptParams+1,8);
            else gangAttack[g]=!!ScriptParams[1];
            break;}
        case COMMAND_SET_THREAT_FOR_PED_TYPE:{
            int t=get(2);if(unsigned(t)>=32)fail("Ped index");else threat[t]|=ScriptParams[1];break;}
        case COMMAND_SET_GANG_CAR_MODEL:{
            int gang=get(2);
            if(gang<0||gang>=9){fail("Gang index");break;}
            gangVehicle[gang]=ScriptParams[1];break;}
        case COMMAND_INITIALISE_OBJECT_PATH:{
            int which=get(2);auto d=dest();
            if(which!=0||path.total!=0){fail("Object path");break;}
            path.length=scalar(ScriptParams[1]);
            Core::Path spath;
            if(!Core::block(spath,sizeof spath,Core::pathSector,Core::pathIndex)){fail("Core path");break;}
            for(unsigned i=1;i<ARRAY_SIZE(spath);i++){
                float dist=0;
                for(int j=0;j<3;j++){float delta=spath[i][j]-spath[i-1][j];dist+=delta*delta;}
                path.total+=sqrtf(dist);
            }
            vars[d]=0;break;}
        case COMMAND_START_OBJECT_ON_PATH:{
            int id=get(2);
            if(ScriptParams[1]!=0||path.used>=6||id<257||id/256>objectCount){fail("Path object");break;}
            path.handles[path.used++]=id;break;}
        case COMMAND_SET_OBJECT_PATH_SPEED:
            if(get(2)!=0)fail("Path speed");else path.speed=scalar(ScriptParams[1]);
            break;
        case COMMAND_CREATE_OBJECT_NO_OFFSET:{
            get(4);auto d=dest();
            if(objectCount==int(ARRAY_SIZE(objects))){fail("Object pool");break;}
            auto& o=objects[objectCount];o.model=ScriptParams[0];
            memcpy(&o.pos,ScriptParams+1,12);o.cleanup=true;o.collision=true;
            vars[d]=(++objectCount)*256+1;
            break;}
        case COMMAND_DONT_REMOVE_OBJECT:case COMMAND_SET_OBJECT_HEADING:case COMMAND_ROTATE_OBJECT:
        case COMMAND_SET_OBJECT_AREA_VISIBLE:case COMMAND_SET_OBJECT_COLLISION:case COMMAND_SET_OBJECT_DYNAMIC:{
            int id=get(cmd==COMMAND_ROTATE_OBJECT?4:cmd==COMMAND_DONT_REMOVE_OBJECT?1:2);
            if(id<257||id/256>objectCount||id%256!=1){fail("Object handle");break;}
            auto& o=objects[id/256-1];int n=ScriptParams[1];
            if(cmd==COMMAND_DONT_REMOVE_OBJECT)o.cleanup=false;
            if(cmd==COMMAND_SET_OBJECT_HEADING)o.heading=scalar(n);
            if(cmd==COMMAND_ROTATE_OBJECT){
                float delta=remainderf(scalar(n)-o.heading,360.f),speed=fabsf(scalar(ScriptParams[2]));
                if(ScriptParams[3]){fail("Rotate collision");break;}
                o.heading+=clamp(delta,-speed,speed);
            }
            if(cmd==COMMAND_SET_OBJECT_AREA_VISIBLE)o.area=n;
            if(cmd==COMMAND_SET_OBJECT_COLLISION)o.collision=n;
            if(cmd==COMMAND_SET_OBJECT_DYNAMIC)o.dynamic=n;
            break;}
        case COMMAND_SET_GARAGE:{
            get(9);auto d=dest();
            if(garageCount>=int(ARRAY_SIZE(garages))){fail("Garage pool");break;}
            Garage& g=garages[garageCount];memcpy(g.coords,ScriptParams,32);
            g.kind=ScriptParams[8];vars[d]=garageCount++;break;}
        case COMMAND_SET_ROTATING_GARAGE_DOOR:case COMMAND_NO_SPECIAL_CAMERA_FOR_THIS_GARAGE:
        case COMMAND_SET_MAXIMUM_NUMBER_OF_CARS_IN_GARAGE:{
            int i=get(cmd==COMMAND_SET_MAXIMUM_NUMBER_OF_CARS_IN_GARAGE?2:1);
            if(i<0||i>=garageCount){fail("Garage index");break;}
            if(cmd==COMMAND_SET_ROTATING_GARAGE_DOOR)garages[i].rotate=true;
            else if(cmd==COMMAND_NO_SPECIAL_CAMERA_FOR_THIS_GARAGE)garages[i].noCamera=true;
            else garages[i].capacity=ScriptParams[1];
            break;}
        case COMMAND_CREATE_CAR_GENERATOR:{
            get(12);auto d=dest();
            if(genCount==int(ARRAY_SIZE(generators))){fail("Car pool");break;}
            auto& g=generators[genCount];
            memcpy(&g.pos,ScriptParams,12);g.heading=scalar(ScriptParams[3]);g.model=ScriptParams[4];
            for(int i=0;i<7;i++)g.settings[i]=ScriptParams[5+i];
            vars[d]=genCount++;break;}
        case COMMAND_SWITCH_CAR_GENERATOR:{
            int id=get(2);if(id<0||id>=genCount)fail("Generator handle");
            else generators[id].uses=ScriptParams[1]==101?-1:ScriptParams[1];
            break;}
        case COMMAND_CREATE_LOCKED_PROPERTY_PICKUP:case COMMAND_CREATE_FORSALE_PROPERTY_PICKUP:{
            if(propertyCount>=16||pickCount>=int(ARRAY_SIZE(pickups))){fail("Property pool");break;}
            bool sale=cmd==COMMAND_CREATE_FORSALE_PROPERTY_PICKUP;
            get(sale?4:3);auto& property=properties[propertyCount];
            property.price=sale?ScriptParams[3]:-1;
            for(int k=0;k<8;k++)property.key[k]=S::Read1ByteFromScript(&ip);
            auto& p=pickups[pickCount];p.kind=-3;p.model=propertyCount++;
            memcpy(&p.pos,ScriptParams,12);vars[dest()]=65536+pickCount++;break;}
        case COMMAND_CREATE_PICKUP:case COMMAND_CREATE_PICKUP_WITH_AMMO:case COMMAND_CREATE_COLLECTABLE1:
        case COMMAND_CREATE_CLOTHES_PICKUP:{
            if(pickCount==int(ARRAY_SIZE(pickups))){fail("Pickup pool");break;}
            auto& p=pickups[pickCount];
            bool clothes=cmd==COMMAND_CREATE_CLOTHES_PICKUP,package=cmd==COMMAND_CREATE_COLLECTABLE1;
            int start=clothes||package?0:cmd==COMMAND_CREATE_PICKUP?2:3;
            get(start+3+int(clothes));memcpy(&p.pos,ScriptParams+start,12);
            p.kind=package?-1:clothes?-2:ScriptParams[1];p.model=package?0:clothes?ScriptParams[3]:ScriptParams[0];
            if(start&&p.model==-18)p.model=368;
            if(start&&p.model==-86)p.model=366;
            if(start==3)p.ammo=ScriptParams[2];
            if(!package)vars[dest()]=65536+pickCount;
            pickCount++;break;}
        default:fail("Unsupported");break;
        }
        if(!error)count++;
    }
    fclose(S::file);S::file=nullptr;
#ifndef ESP_PLATFORM
    printf("Mission strings %d\n",keyCount);
    printf("Phones %d mission flag %d properties %d garages %d\n",phoneCount,missionFlag,propertyCount,garageCount);
    printf("Object records %d, car generators %d, pickups %d\n",objectCount,genCount,pickCount);
    printf("Road ops %d/%d, switched %d/%d\n",roadOps[0],roadOps[1],roadChanges[0],roadChanges[1]);
    printf("INITIAL done %d, encounters %d, gang 4 car %d, first radar sprite %d\n",initialDone,pieceCount,gangVehicle[4],markers[0].sprite);
    printf("Zones %d, markers %d, hospitals %d, police %d, pickups %d\n",numZones,numMarkers,numRestarts[0],numRestarts[1],numRestarts[2]);
    printf("PC=%u opcode=%04x count=%u missions=%u globals=%u: %s\n",unsigned(at),unsigned(cmd),unsigned(count),unsigned(missionCount),unsigned(S::globals),error?error:"budget");
#endif
}
#ifndef ESP_PLATFORM
static bool originalItems;
#endif
#include "viewer.inc"
#ifdef VC_PROBE
static float probeX,probeY;
int probeDistance(){return int(hypotf(px-probeX,py-probeY));}
bool probeDriving(){return driver>=0;}
int probeMode(int mode){
    if(!ready||typing||pausePage>=0||Chapters::finish!=243||!fullCrowd)return 0;
    for(int k=-16384;k<=16384;k+=37){
        float x=(k+.5f)*.00031f;
        if(!(fabsf(x*invRaster(x)-1)<.000003f))return 0;
    }
    Voice::stop();held=0;
    restartStage(mode=='J'?52:mode=='N'?238:mode=='C'?63:mode=='L'?243:0);
    if(!ready)return 0;
    script.hour=12;weather=0;
    fpsTime=0;fpsFrames=fpsTenths=0;
    if(mode>='4'&&mode<='7'){
        if(!Life::enabled)return 0;
        fill_n(actors,ARRAY_SIZE(actors),Actor{});
        spawnTimer=60;damageDelay=0;equipped=0;yaw=0;noticeTime=0;
        auto put=[](int slot,int model,float x,float y,float angle){
            auto& a=actors[cars+slot];
            a=place({px+x,py+y,foot},model,angle);
            a.parked=false;a.from=4325;a.to=4324;a.speed=1.35f;
        };
        auto& a=actors[cars];auto& b=actors[cars+1];
        put(0,Ped::wmyst,-2.5f,2,1.57f);put(1,Ped::bfyst,-1.02f,2,-1.57f);
        Life::chat(a,cars,b,cars+1);
        for(int i=0;i<8;i++)storyTick(0,.1f);
        if(a.anim!=Life::Talk||b.anim!=Life::Idle)return 0;
        if(mode=='5'){
            Life::alarm(px,py-2,foot,Life::Gun);
            if(a.anim!=Life::Cower||b.anim!=Life::Cower)return 0;
        }
        if(mode=='6'){
            b.active=false;put(0,Ped::hmybe,1,1,3.14f);
            civilians(Action,.05f);
            if(a.state!=Life::Confront||a.anim!=Life::Hit)return 0;
            for(int i=0;i<8;i++)storyTick(0,.1f);
            if(a.anim!=Life::Swing||health!=100)return 0;
        }
        if(mode=='7'){
            for(int i=2;i<pedSlots;i++)
                put(i,Ped::male01+i,(i&1?1:-1)*(1+i%3),2+i,3.14f);
            for(int i=0;i<3;i++)walk(Gas|Hand,.05f);
            if(!readPose()||lastPose<216||lastPose>219)return 0;
        }
    }
    if(mode=='1'||mode=='2'||mode=='3'){
        if(roadCount!=1130)return 0;
        if(mode=='1'){
            for(int i=0;i<5;i++)if(!Core::weatherPage(i))return 0;
            for(int i=0;i<12;i++)if(!Core::handPage(i))return 0;
            for(int i=0;i<37;i++)if(!Core::routePage(i))return 0;
            if(!Core::block(&menuArt,sizeof menuArt,Core::menuSector,Core::menuIndex))return 0;
            if(!RoadGrip::enabled||RoadGrip::profile(0).engine!='P'||collisionDamage(0,100)!=67)return 0;
            Actor test{};
            for(int i=0;i<3;i++){
                px=i==2?560:83;py=-849.5f;
                if(!loadCell(cellFor(px,py)))return 0;
                foot=elevation(px,py)/32.f;
                speed=yaw=0;box={};weather=i==1?2:0;
                for(int j=0;j<100;j++)dynamics(test,Gas,.02f);
                if(fabsf(speed-(i==0?12.30f:i==1?9.26f:5.51f))>.15f)return 0;
            }
            restartStage(0);script.hour=12;weather=0;
            for(int i=0;i<2;i++){
                speed=17;box={};yaw=0;
                for(int j=0;j<28;j++)dynamics(test,Right|(i?Hand:0),.02f);
                float rear=fabsf(box.slip+rig(0).mounts[1].y*box.spin);
                if(i?(rear<1.5f||box.wheel[1]!=0):rear>.4f)return 0;
            }
            speed=yaw=0;
            useCar();if(driver<0)return 0;
            GPS::route(goals[Hotel]);
            if(GPS::count<3)return 0;
            render();
            if(!closePaint||lastPose!=-10-actors[driver].model)return 0;
        }else{
            fill_n(actors,ARRAY_SIZE(actors),Actor{});
            actors[cars]=place({px,py+3,foot},0);
            knockDown(actors[cars],1.57f,3,true);
            if(mode=='3'){
                health=0;hurt(Hotel);body.death=1;
                if(!readPose()||lastPose!=203)return 0;
            }
        }
    }
    if(mode=='+'||mode=='-'){
        storyTick(Start,.05f);if(pageIndex>=0)return 0;
        useCar();if(driver<0)return 0;
        actors[driver].hits=600;health=20;armour=0;
        int before=score;
        if(!applyCode("HESOYAM")||health!=maxHealth()||armour!=maxArmour()||
           actors[driver].hits||score!=before+250000)return 0;
        if(mode=='+'){
            if(!english)switchLanguage();
            if(!english)return 0;
            restartStage(Hotel);dialogue(0);
            if(!englishPage(0))return 0;
        }
    }
    if(mode=='Y'){
        px=775.5f;py=-849.5f;yaw=1.5707963f;
        if(!loadCell(cellFor(px,py)))return 0;
        foot=elevation(px,py)/32.f;
        storyTick(runGesture.update(Gas|WTap,.06f,true),.06f);
        if(motion!=1)return 0;
        storyTick(runGesture.update(0,.06f,true),.06f);
        storyTick(runGesture.update(Gas|WTap,.06f,true),.06f);
        if(motion!=2)return 0;
    }
    if(mode=='H'){
        script.hour=23;useCar();
        if(driver<0)return 0;
    }
    if(mode=='P'){
        // Keep the test balance independent of fines from earlier runs.
        streetMoney=2500+expenses;score=2500;
        crime(4);
        if(!streetLife(.05f)||patrol<0||rideId(actors[patrol].model)!=31)return 0;
        auto& cop=actors[patrol];cop.x=px;cop.y=py+5;cop.z=foot;
        if(!streetLife(.05f)||actors[officer].model!=15)return 0;
        actors[officer].y=py+1;
        for(int i=0;i<24&&wanted;i++)storyTick(0,.1f);
        if(wanted||!ready||score!=1900||numRestarts[1]!=4)return 0;
        restartStage(Hotel);crime(5);noticeTime=0;
        if(!streetLife(.05f)||patrol<0)return 0;
        auto& car=actors[patrol];car.x=px;car.y=py+7;car.z=foot;yaw=0;
    }
    if(mode=='Z'||mode=='F'){
        fill_n(actors,ARRAY_SIZE(actors),Actor{});
        actors[cars]=place({px,py+10,foot},0,3.14159f);
        weapon(mode=='Z'?286:272,12);noticeTime=0;
        if(mode=='Z'){
            storyTick(AimKey,.05f);if(zoom!=4)return 0;
        }else{
            storyTick(Action,.05f);
            for(int i=0;i<16&&Ordnance::shot.arm;i++)storyTick(0,.05f);
            if(!actors[cars].down||Ordnance::ttl<=0)return 0;
        }
    }
    if(mode=='I'||mode=='O'){
        auto d=doors[mode=='I'?0:13];px=d.x+.5f;py=d.y+.5f;
        if(!loadCell(cellFor(px,py))||elevation(px,py)==noFloor)return 0;
        foot=elevation(px,py)/32.f;
        storyTick(DoorKey,.05f);
        if(Room::id!=(mode=='I'?0:13)||Room::count<1200)return 0;
        if(mode=='O')storyTick(Job,.05f);
    }
    if(mode=='W'){
        weapon(280,90);shotFlash=.3f;
        if(!readPose()||heldModel!=22||lastPose<64)return 0;
    }
    if(mode=='S'){
        auto p=stuntJumps[8];px=p.x+.5f;py=p.y+.5f;
        if(!loadCell(cellFor(px,py))||elevation(px,py)==noFloor)return 0;
        foot=elevation(px,py)/32.f;actors[0]=place({px,py,foot},0);driver=0;speed=20;
        for(int i=0;i<17;i++)drive(i?0:Jump,.05f);
        if(Stunt::id!=8)return 0;
    }
    if(mode=='E'){
        restartStage(205);
        px=Chapters::goal.x;py=Chapters::goal.y;
        if(!loadCell(cellFor(px,py))||elevation(px,py)==noFloor)return 0;
        foot=elevation(px,py)/32.f;
        storyTick(Action,.05f);
        if(Room::id!=13||Room::seconds<=0)return 0;
        for(int j=0;j<1199&&Room::id>=0;j++){
            float dx=Room::aim(1)-Room::cursor;
            storyTick(fabsf(dx)<5?Action:dx>0?Right:Left,.05f);
        }
        if(!Chapters::qualified||Room::id>=0)return 0;
        storyTick(0,.05f);
        if(!ready||stage!=206)return 0;
    }
    if(mode=='Q'){
        restartStage(191);
        px=Chapters::goal.x;py=Chapters::goal.y;
        if(!loadCell(cellFor(px,py))||elevation(px,py)==noFloor)return 0;
        foot=elevation(px,py)/32.f;
        storyTick(Action,.05f);if(stage!=191)return 0;
        storyTick(AimKey,.05f);
        storyTick(AimKey|Action,.05f);if(stage!=192)return 0;
    }
    if(mode=='D'||mode=='U'||mode=='K'){
        useCar();probeX=px;probeY=py;
        if(driver<0)return 0;
    }
    if(mode=='C'){
        if(!Chapters::airborne||driver!=0||rideId(actors[driver].model)!=98)return 0;
        for(int i=0;i<24;i++)drive(Gas,.1f);
    }
    if(mode=='T'){
        if(!applyCode("CAR12"))return 0;
        actors[0].active=false;
        useCar();
        storyTick(Job,.05f);
        if(Work::job!=Work::Taxi)return 0;
    }
    if(mode=='G'){
        useCar();
        storyTick(Job,.05f);
        if(Work::job!=Work::Trial||Work::gates!=24||Work::fee!=100)return 0;
    }
    if(mode=='R'){
        px=rampages[0].x+.5f;py=rampages[0].y+.5f;
        if(!loadCell(cellFor(px,py))||elevation(px,py)==noFloor)return 0;
        foot=elevation(px,py)/32.f;
        storyTick(Job,.05f);
        if(Ramp::current!=0||Ramp::left!=30)return 0;
    }
    if(mode=='L'){
        bonusScene(9);
        if(!Voice::video||!Voice::file||pageIndex<1024)return 0;
    }
    if(mode=='J'){
        if(!Chapters::course||driver!=0)return 0;
        for(int i=0;i<24;i++)drive(Gas,.1f);
    }
    if(mode=='N'){
        briefing(52);
        if(!Voice::video||!Voice::file||pageIndex<1024)return 0;
    }
    if(mode=='A'){
        if(!applyCode("AIR2"))return 0;
        actors[0].active=false;
        useCar();if(driver!=1)return 0;
        for(int i=0;i<26;i++)drive(Jump|Gas,.1f);
        if(foot<23)return 0;
    }
    if(mode=='X'){
        if(!applyCode("NUTTERTOOLS")||!applyCode("PRECIOUSPROTECTION")||!applyCode("YOUWONTTAKEMEALIVE")||
           !applyCode("LOOKLIKELANCE")||!applyCode("PANZER"))return 0;
        if(equipped!=32||armour!=100||wanted!=2||outfitId!=3||rideId(actors[1].model)!=0)return 0;
    }
    return mode;
}
#endif
