// Short-lived file handles leave room for sound, video and concurrent SD reads.
// The PC packer writes sector-aligned records. No offsets or array dimensions
// from an unverified card are used to index the renderer.
#include "coretypes.h"
#ifdef ESP_PLATFORM
#include "esp_rom_crc.h"
#endif
namespace Core {
#include "corepack.inc"
static uint32 checksum(const void* ptr,int n){
    auto b=static_cast<const uint8_t*>(ptr);
#ifdef ESP_PLATFORM
    return esp_rom_crc32_le(0,b,n);
#else
    uint32 crc=~0u;
    while(n--){
        crc^=*b++;
        for(int i=0;i<8;i++)crc=(crc>>1)^(crc&1?0xedb88320u:0);
    }
    return ~crc;
#endif
}
static bool header(){
    auto fp=openData("core.bin");
    uint32 fields[4];
    bool ok=fp&&!fseek(fp,0,SEEK_END)&&ftell(fp)==long(signature[1])&&
        bulkRead(fp,fields,sizeof fields,0)&&!memcmp(fields,signature,sizeof fields);
    if(fp)fclose(fp);
    return ok;
}
#ifndef ESP_PLATFORM
static int reads[ARRAY_SIZE(checks)];
#endif
static bool block(void* dst,int n,int sector,int index){
    if(unsigned(index)>=ARRAY_SIZE(checks))return false;
    auto f=openData("core.bin");
    bool ok=bulkRead(f,dst,n,sector*512);
    if(f)fclose(f);
#ifndef ESP_PLATFORM
    reads[index]++;
#endif
    return ok&&checksum(dst,n)==checks[index];
}
// INITIAL and readStory need the original globals. After that the supported
// missions retain bytes [0,1280) and [8440,8464). The skyline starts at 10240.
static_assert(1280+sizeof(Cars)+sizeof(Route)<=8440);
static_assert(8464+sizeof(ParkingList)<=liveGlobals);
static_assert(sizeof(Hands)<=sizeof markers);
static Cars& vehicles=*reinterpret_cast<Cars*>(vars+1280/4);
static Route& route=*reinterpret_cast<Route*>(vars+(1280+sizeof(Cars))/4);
static ParkingList& spots=*reinterpret_cast<ParkingList*>(vars+8464/4);
static Hands& hands=*reinterpret_cast<Hands*>(markers);
static Mesh mesh;
static Weather sky;
static int handBank=-1,routeId=-1,skyId=-1;
static bool resident(){
    if(missionFlag<8||missionFlag>=1280)return false;
    new(&vehicles) Cars;
    new(&mesh) Mesh;
    cacheActive=true;
    return block(&vehicles,sizeof vehicles,carsSector,carsIndex)&&
           block(&mesh,sizeof mesh,meshSector,meshIndex)&&
           block(spots,sizeof spots,parkingSector,parkingIndex);
}
static bool page(void* dst,int n,int sector,int index,int count,int id,int& tag){
    if(unsigned(id)>=unsigned(count))return false;
    if(tag==id)return true;
    tag=-1;
    if(!block(dst,n,sector+id,index+id))return false;
    tag=id;return true;
}
static bool routePage(int id){return page(route,sizeof route,routeSector,routeIndex,37,id,routeId);}
static bool weatherPage(int id){return page(sky,sizeof sky,weatherSector,weatherIndex,5,id,skyId);}
static bool handPage(int id){return page(hands,sizeof hands,handsSector,handsIndex,12,id,handBank);}
}
static auto& parking=Core::spots;
static auto& paintTextures=Core::vehicles.paint;
static auto& lamps=Core::vehicles.lamps;
static auto& wheelSets=Core::vehicles.wheels;
static auto& handling=Core::vehicles.handling;
