// ESP32-S3 I2S1, one-shot GDMA transfers. No interrupts or SDK startup.
#include "hal/i2s_ll.h"
#include "hal/gdma_ll.h"
#define TX ((i2s_dev_t*)0x6002d000)
#define DMA0 ((gdma_dev_t*)0x6003f000)
#define HW(a) (*(volatile uint32_t*)(a))
static struct {uint32_t control; const void* data; void* next;} desc;
static int16_t mono[2][1536] __attribute__((aligned(4)));
static bool running;
static int active,pending;
void sound_init(void){
    HW(0x600c0018)|=1u<<21;
    HW(0x600c001c)|=1u<<6;
    HW(0x600c0020)|=1u<<21;
    HW(0x600c0020)&=~(1u<<21);
    HW(0x600c0024)&=~(1u<<6);
    TX->tx_clkm_conf.clk_en=1;
    i2s_ll_tx_enable_clock(TX);
    i2s_ll_mclk_bind_to_tx_clk(TX);
    i2s_ll_tx_clk_set_src(TX,I2S_CLK_SRC_PLL_160M);
    // 160 MHz / (39 + 1/16) / 8 / 32 = 16000 Hz.
    i2s_ll_tx_set_raw_clk_div(TX,39,15,0,1,0);
    i2s_ll_tx_set_bck_div_num(TX,8);
    i2s_ll_tx_enable_std(TX);
    i2s_ll_tx_reset(TX);
    i2s_ll_tx_set_slave_mod(TX,false);
    i2s_ll_tx_set_sample_bit(TX,16,16);
    i2s_ll_tx_enable_msb_shift(TX,true);
    i2s_ll_tx_set_ws_width(TX,16);
    i2s_ll_tx_enable_mono_mode(TX,true);
    i2s_ll_tx_select_std_slot(TX,I2S_STD_SLOT_LEFT);
    i2s_ll_tx_set_skip_mask(TX,false);
    i2s_ll_tx_set_half_sample_bit(TX,16);
    i2s_ll_tx_set_ws_idle_pol(TX,false);
    i2s_ll_tx_set_bit_order(TX,false);
    i2s_ll_tx_enable_left_align(TX,true);
    i2s_ll_tx_enable_big_endian(TX,false);
    i2s_ll_tx_reset_fifo(TX);
    gdma_ll_tx_reset_channel(DMA0,0);
    gdma_ll_tx_connect_to_periph(DMA0,0,GDMA_TRIG_PERIPH_I2S,4);
    gdma_ll_tx_enable_owner_check(DMA0,0,false);
    gdma_ll_tx_enable_auto_write_back(DMA0,0,false);
    gdma_ll_tx_enable_interrupt(DMA0,0,255,false);
}
unsigned sound_state(void){
    return gdma_ll_tx_get_interrupt_status(DMA0,0,true);
}
void sound_pump(void){
    if(!pending||(running&&!(sound_state()&GDMA_LL_EVENT_TX_TOTAL_EOF)))return;
    active^=1;
    unsigned size=2*pending;
    pending=0;
    desc.data=mono[active];desc.control=0xc0000000u|(size<<12)|size;
    __asm__ volatile ("memw" ::: "memory");
    gdma_ll_tx_clear_interrupt_status(DMA0,0,255);
    gdma_ll_tx_set_desc_addr(DMA0,0,(uint32_t)&desc);
    gdma_ll_tx_start(DMA0,0);
    if(!running){i2s_ll_tx_start(TX);running=true;}
}
bool sound_ready(void){sound_pump();return !pending;}
bool sound_queue(const int16_t* stereo,int n){
    if(n<=0||n>1536||!sound_ready())return false;
    int16_t* out=mono[active^1];
    for(int i=0;i<n;i++)out[i]=stereo[2*i];
    if(n&1)out[n++]=0;
    pending=n;
    sound_pump();
    return true;
}
