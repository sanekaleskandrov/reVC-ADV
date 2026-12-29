// Use the ESP-IDF port's factory calibration and rated 240 MHz PLL setting.
// Only the internal calibration helper is linked, never the RTC startup routine.
#include "rtc_init.c"
#include "hal/clk_tree_ll.h"
#include "esp_rom_sys.h"
#include "esp_rom_regi2c.h"
unsigned game_clock(void){
    if(clk_ll_bbpll_get_freq_mhz()!=480)return 40;
    rtc_set_stored_dbias();
    esp_rom_regi2c_write_mask(I2C_DIG_REG,I2C_DIG_REG_HOSTID,I2C_DIG_REG_EXT_RTC_DREG,4,0,g_rtc_dbias_pvt_240m);
    esp_rom_regi2c_write_mask(I2C_DIG_REG,I2C_DIG_REG_HOSTID,I2C_DIG_REG_EXT_DIG_DREG,4,0,g_dig_dbias_pvt_240m);
    esp_rom_delay_us(40);
    REG_SET_FIELD(RTC_CNTL_DATE_REG,RTC_CNTL_SLAVE_PD,DEFAULT_LDO_SLAVE>>3);
    clk_ll_cpu_set_freq_mhz_from_pll(240);
    clk_ll_cpu_set_divider(1);
    clk_ll_cpu_set_src(SOC_CPU_CLK_SRC_PLL);
    return 240;
}
