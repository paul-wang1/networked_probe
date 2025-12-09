// ESP32-C3 I2C HAL
#include "freertos/FreeRTOS.h" // for vTaskDelay
#include "driver/i2c_master.h"

// Constants For I2C Communication
#define I2C_MASTER_SCL_IO 3
#define I2C_MASTER_SDA_IO 2
#define READ_ADDR   0x00
#define CONFIG_ADDR 0x01
#define ONESHOT_EN  0x80
#define DEFAULT_RES 0x60
#define SHUTDOWN_EN 0x01

// Functions for communicating w/ sensor over i2c
void i2c_temp_init(i2c_master_dev_handle_t *dev_handle);
void set_oneshot_mode(i2c_master_dev_handle_t *dev_handle);
float read_oneshot(i2c_master_dev_handle_t *dev_handle);