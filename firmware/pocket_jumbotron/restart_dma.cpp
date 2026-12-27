// Clean restarts on boards whose panel buffers are in PSRAM (Waveshare, built with -DSPIRAM_DMA_BUFFER and
// -Wl,--wrap=esp_restart_noos).
// The panel's DMA reads PSRAM all the time, also while the card restarts. The system's restart code (ESP-IDF 5.5 as in
// esp32 core 3.3.13) resets the memory bus first and the DMA after it. If a read is under way at that moment the bus
// stays stuck, the next start hangs on its first access, and only the chip's watchdog gets it going again: a "watchdog" crash in
// /api/info at a restart that was asked for (WiFi update, 4 am, settings), so a quiet restart also lost its quiet.
// Espressif fixed the order on 2026-11-03 (esp-idf e0e1f774, "stop all DMA masters before resetting the bus on restart").
// Until a core with that is used, this does it from outside: every software restart (ESP.restart, a panic, the freeze guard)
// goes through esp_restart_noos. First the DMA is asked to stop and gets the time to finish the piece it is reading (at most
// 4 KB, ~150 us), so that no read of the PSRAM is cut off half way. Then DMA and SD card stay held in reset, so nothing on
// either core can start them again; the system's code lets go of them after it has stopped that core and reset the bus.
// Before all that the panel goes dark: the DMA stops at any point of a picture, and if that is while a row is lit, the row
// stays on at full power until the next start sets the panel up again. A white panel at full power takes ~4 A, two of them
// more than a USB plug gives (spare board, 2026-12-24: bright lines, a start as after a power cut). So the OE pin is taken
// away from the LCD unit and held high (= dark); pins keep their state through a software restart.
// Boards without PSRAM don't need it: their panel is fed from the chip's own RAM, which is not on that bus.
#ifdef SPIRAM_DMA_BUFFER
#include <ESP32-HUB75-MatrixPanel-I2S-DMA.h>
#include <esp_attr.h>
#include <esp_rom_sys.h>
#include <soc/gdma_struct.h>
#include <soc/gpio_sig_map.h>
#include <soc/gpio_struct.h>
#include <soc/soc.h>
#include <soc/system_reg.h>
#include "board.h"
static constexpr HUB75_I2S_CFG::i2s_pins RP = HUB75_PINS;
static_assert(RP.oe >= 0 && RP.oe < 32, "OE pin: use out1_w1ts for GPIO 32 and up");
extern "C" void __real_esp_restart_noos(void) __attribute__((noreturn));
extern "C" void __wrap_esp_restart_noos(void) __attribute__((noreturn));
// IRAM: a panic may come here with the flash cache off (so no gdma_ll functions, they could end up in flash).
extern "C" IRAM_ATTR void __wrap_esp_restart_noos(void) {
  GPIO.out_w1ts = 1u << RP.oe;
  GPIO.enable_w1ts = 1u << RP.oe;
  GPIO.func_out_sel_cfg[RP.oe].val = SIG_GPIO_OUT_IDX | (1u << 10);   // bit 10: on/off from the GPIO unit too
  for (int i = 0; i < 5; i++) { GDMA.channel[i].out.link.stop = 1; GDMA.channel[i].in.link.stop = 1; }
  esp_rom_delay_us(400);
  SET_PERI_REG_MASK(SYSTEM_PERIP_RST_EN1_REG, SYSTEM_DMA_RST | SYSTEM_SDIO_HOST_RST);
  esp_rom_delay_us(10);
  __real_esp_restart_noos();
}
#endif
