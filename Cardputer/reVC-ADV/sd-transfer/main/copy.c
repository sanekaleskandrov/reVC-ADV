// Temporary RAM-only SD copier. No arbitrary paths, flash or formatting operations.
#include "esp_vfs_fat.h"
#include "driver/sdspi_host.h"
#include "hal/usb_serial_jtag_ll.h"
#include "esp_rom_crc.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include <errno.h>

#if CONFIG_APP_BUILD_TYPE_PURE_RAM_APP && CONFIG_IDF_TARGET_ESP32S3 && !CONFIG_SPIRAM
// IDF omits esp_mm in pure RAM builds. Internal S3 SRAM is uncached;
// SPI DMA only needs word alignment, with no external RAM to flush.
esp_err_t esp_cache_get_alignment(uint32_t caps,size_t *align){
    *align=4;return ESP_OK;
}
esp_err_t esp_cache_msync(void *addr,size_t size,int flags){
    return ESP_OK;
}
#endif

static const char* names[]={
    "/sd/Firmware/reVC.bin","/sd/Games/VC/cars.bin","/sd/Games/VC/graph.bin",
    "/sd/Games/VC/horizon.bin","/sd/Games/VC/intro.gxt","/sd/Games/VC/main.scm",
    "/sd/Games/VC/map.bin","/sd/Games/VC/people.bin","/sd/Games/VC/player.dff",
    "/sd/Games/VC/player.raw","/sd/Games/VC/poses.bin","/sd/Games/VC/story.bin",
    "/sd/Games/VC/suit.bin","/sd/Games/VC/work.bin","/sd/Games/VC/city.bin","/sd/Games/VC/voice.bin",
    "/sd/Games/VC/cuts.bin","/sd/Games/VC/garage.bin","/sd/Games/VC/skins.bin",
    "/sd/Games/VC/chapters.bin","/sd/Games/VC/talk.bin","/sd/Games/VC/movies.bin","/sd/Games/VC/extra.bin",
    "/sd/Games/VC/front.bin","/sd/Games/VC/effects.bin","/sd/Games/VC/special.bin","/sd/Games/VC/bonus.bin",
    "/sd/Games/VC/detail.bin","/sd/Games/VC/events.bin","/sd/Games/VC/action.bin","/sd/Games/VC/rooms.bin",
    "/sd/Games/VC/blocks.bin","/sd/Games/VC/crowd.bin","/sd/Games/VC/english.bin","/sd/Games/VC/motion.bin",
    "/sd/Games/VC/drive.bin","/sd/Games/VC/core.bin","/sd/Games/VC/life.bin",
    "/sd/Firmware/VC-RAM.bin","/sd/Games/VC/ramvc.sav","/sd/Games/VC/body.bin"
};
static unsigned char buf[16384] __attribute__((aligned(4)));
static sdmmc_card_t* card;
static FILE* out;
static int current=-1;
static char tmp[40];
static unsigned written,expected,checksum;
static int upgrade;
// This updater accepts only the previous Display release. Leave reVC.bak
// (the earlier Story installation) untouched.
static const char oldImage[]="/sd/Firmware/reVC.b04";
static int rx(void* p,int n,int timeout){
    TickType_t start=xTaskGetTickCount();
    while(n>0){
        int k=usb_serial_jtag_ll_read_rxfifo(p,n);
        if(!k){
            if(xTaskGetTickCount()-start>=pdMS_TO_TICKS(timeout))return 0;
            vTaskDelay(1);
            continue;
        }
        p=(char*)p+k;n-=k;
    }
    return 1;
}
static void reply(const char* status,unsigned value){
    char msg[72];int n=snprintf(msg,sizeof msg,"VCX %s %u\n",status,value);
    for(int k=0;k<1000;k++){
        if(usb_serial_jtag_ll_txfifo_writable()){
            usb_serial_jtag_ll_write_txfifo((const uint8_t*)msg,n);
            usb_serial_jtag_ll_txfifo_flush();return;
        }
        vTaskDelay(1);
    }
}
static int verify(const char* path){
    // Let FatFS read whole groups of sectors directly into the DMA buffer.
    int fd=open(path,O_RDONLY);if(fd<0)return 0;
    unsigned n=0,crc=0;
    ssize_t k;
    while((k=read(fd,buf,sizeof buf))>0){
        crc=esp_rom_crc32_le(crc,buf,k);n+=k;
        if((n&0x3ffff)==0)vTaskDelay(pdMS_TO_TICKS(1));
        if((n&0x3fffff)==0)reply("READ",n);
    }
    int ok=k==0&&n==expected&&crc==checksum;
    close(fd);return ok;
}
static void cancel(void){
    if(out){fclose(out);out=NULL;}
    current=-1;
}
static void begin(unsigned id,unsigned size,unsigned crc){
    struct stat st;
    cancel();
    if(id>=sizeof names/sizeof names[0]||!size||size>64000000){reply("INVALID",id);return;}
    expected=size;checksum=crc;written=0;upgrade=0;
    if(stat(names[id],&st)==0){
        if(st.st_size==size&&verify(names[id])){reply("EXISTS",id);return;}
        if(id||st.st_size!=455616||size>448*1024||size<400000||
           stat(oldImage,&st)==0||errno!=ENOENT){reply("CONFLICT",id);return;}
        expected=455616;checksum=0xd372841b;
        if(!verify(names[id])){reply("CONFLICT",id);return;}
        expected=size;checksum=crc;upgrade=1;
    }else if(errno!=ENOENT){reply("STAT",errno);return;}
    for(unsigned i=0;i<100;i++){
        snprintf(tmp,sizeof tmp,"/sd/%s/vc%02u%02u.tmp",id&&id!=38?"Games/VC":"Firmware",id,i);
        if(stat(tmp,&st)!=0){
            if(errno==ENOENT)break;
            reply("STAT",errno);return;
        }
        if(id==14&&i==0&&st.st_size==size&&verify(tmp)){
            if(rename(tmp,names[id])){reply("RENAME",errno);return;}
            reply("EXISTS",id);return;
        }
        if(i==99){reply("CONFLICT",id);return;}
    }
    out=fopen(tmp,"wb");
    if(!out){reply("OPEN",errno);return;}
    current=(int)id;reply("READY",id);
}
static int mount_sd(void){
    spi_bus_config_t b={.mosi_io_num=14,.miso_io_num=39,.sclk_io_num=40,.quadwp_io_num=-1,.quadhd_io_num=-1};
    int e=spi_bus_initialize(SPI2_HOST,&b,SPI_DMA_CH_AUTO);
    if(e)return e;
    sdmmc_host_t host=SDSPI_HOST_DEFAULT();host.slot=SPI2_HOST;host.max_freq_khz=20000;
    sdspi_device_config_t dev=SDSPI_DEVICE_CONFIG_DEFAULT();dev.host_id=SPI2_HOST;dev.gpio_cs=12;
    esp_vfs_fat_sdmmc_mount_config_t cfg={.max_files=2,.format_if_mount_failed=false};
    return esp_vfs_fat_sdspi_mount("/sd",&host,&dev,&cfg,&card);
}
void app_main(void){
    int err=mount_sd();
    unsigned idle=0;
    while(idle<300){
        unsigned char c;
        if(!rx(&c,1,1000)){idle++;continue;}
        idle=0;
        if(c=='?'){reply(err?"MOUNT":"HELLO",err?err:sizeof buf);continue;}
        if(c=='Q')break;
        if(c=='X'){cancel();reply("CANCEL",0);continue;}
        if(err)continue;
        if(c=='V'&&!out){
            // Read-only checks of all previous installers.
            unsigned flags=0;
            expected=405088;checksum=0xfe2b976e;
            if(verify("/sd/Firmware/reVC.bak"))flags|=1;
            expected=451888;checksum=0x8254cbb4;
            if(verify("/sd/Firmware/reVC.b01"))flags|=2;
            expected=454032;checksum=0xfc3c2aca;
            if(verify("/sd/Firmware/reVC.b02"))flags|=4;
            expected=453088;checksum=0x8893c7d9;
            if(verify("/sd/Firmware/reVC.b03"))flags|=8;
            expected=455616;checksum=0xd372841b;
            if(verify(oldImage))flags|=16;
            reply("BACKUPS",flags);continue;
        }
        if(c=='B'){
            unsigned h[3];if(rx(h,sizeof h,2000))begin(h[0],h[1],h[2]);
        }else if(c=='D'&&out){
            unsigned h[3];
            if(!rx(h,sizeof h,2000)||!h[1]||h[1]>sizeof buf||!rx(buf,h[1],3000)){
                cancel();reply("RX",written);continue;
            }
            if(h[0]!=written||h[1]>expected-written||esp_rom_crc32_le(0,buf,h[1])!=h[2]){
                reply("RETRY",written);continue;
            }
            if(fwrite(buf,1,h[1],out)!=h[1]){cancel();reply("WRITE",written);continue;}
            written+=h[1];reply("ACK",written);
        }else if(c=='E'&&out){
            int id=current,ok=fclose(out)==0;
            out=NULL;current=-1;
            if(!ok||written!=expected||!verify(tmp)){reply("VERIFY",id);continue;}
            if(upgrade&&rename(names[id],oldImage)){reply("BACKUP",errno);continue;}
            if(rename(tmp,names[id])){
                int e=errno;if(upgrade)rename(oldImage,names[id]);
                reply("RENAME",e);continue;
            }
            reply("DONE",id);
        }
    }
    cancel();
    if(!err)esp_vfs_fat_sdcard_unmount("/sd",card);
    reply("BYE",0);vTaskDelay(pdMS_TO_TICKS(300));esp_restart();
}
