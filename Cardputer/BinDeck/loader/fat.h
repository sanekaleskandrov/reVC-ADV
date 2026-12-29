#pragma once
// Read-only FAT32 reader. No allocation, no dependence on the order of clusters.
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

static uint32_t le16(const uint8_t* d){return d[0]|((uint32_t)d[1]<<8);}
static uint32_t le32(const uint8_t* d){return le16(d)|(le16(d+2)<<16);}
typedef struct {uint32_t first,size;char name[80];uint8_t kind;} File;
enum { MAX_FILES=100 };
static File files[MAX_FILES];
static unsigned count;
static uint32_t fat0,base,clusters,spc,root,cacheSector;
static uint8_t table[512],chunk[512];
static bool truncated;

static bool clusterOK(uint32_t c){return c>=2&&c-2<clusters;}
static uint32_t lba(uint32_t c){return base+(c-2)*spc;}
static uint32_t next(uint32_t c){
    if(!clusterOK(c))return 0;
    uint32_t block=fat0+(c>>7);
    if(block!=cacheSector){
        cacheSector=0;
        if(!sector(block,table))return 0;
        cacheSector=block;
    }
    return le32(table+(c&127)*4)&0x0fffffffu;
}
static bool bpb(uint32_t start){
    if(le16(chunk+510)!=0xaa55||le16(chunk+11)!=512||le16(chunk+17)||
       le16(chunk+22)||!le16(chunk+14)||!chunk[16]||chunk[16]>2)return false;
    spc=chunk[13];
    if(!spc||spc>128||(spc&(spc-1)))return false;
    uint32_t length=le32(chunk+32),sz=le32(chunk+36);
    if(!sz||sz>0x200000||length>UINT32_MAX-start)return false;
    fat0=start+le16(chunk+14);
    uint32_t reserved=le16(chunk+14)+chunk[16]*sz;
    if(reserved>=length)return false;
    base=start+reserved;
    clusters=(length-reserved)/spc;
    root=le32(chunk+44);
    return clusters<0x0ffffff0u && clusters+2<=sz*128 && clusterOK(root);
}
static bool mount(void){
    cacheSector=0;count=0;truncated=false;
    if(!sector(0,chunk))return false;
    if(bpb(0))return true;
    if(le16(chunk+510)!=0xaa55)return false;
    uint8_t mbr[64];memcpy(mbr,chunk+446,64);
    for(int i=0;i<64;i+=16){
        uint32_t start=le32(mbr+i+8);
        if(start&&mbr[i+4]&&sector(start,chunk)&&bpb(start))return true;
    }
    return false;
}
static char upper(char c){return c>='a'&&c<='z'?c-32:c;}
static bool equal(const char* x,const char* y){
    while(*x&&upper(*x)==upper(*y)){++x;++y;}
    return upper(*x)==upper(*y);
}
static uint8_t shortSum(const uint8_t* d){
    uint8_t s=0;
    for(int i=0;i<11;++i)s=((s&1)<<7)+(s>>1)+d[i];
    return s;
}
static void shortName(const uint8_t* d,char* dst){
    for(int j=0;j<11;++j){
        if(d[j]==' ')continue;
        if(j==8)*dst++='.';
        *dst++=d[j];
    }
    *dst=0;
}
static bool directory(uint32_t c,bool lookForFolder,uint32_t* folder){
    char name[80]={0};
    int part=0;uint8_t tag=0;
    for(unsigned hops=0;clusterOK(c)&&hops<256;hops++,c=next(c)){
        for(unsigned j=0;j<spc;j++){
            if(!sector(lba(c)+j,chunk))return false;
            for(unsigned k=0;k<512;k+=32){
                const uint8_t* d=chunk+k;
                if(!d[0])return true;
                if(d[0]==0xe5){part=0;name[0]=0;continue;}
                if(d[11]==0xf){
                    static const uint8_t pos[13]={1,3,5,7,9,14,16,18,20,22,24,28,30};
                    int seq=d[0]&31;
                    if(d[0]&64){part=seq;tag=d[13];memset(name,0,sizeof name);}
                    if(!seq||part!=seq||seq>6||tag!=d[13]){part=-1;name[0]=0;continue;}
                    --part;
                    for(int i=0;i<13;++i){
                        unsigned v=le16(d+pos[i]);
                        name[part*13+i]=!v||v==65535?0:v>=32&&v<127?v:'?';
                    }
                    continue;
                }
                if(part||!name[0]||shortSum(d)!=tag)shortName(d,name);
                uint32_t first=((le16(d+20)&0xfff)<<16)|le16(d+26);
                if(!(d[11]&14)&&clusterOK(first)){
                    if(lookForFolder){
                        if((d[11]&16)&&equal(name,"Firmware")){*folder=first;return true;}
                    }else if(!(d[11]&16)&&!memcmp(d+8,"BIN",3)){
                        if(count==MAX_FILES){truncated=true;return true;}
                        File* f=&files[count++];
                        f->first=first;f->size=le32(d+28);
                        strcpy(f->name,name);
                    }
                }
                part=0;name[0]=0;
            }
        }
    }
    return c>=0x0ffffff8u;
}
static bool list(void){
    uint32_t dir=0;
    return directory(root,true,&dir)&&dir&&directory(dir,false,NULL);
}
typedef struct {uint32_t c,index,offset,remain;} Reader;
static bool readFile(Reader* r,void* out,unsigned n){
    if(n>r->remain)return false;
    while(n){
        if(r->offset==512){
            if(r->index==spc){r->c=next(r->c);r->index=0;}
            if(!clusterOK(r->c)||!sector(lba(r->c)+r->index++,chunk))return false;
            r->offset=0;
        }
        unsigned take=512-r->offset;
        if(take>n)take=n;
        memcpy(out,chunk+r->offset,take);
        r->offset+=take;r->remain-=take;n-=take;
        out=(uint8_t*)out+take;
    }
    return true;
}
