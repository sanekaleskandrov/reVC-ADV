// Compile offline with the same generated Vice City tables as the renderer.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cassert>
using uint16=uint16_t;
using int16=int16_t;
struct XYZ{float x,y,z;};
#include "main/coretypes.h"
#include "main/interface.inc"
#include "main/graph.inc"

int main(int argc,char** argv){
    assert(argc==2);
    FILE* fp=fopen(argv[1],"wb");assert(fp);
    auto emit=[&](const void* ptr,size_t n){
        assert(fwrite(ptr,1,n,fp)==n);
        while(ftell(fp)%512)assert(fputc(0,fp)!=EOF);
    };
    using namespace Core;
    Cars cars{};
    memcpy(cars.handling,Source::handling,sizeof cars.handling);
    memcpy(cars.wheels,Source::wheelSets,sizeof cars.wheels);
    memcpy(cars.lamps,Source::lamps,sizeof cars.lamps);
    memcpy(cars.paint,Source::paintTextures,sizeof cars.paint);
    emit(&cars,sizeof cars);
    Mesh mesh{};
    memcpy(mesh.points,Source::bodiesPts,sizeof mesh.points);
    for(int m=0;m<5;m++){
        unsigned base=697;
        for(int i=carOffsets[m];i<carOffsets[m+1];i++){
            auto f=Source::bodies[i];
            if(f.a<base)base=f.a;
            if(f.b<base)base=f.b;
            if(f.c<base)base=f.c;
        }
        mesh.base[m]=base;
        auto local=[&](uint16 v){assert(v<697&&v-base<256);return uint8_t(v-base);};
        for(int i=carOffsets[m];i<carOffsets[m+1];i++){
            auto f=Source::bodies[i];assert((f.tile&127)<32);
            mesh.triangles[i]={local(f.a),local(f.b),local(f.c),f.tile,f.light};
        }
    }
    emit(&mesh,sizeof mesh);
    emit(Source::parking,sizeof(ParkingList));
    static_assert(sizeof(spath)==sizeof(Core::Path));
    emit(spath,sizeof spath);
    Menu menu{};
    static_assert(sizeof(menu.logo)==sizeof vcLogo&&sizeof(menu.noise)==sizeof menuNoise);
    memcpy(menu.logo,vcLogo,sizeof menu.logo);
    memcpy(menu.noise,menuNoise,sizeof menu.noise);
    for(int i=0;i<7;i++)memcpy(menu.labels[i],menuLabels[i],252);
    emit(&menu,sizeof menu);
    for(int i=0;i<5;i++)emit(Source::climate+i*24,sizeof(Weather));
    for(int i=0;i<12;i++)emit(Source::handPos+i*16,sizeof(Hands));
    for(int i=0;i<37;i++){
        Route route{};
        int n=routeStart[i+1]-routeStart[i];
        assert(n>0&&n<=int(sizeof route));
        memcpy(route,Source::steps+routeStart[i],n);
        for(auto d:route)assert(d<sizeof directions/sizeof directions[0]);
        emit(route,sizeof route);
    }
    return fclose(fp)!=0;
}
