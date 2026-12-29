#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

// Pin assignments for M5Stack K132-Adv only. Register offsets from ESP-IDF
// components/soc/esp32s3/register/soc/{gpio,usb_serial_jtag,rtc_cntl}_reg.h.
#define REG(a) (*(volatile uint32_t*)(a))
#define GPIO(off) REG(0x60004000u+(off))
#define USB(off) REG(0x60038000u+(off))
#define BIT(n) (1u<<((n)&31))
#define INLINE static inline __attribute__((always_inline))
extern void ets_delay_us(uint32_t);
extern void gpio_pad_select_gpio(uint32_t);
extern void gpio_matrix_out(uint32_t,uint32_t,bool,bool);
extern void gpio_pad_input_enable(uint32_t);
extern void gpio_pad_pullup(uint32_t);
extern void software_reset(void);

INLINE void high(int n){ GPIO(n<32?0x08:0x14)=BIT(n); }
INLINE void low(int n){ GPIO(n<32?0x0c:0x18)=BIT(n); }
INLINE bool level(int n){return !!(GPIO(n<32?0x3c:0x40)&BIT(n));}
static void pin(int n,bool out,bool init,bool openDrain){
    gpio_pad_select_gpio(n);
    gpio_matrix_out(n,256,false,false);
    if(init)high(n);else low(n);
    GPIO(0x74+4*n)=openDrain?4:0;
    if(!out||openDrain){gpio_pad_input_enable(n);gpio_pad_pullup(n);}
    if(out)GPIO(n<32?0x24:0x30)=BIT(n);
    else GPIO(n<32?0x28:0x34)=BIT(n);
}
INLINE void feed(void){
    REG(0x600080b0)=0x50d83aa1;
    REG(0x600080ac)=0x80000000;
    REG(0x600080b0)=0;
}
static void usb(const char* line){
    for(int k=0;k<200;++k){
        if(USB(4)&2){
            for(int i=0;line[i]&&i<61;i++) USB(0)=line[i];
            USB(0)='\n'; USB(4)=1;
            return;
        }
        ets_delay_us(10);
    }
}
static int rx(void){return USB(4)&4?(int)(USB(0)&255):0;}

// Open-drain I2C, for reading the TCA8418 event FIFO only.
enum {SDA=8,SCL=9};
static void scl(void){
    high(SCL);
    for(unsigned i=0;i<64&&!level(SCL);++i)ets_delay_us(1);
    ets_delay_us(3);
}
static void startI2C(void){
    high(SDA);scl();low(SDA);ets_delay_us(3);low(SCL);
}
static void stopI2C(void){
    low(SDA);ets_delay_us(3);scl();high(SDA);ets_delay_us(3);
}
static bool sendI2C(uint8_t v){
    for(int i=7;i>=0;i--){
        if(v&(1u<<i))high(SDA);else low(SDA);
        ets_delay_us(2);scl();low(SCL);ets_delay_us(2);
    }
    high(SDA);ets_delay_us(3);scl();bool ok=!level(SDA);low(SCL);ets_delay_us(2);return ok;
}
static bool keyReg(uint8_t reg,uint8_t v){
    startI2C();
    bool ok=sendI2C(0x68)&&sendI2C(reg)&&sendI2C(v);
    stopI2C();return ok;
}
static bool initKeys(void){
    pin(SDA,true,true,true);pin(SCL,true,true,true);pin(0,false,true,false);
    for(int i=0;i<9&&!level(SDA);i++){low(SCL);ets_delay_us(4);scl();}
    stopI2C();
    return keyReg(0x1d,127)&&keyReg(0x1e,255)&&keyReg(0x1f,0)&&keyReg(1,1)&&keyReg(2,31);
}
static int key(void){
    startI2C();
    if(!sendI2C(0x68)||!sendI2C(4)){stopI2C();return 0;}
    startI2C();
    if(!sendI2C(0x69)){stopI2C();return 0;}
    high(SDA);int v=0;
    for(int j=0;j<8;++j){
        ets_delay_us(3);scl();v=(v<<1)|level(SDA);low(SCL);ets_delay_us(2);
    }
    scl();low(SCL);stopI2C();
    if(!v)return 0;
    keyReg(2,1);
    int n=(v&127)-1;
    if(!(v&128)||n<0||n/10>=7||n%10>=8)return 0;
    int id=(n%10%4)*14+(n/10)*2+(n%10>=4);
    switch(id){
        case 16: case 39: return 'W';
        case 31: case 53: return 'S';
        case 30: case 52: return 'A';
        case 32: case 54: return 'D';
        case 41: case 55: return 'E';
        case 0: case 13: return 'B';
        case 18: return 'R';
        default: return 0;
    }
}
