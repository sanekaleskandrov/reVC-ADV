#pragma once
// ESP32-S3 application image (esptool elf2image), not an OTA writer.
enum Kind {RAM, FLASH, PACK, WRONG_CHIP, BAD, REVISION, NOHASH, BOUNDS, DAMAGED, IOERR, SELF};
static const char* const names[]={"RAM","FLASH","PACK","CHIP","BAD","REV","HASH","RANGE","CRC","READ","MENU"};
static const char* const reasons[]={
    "RUN THIS TRUSTED RAM IMAGE?", "NEEDS INTERNAL FLASH", "FULL FLASH OR BOOT IMAGE",
    "NOT FOR ESP32-S3", "INVALID IMAGE FORMAT", "CHIP REVISION MISMATCH",
    "SHA256 FOOTER REQUIRED", "UNSUPPORTED RAM LAYOUT", "INTEGRITY CHECK FAILED",
    "CARD READ FAILED", "THIS IS THE LAUNCHER"
};
static bool flashAddr(uint32_t a){
    return (a>=0x3c000000&&a<0x3e000000)||(a>=0x42000000&&a<0x44000000);
}
static bool inside(uint32_t a,uint32_t n,uint32_t lo,uint32_t hi){
    return a>=lo&&a<hi&&n<=hi-a;
}
static int header(const uint8_t* h,uint32_t size){
    if(size<48||h[0]!=0xe9||!h[1]||h[1]>16||h[23]>1)return BAD;
    if(le16(h+12)!=9)return WRONG_CHIP;
    unsigned rev=revision(),min=le16(h+15),max=le16(h+17);
    if(min>rev || (max && rev>max))return REVISION;
    if(flashAddr(le32(h+24))||flashAddr(le32(h+4)))return FLASH;
    if(!inside(le32(h+4),4,0x40374000,0x403cb700))return PACK;
    if(size>0x5c000)return PACK;
    if(!h[23])return NOHASH;
    if(size%16||size<80)return BAD;
    if(le32(h+32)==0xabcd5432 && !memcmp(h+80,"BinDeck",8))return SELF;
    return RAM;
}
static int inspect(File* f){
    if(!clusterOK(f->first)||!sector(lba(f->first),chunk))return IOERR;
    return header(chunk,f->size);
}
// Four-byte aligned buffer for ROM SHA and IRAM stores.
static union {uint8_t bytes[512];uint32_t words[128];} block;
static int loadChecked(const File* file,uint32_t* entry){
    Reader reader={file->first,0,512,file->size};
    uint32_t begin[16],end[16];
    uint8_t xorSum=0xef;
    uint8_t h[112] __attribute__((aligned(4)))={0};
    if(!readFile(&reader,h,32))return IOERR;
    int status=header(h,file->size);
    if(status!=RAM)return status;
    unsigned segments=h[1];
    uint32_t target=le32(h+4);
    bool executable=false;
    if(target&3)return BOUNDS;
    hashStart();
    hashData(h,24);
    for(unsigned k=0;k<segments;++k){
        if(k&&!readFile(&reader,h+24,8))return IOERR;
        hashData(h+24,8);
        uint32_t a=le32(h+24),n=le32(h+28);
        if(flashAddr(a))return FLASH;
        if(!n||(a&3)||(n&3)||n>reader.remain)return BAD;
        bool iram=inside(a,n,0x40374000,0x403cb700);
        if(!iram&&!inside(a,n,0x3fc88000,0x3fcdb700)&&
           !inside(a,n,0x50000000,0x50002000)&&!inside(a,n,0x600fe000,0x600fffe8))return BOUNDS;
        // The instruction and data ports alias the same physical SRAM.
        begin[k]=iram?a-0x6f0000:a;
        end[k]=begin[k]+n;
        for(unsigned j=0;j<k;j++)
            if(begin[k]<end[j]&&end[k]>begin[j])return BOUNDS;
        if(iram&&inside(target,4,a,a+n))executable=true;
        while(n){
            unsigned len=n>512?512:n;
            if(!readFile(&reader,block.bytes,len))return IOERR;
            if(!k&&a==le32(h+24)&&len>=56&&le32(block.bytes)==0xabcd5432&&
               !memcmp(block.bytes+48,"BinDeck",8))return SELF;
            hashData(block.bytes,len);
            for(unsigned i=0;i<len;i++)xorSum^=block.bytes[i];
            placeWords(a,block.words,len/4);
            n-=len;a+=len;
        }
    }
    if(!executable||reader.remain<33||reader.remain>48)return BAD;
    unsigned pad=reader.remain-32;
    if(!readFile(&reader,block.bytes,pad))return IOERR;
    if(xorSum!=block.bytes[pad-1])return DAMAGED;
    hashData(block.bytes,pad);
    uint8_t sha[32] __attribute__((aligned(4)));
    if(!hashFinish(sha))return DAMAGED;
    if(!readFile(&reader,block.bytes,32))return IOERR;
    if(memcmp(sha,block.bytes,32))return DAMAGED;
    *entry=target;
    return RAM;
}
