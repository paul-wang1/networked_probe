#include "freertos/FreeRTOS.h"
#include "freertos/task.h" // Contains thread delay function
#include "driver/gpio.h" // GPIO pin controls

#define GPIO_BASE_ADDR (0x60004000) // Base Address for GPIO Registers
#define GPIO_OUT_W1TS_REG (GPIO_BASE_ADDR + 0x0008) // GPIO Set Register
#define GPIO_OUT_W1TC_REG (GPIO_BASE_ADDR + 0x000C) // GPIO Clear Register

// Specific to using one GPIO Pin
#define BLINK_GPIO 4

void app_main() {
    gpio_reset_pin(BLINK_GPIO);
    gpio_set_direction(BLINK_GPIO, GPIO_MODE_OUTPUT);
    while(1){
        gpio_set_level(BLINK_GPIO, 1);
        vTaskDelay(pdTICKS_TO_MS(500));
        gpio_set_level(BLINK_GPIO, 0);
        vTaskDelay(pdTICKS_TO_MS(500));
    }   
}