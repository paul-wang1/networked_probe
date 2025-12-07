// Iteration 1 of Networked Temperature Probe
// Juan Garcia 

#include "freertos/FreeRTOS.h"
#include "freertos/task.h" // Used for timer delay
#include "driver/gpio.h" // GPIO pin controls

#include "esp_sleep.h" // for sleep modes
#include "time.h"
#include "esp_netif_sntp.h" // for getting current time
#include "esp_sntp.h"



// TODO: Figure out how to store a state variable into memory.
RTC_DATA_ATTR int state = 0;

void app_main() {
    // Setup only if state is zero
    if (state == 0) {
        // Time Setup
        struct timeval time_init;
        time_init.tv_sec = 1764116241; // This needs to be changed every time we flash...
        settimeofday(&time_init, NULL); // not bothering with timezones rn, it's in UTC

        printf("DONE SETTING UP!\n");
    }

    while(1){    
        // Get the current time
        time_t now;
        struct tm timeinfo;
        char time_buffer[64] = {0};

        time(&now);
        localtime_r(&now, &timeinfo);
        strftime(time_buffer, sizeof(time_buffer), "%c", &timeinfo);
        printf("Current time in UTC: %s\n", time_buffer);
        printf("State is: %d\n", state);
        state++;
        
        // Go to sleep for 3 sec
        esp_sleep_enable_timer_wakeup(3000000);  
        esp_deep_sleep_start();
    }
}