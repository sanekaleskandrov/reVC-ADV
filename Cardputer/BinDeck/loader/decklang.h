#pragma once
// Include after the BinDeck FAT32 reader. Call once after mount, before
// opening any streams: like list(), this borrows the sector cache.
enum { DECK_NATIVE, DECK_EN, DECK_RU };
static int deckLanguage(void){
    uint32_t c=root;
    for(unsigned hops=0;clusterOK(c)&&hops<128;hops++,c=next(c)){
        for(unsigned j=0;j<spc;j++){
            if(!sector(lba(c)+j,chunk))return DECK_NATIVE;
            for(unsigned k=0;k<512;k+=32){
                const uint8_t* d=chunk+k;
                if(!*d)return DECK_NATIVE;
                if((d[11]&30)||memcmp(d,"DECK    LNG",11))continue;
                uint32_t first=((le16(d+20)&4095)<<16)|le16(d+26);
                if(le32(d+28)!=2||!clusterOK(first)||!sector(lba(first),chunk))return DECK_NATIVE;
                return !memcmp(chunk,"ru",2)?DECK_RU:!memcmp(chunk,"en",2)?DECK_EN:DECK_NATIVE;
            }
        }
    }
    return DECK_NATIVE;
}
