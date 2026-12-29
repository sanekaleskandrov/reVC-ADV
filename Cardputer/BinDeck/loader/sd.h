#pragma once
#include "board.h"

// SPI-mode SDHC/SDXC. Only commands for negotiation and single-sector reads.
enum { CS=12, MOSI=14, MISO=39, CLK=40 };
static bool slow;
static uint8_t xfer(uint8_t value){
    uint8_t in=0;
    for(int i=0;i<8;i++){
        if(value&128) high(MOSI); else low(MOSI);
        if(slow)ets_delay_us(2);
        high(CLK);
        value<<=1;
        if(slow)ets_delay_us(2);
        in=(in<<1)|level(MISO);
        low(CLK);
    }
    return in;
}
static void deselect(void){high(CS);xfer(255);}
static int cmd(int command,uint32_t arg){
    deselect();low(CS);xfer(255);
    xfer(64|command);
    for(int i=24;i>=0;i-=8)xfer(arg>>i);
    xfer(command==0?0x95:command==8?0x87:1);
    for(int i=0;i<16;++i){
        uint8_t value=xfer(255);if(!(value&128))return value;
    }
    return 255;
}
static bool startSD(void){
    pin(CS,true,true,false);pin(MOSI,true,true,false);
    pin(MISO,false,true,false);pin(CLK,true,false,false);
    slow=true;
    ets_delay_us(5000);
    for(int i=0;i<14;i++)xfer(255);
    int retry=30;
    while(cmd(0,0)!=1)if(--retry==0)return false;
    if(cmd(8,0x1aa)!=1)return false;
    xfer(255);xfer(255);
    if(xfer(255)!=1||xfer(255)!=0xaa)return false;
    for(retry=0;retry<400;++retry){
        feed();
        if(cmd(55,0)<=1 && cmd(41,0x40000000)==0)break;
        ets_delay_us(2000);
    }
    if(cmd(58,0)||!(xfer(255)&0x40))return false;
    xfer(255);xfer(255);xfer(255);deselect();
    slow=false;return true;
}
static bool sector(uint32_t lba,uint8_t* buf){
    feed();
    for(int attempt=0;attempt<3;attempt++){
        if(cmd(17,lba))continue;
        uint8_t token=255;
        for(unsigned n=0;n<64000 && token==255;n++)token=xfer(255);
        if(token!=0xfe)continue;
        for(int i=0;i<512;++i)buf[i]=xfer(255);
        xfer(255);xfer(255);deselect();return true;
    }
    deselect();return false;
}
