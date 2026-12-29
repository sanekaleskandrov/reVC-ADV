// Run the supplied launcher's actual parser on Windows, with file-backed
// sectors and a host SHA provider. Do not execute the Xtensa instructions.
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <windows.h>
#include <bcrypt.h>
namespace loader {
struct File {uint32_t first,size;};
struct Reader {uint32_t first,offset,start,remain;};
static FILE* input;
static BCRYPT_ALG_HANDLE alg;
static BCRYPT_HASH_HANDLE hash;
static uint32_t written;
static unsigned revision(){return 0;}
static uint16_t le16(const uint8_t* v){return v[0]+256*v[1];}
static uint32_t le32(const uint8_t* v){return le16(v)+(uint32_t(le16(v+2))<<16);}
static bool readFile(Reader* r,void* p,uint32_t n){
    if(n>r->remain||fread(p,1,n,input)!=n)return false;
    r->remain-=n;return true;
}
static uint8_t chunk[512];
static bool clusterOK(uint32_t){return true;}
static unsigned lba(unsigned a){return a;}
static bool sector(unsigned,uint8_t* p){return fread(p,1,512,input)==512;}
static void placeWords(uint32_t,const uint32_t*,uint32_t n){written+=n*4;}
static void hashStart(){
    if(BCryptCreateHash(alg,&hash,nullptr,0,nullptr,0,0))abort();
}
static void hashData(uint8_t* bytes,uint32_t n){
    if(BCryptHashData(hash,bytes,n,0))abort();
}
static bool hashFinish(uint8_t* digest){return !BCryptFinishHash(hash,digest,32,0);}
#include "../../BinDeck/loader/image.h"
}
int main(int argc,char** argv){
    using namespace loader;
    if(argc!=2||!(input=fopen(argv[1],"rb")))return 1;
    fseek(input,0,SEEK_END);File f{2,uint32_t(ftell(input))};rewind(input);
    if(inspect(&f)!=RAM)return 2;
    rewind(input);
    if(BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,nullptr,0))return 3;
    uint32_t entry=0;
    int status=loadChecked(&f,&entry);
    printf("BinDeck %s, %u bytes loaded, entry %08x\n",names[status],written,entry);
    return status==RAM&&entry&&written?0:4;
}
