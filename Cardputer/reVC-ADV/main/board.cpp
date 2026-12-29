#include "game.h"
#include "esp_vfs_fat.h"
#include "driver/sdspi_host.h"
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "driver/i2s_std.h"
#include "driver/spi_master.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <initializer_list>
#include "hal/usb_serial_jtag_ll.h"
#include "esp_heap_caps.h"
#include "esp_rom_sys.h"
#include <cstdio>
#include <cstring>

namespace {
spi_device_handle_t display;
i2c_master_dev_handle_t keypad;
i2c_master_bus_handle_t bus;
i2s_chan_handle_t audioOut;
void waitMs(int ms){vTaskDelay(pdMS_TO_TICKS(ms));}
bool usb(const void* ptr,int size){
    auto p=(const uint8_t*)ptr;
    while(size>0){
        int n=size>60?60:size;
        int64_t end=esp_timer_get_time()+30000;
        while(!usb_serial_jtag_ll_txfifo_writable()){
            if(esp_timer_get_time()>=end)return false;
            esp_rom_delay_us(50);
        }
        if(usb_serial_jtag_ll_write_txfifo(p,n)!=n)return false;
        usb_serial_jtag_ll_txfifo_flush();p+=n;size-=n;
    }
    return true;
}
void status(const char* msg,int value){
    char line[61];
    int n=snprintf(line,sizeof line,"VC %.22s %d heap %u stack %u\n",msg,value,
        unsigned(heap_caps_get_free_size(MALLOC_CAP_8BIT)),unsigned(uxTaskGetStackHighWaterMark(nullptr)));
    if(n>0&&n<sizeof line)usb(line,n);
}
void transfer(int dc,const void* bytes,int n){
    gpio_set_level(GPIO_NUM_34,dc);
    spi_transaction_t t={};t.length=n*8;t.tx_buffer=bytes;
    ESP_ERROR_CHECK(spi_device_polling_transmit(display,&t));
}
void cmd(uint8_t c,std::initializer_list<uint8_t> data={}){
    transfer(0,&c,1);if(data.size())transfer(1,data.begin(),data.size());
}
constexpr int strip=15,stripBytes=strip*sizeof screen[0];
static_assert(sizeof screen%stripBytes==0 && stripBytes<=32768);
constexpr int queued=135/strip;
spi_transaction_t tail[queued];
int pending;
void present(bool overlap=false){
    flushDisplay();
    cmd(0x2c);
    gpio_set_level(GPIO_NUM_34,1);
    for(int i=0;i<queued;i++){
        auto& t=tail[i];t.length=stripBytes*8;t.tx_buffer=screen[i*strip];
        ESP_ERROR_CHECK(spi_device_queue_trans(display,&t,portMAX_DELAY));
        pending++;
    }
    if(!overlap)flushDisplay();
    gpio_set_level(GPIO_NUM_38,1);
}
void initLCD(){
    for(auto g:{GPIO_NUM_33,GPIO_NUM_34,GPIO_NUM_38}){
        gpio_reset_pin(g);gpio_set_direction(g,GPIO_MODE_OUTPUT);gpio_set_level(g,0);
    }
    waitMs(30);gpio_set_level(GPIO_NUM_33,1);waitMs(130);
    spi_bus_config_t bus={};bus.mosi_io_num=35;bus.miso_io_num=-1;bus.sclk_io_num=36;
    bus.quadwp_io_num=bus.quadhd_io_num=-1;bus.max_transfer_sz=stripBytes;
    ESP_ERROR_CHECK(spi_bus_initialize(SPI3_HOST,&bus,SPI_DMA_CH_AUTO));
    spi_device_interface_config_t dev={};dev.clock_speed_hz=40000000;dev.spics_io_num=37;dev.queue_size=queued;
    ESP_ERROR_CHECK(spi_bus_add_device(SPI3_HOST,&dev,&display));
    cmd(0x11);waitMs(130);cmd(0x3a,{0x55});cmd(0x36,{0x60});cmd(0x21);
    cmd(0x2a,{0,40,1,23});cmd(0x2b,{0,53,0,187});cmd(0x13);cmd(0x29);waitMs(20);
}
bool reg(uint8_t a,uint8_t v){
    uint8_t bytes[]={a,v};return i2c_master_transmit(keypad,bytes,2,30)==ESP_OK;
}
bool initKeys(){
    i2c_master_bus_config_t cfg={};cfg.i2c_port=I2C_NUM_0;cfg.sda_io_num=GPIO_NUM_8;cfg.scl_io_num=GPIO_NUM_9;
    cfg.clk_source=I2C_CLK_SRC_DEFAULT;cfg.glitch_ignore_cnt=7;cfg.flags.enable_internal_pullup=true;
    if(i2c_new_master_bus(&cfg,&bus)!=ESP_OK)return false;
    i2c_device_config_t dev={};dev.dev_addr_length=I2C_ADDR_BIT_LEN_7;dev.device_address=0x34;dev.scl_speed_hz=400000;
    if(i2c_master_bus_add_device(bus,&dev,&keypad)!=ESP_OK)return false;
    return reg(0x1d,127)&&reg(0x1e,255)&&reg(0x1f,0)&&reg(0x01,1)&&reg(2,31);
}
bool initSpeaker(){
    i2c_master_dev_handle_t codec;
    i2c_device_config_t dev={};dev.dev_addr_length=I2C_ADDR_BIT_LEN_7;dev.device_address=0x18;dev.scl_speed_hz=400000;
    if(i2c_master_bus_add_device(bus,&dev,&codec)!=ESP_OK)return false;
    i2s_chan_config_t chan=I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_1,I2S_ROLE_MASTER);
    chan.dma_desc_num=4;chan.dma_frame_num=256;chan.auto_clear=true;
    if(i2s_new_channel(&chan,&audioOut,nullptr)!=ESP_OK)return false;
    i2s_std_config_t c={};
    c.clk_cfg=I2S_STD_CLK_DEFAULT_CONFIG(16000);
    c.slot_cfg=I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT,I2S_SLOT_MODE_STEREO);
    c.gpio_cfg.mclk=I2S_GPIO_UNUSED;c.gpio_cfg.din=I2S_GPIO_UNUSED;
    c.gpio_cfg.bclk=GPIO_NUM_41;c.gpio_cfg.ws=GPIO_NUM_43;c.gpio_cfg.dout=GPIO_NUM_42;
    if(i2s_channel_init_std_mode(audioOut,&c)!=ESP_OK||i2s_channel_enable(audioOut)!=ESP_OK)return false;
    // ES8311, BCLK as the master clock, onboard Cardputer ADV speaker.
    const uint8_t regs[][2]={{0,0x80},{1,0xb5},{2,0x18},{0x0d,1},{0x12,0},{0x13,0x10},{0x32,0xad},{0x37,8}};
    for(auto& r:regs)if(i2c_master_transmit(codec,r,2,40)!=ESP_OK)return false;
    return true;
}
unsigned input(){
    static uint64_t down=0;
    uint64_t tapped=0;
    unsigned taps=0;
    for(int i=0;i<12;i++){
        uint8_t a=4,v=0;
        if(i2c_master_transmit_receive(keypad,&a,1,&v,1,20)!=ESP_OK){down=0;break;}
        int n=(v&127)-1;if(n<0)break;
        if(n/10>=7||n%10>=8)continue;
        int x=2*(n/10)+(n%10>=4),y=(n%10)%4;
        uint64_t bit=1ULL<<(14*y+x);
        if(v&128){
            if(!(14*y+x==18&&(down&1))&&typeKey(14*y+x))continue;
            if(14*y+x==16&&!(down&bit))taps|=taps?WPair:WTap;
            down|=bit;tapped|=bit;
        }else down&=~bit;
    }
    uint8_t clear[]={2,1};i2c_master_transmit(keypad,clear,2,20);
    auto key=[&](int n){return ((down|tapped)>>n)&1;};
    unsigned keys=taps;
    if(key(16)||key(39))keys|=Gas;
    if(key(31)||key(53))keys|=Brake;
    if(key(30)||key(52))keys|=Left;
    if(key(32)||key(54))keys|=Right;
    if(key(55))keys|=Hand;
    if(key(41))keys|=Start;
    if(key(0)||key(13))keys|=Pause;
    if(key(14))keys|=Map;
    if(key(18))keys|=Reset;
    if(key(17))keys|=Action;
    if(key(19))keys|=TimeKey;
    if(key(33))keys|=Use;
    if(key(15))keys|=PrevWeapon;
    if(key(34))keys|=NextWeapon;
    if(key(24))keys|=SaveGame;
    if(key(45))keys|=Collect;
    if(key(35))keys|=Horn;
    if(key(20))keys|=Job;
    if(key(36))keys|=Jump;
    if(key(37))keys|=Reload;
    if(key(47))keys|=Duck;
    if(key(46))keys|=Kick;
    if(key(22))keys|=DoorKey;
    if(key(48))keys|=CameraKey;
    if(key(49))keys|=AimKey;
#ifdef VC_RAM
    if(key(25))keys|=LookLeft;
    if(key(26))keys|=LookRight;
#endif
    return keys;
}
}
// With these strips in flight the game can already draw into rows 0..59.
// The animation task must finish draining the queue before reusing rows 60..134.
void flushDisplay(int keep){
    while(pending>keep){
        spi_transaction_t* t;
        ESP_ERROR_CHECK(spi_device_get_trans_result(display,&t,portMAX_DELAY));
        --pending;
    }
}
void progress(int percent){
    loading(percent);present();status("LOAD",percent);
}
void voiceEvent(int page){status("AUDIO",page);}
int effectSamples(const int16_t* stereo,int count){
    size_t written=0;
    if(audioOut)i2s_channel_write(audioOut,stereo,count*4,&written,0);
    return written/4;
}
bool playSamples(const int16_t* stereo,int count){
    if(!audioOut)return false;
    size_t written=0;
    return i2s_channel_write(audioOut,stereo,count*4,&written,100)==ESP_OK&&written==count*4;
}
#ifdef VC_PROBE
int probeDistance();
bool probeDriving();
int probeMode(int);
#endif
extern "C" void app_main(){
    status("BOOT",0);
    initLCD();progress(3);
    const char* fault=initKeys()?nullptr:"KEYBOARD I2C";
    progress(9);
    spi_bus_config_t b={};b.mosi_io_num=14;b.miso_io_num=39;b.sclk_io_num=40;
    b.quadwp_io_num=b.quadhd_io_num=-1;
    if(!fault && spi_bus_initialize(SPI2_HOST,&b,SPI_DMA_CH_AUTO)==ESP_OK){
        sdmmc_host_t host=SDSPI_HOST_DEFAULT();host.slot=SPI2_HOST;host.max_freq_khz=20000;
        sdspi_device_config_t dev=SDSPI_DEVICE_CONFIG_DEFAULT();dev.host_id=SPI2_HOST;dev.gpio_cs=GPIO_NUM_12;
        esp_vfs_fat_sdmmc_mount_config_t cfg={};cfg.max_files=9;
        sdmmc_card_t* card=nullptr;
        if(esp_vfs_fat_sdspi_mount("/sd",&host,&dev,&cfg,&card)!=ESP_OK)fault="SD MOUNT FAILED";
    }else if(!fault)fault="SD SPI FAILED";
    if(fault){bootError(fault);present();}
    else {progress(16);if(!initSpeaker()){audioOut=nullptr;status("NO AUDIO",0);}}
    int64_t last=esp_timer_get_time();
    int frame=0;int64_t next=last;
    int measure=-1;int64_t started=0;
#ifdef VC_PROBE
    int driveTest=-1,framesToDrive=64,scopeFrames=0,runFrames=0;
    int seated=0,seatedMs=0,displacement=0;
    int crowdFrames=-1;
#endif
    for(;;){
        auto now=esp_timer_get_time();
        if(!fault){
            extern uint32_t timings[10];
            auto buttons=input();
#ifdef VC_PROBE
            if(scopeFrames>0){buttons|=AimKey;scopeFrames--;}
            if(runFrames>0){buttons|=Gas;runFrames--;}
            if(crowdFrames>=0){
                if(buttons||crowdFrames==96){
                    status(buttons?"CANCEL":"CROWD MS",int((now-started)/1000));
                    crowdFrames=-1;
                }else{
                    buttons=(crowdFrames%48<24?Gas:Brake)|Hand;
                    ++crowdFrames;
                }
            }
            if(driveTest>=0){
                if(probeDriving()&&driveTest==seated+1){
                    seated=driveTest;seatedMs=(now-started)/1000;displacement=probeDistance();
                }
                if(buttons||driveTest==framesToDrive){
                    status(buttons?"CANCEL":"DRIVE MS",int((now-started)/1000));
                    status("METRES",probeDistance());driveTest=-1;
                    status("SEATED",seated);status("CAR MS",seatedMs);status("CAR M",displacement);
                    for(int i=0;i<10;i++)status("DRIVE US",timings[i]/framesToDrive);
                }else{buttons=Gas;driveTest++;}
            }
#endif
            if(measure>=0&&(buttons||!rotateBenchmark(measure))){
                status(buttons?"CANCEL":"TURN64 MS",int((now-started)/1000));
                for(int i=0;i<10;i++)status("US",timings[i]/64);
                measure=-1;
            }
            if(measure>=0)measure++;
            tick(buttons,(now-last)*.000001f);present(!strcmp(gameStatus(),"PLAY"));++frame;
        }
        last=now;
        uint8_t op=0;usb_serial_jtag_ll_read_rxfifo(&op,1);
        if(op=='?'||now>=next){status(fault?fault:gameStatus(),frame);next=now+3000000;}
        if(op=='B'&&measure<0&&beginBenchmark()){
            extern uint32_t timings[10];
            memset(timings,0,sizeof timings);
            measure=0;started=esp_timer_get_time();status("TURN",64);
        }
        if(op=='V'&&usb("VC FRAME\n",9))usb(screen,sizeof screen);
#ifdef VC_PROBE
        if(op&&strchr("DUCNLTAJXGRIOWSPZFHKEQY+-1234567",op)&&measure<0&&driveTest<0&&crowdFrames<0){
            flushDisplay();
            runFrames=op=='Y'?80:0;
            scopeFrames=op=='Z'?24:0;
            int ok=probeMode(op);
            status("PROBE",ok);
            if(ok&&op=='7'){crowdFrames=0;started=esp_timer_get_time();}
            if(ok&&(op=='D'||op=='U'||op=='K')){
                extern uint32_t timings[10];
                memset(timings,0,sizeof timings);
                seated=seatedMs=displacement=driveTest=0;
                framesToDrive=op=='K'?512:op=='U'?192:64;started=esp_timer_get_time();
            }
        }
#endif
        int ms=(now+(!strcmp(gameStatus(),"VOICE")?0:33333)-esp_timer_get_time())/1000;waitMs(ms>0?ms:1);
    }
}
