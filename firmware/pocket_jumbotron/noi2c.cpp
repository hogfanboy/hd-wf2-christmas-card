// The panel library brings in Adafruit's drawing library, whose support for other displays brings in Arduino's Wire and
// with it the whole I2C driver. Boards without sensors use no I2C, so these empty ones stand in for it (as noled.cpp).
#include "board.h"
#if !HAS_SENSORS
#include <esp32-hal-i2c.h>
#include <esp32-hal-i2c-slave.h>
extern "C" {
esp_err_t i2cInit(uint8_t, int8_t, int8_t, uint32_t) { return ESP_FAIL; }
esp_err_t i2cDeinit(uint8_t) { return ESP_OK; }
bool i2cIsInit(uint8_t) { return false; }
esp_err_t i2cSetClock(uint8_t, uint32_t) { return ESP_FAIL; }
esp_err_t i2cGetClock(uint8_t, uint32_t *) { return ESP_FAIL; }
esp_err_t i2cWrite(uint8_t, uint16_t, const uint8_t *, size_t, uint32_t) { return ESP_FAIL; }
esp_err_t i2cRead(uint8_t, uint16_t, uint8_t *, size_t, uint32_t, size_t *) { return ESP_FAIL; }
esp_err_t i2cWriteReadNonStop(uint8_t, uint16_t, const uint8_t *, size_t, uint8_t *, size_t, uint32_t, size_t *) { return ESP_FAIL; }
esp_err_t i2cSlaveAttachCallbacks(uint8_t, i2c_slave_request_cb_t, i2c_slave_receive_cb_t, void *) { return ESP_FAIL; }
esp_err_t i2cSlaveInit(uint8_t, int, int, uint16_t, uint32_t, size_t, size_t) { return ESP_FAIL; }
esp_err_t i2cSlaveDeinit(uint8_t) { return ESP_OK; }
size_t i2cSlaveWrite(uint8_t, const uint8_t *, uint32_t, uint32_t) { return 0; }
}
#endif
