// EE153 Networked Temperature Probe
// Juan Garcia, Paul Wang, Asher Milberg
// December 2025

/**** Includes ****/
// Various Debugging Includes
#include "freertos/FreeRTOS.h"
#include "freertos/task.h" // Used for timer delay
#include "driver/gpio.h"   // GPIO pin controls

// ESP32-C3 I2C HAL
#include "driver/i2c_master.h"
#include "temp_i2c.h"

// MQTT
#include "mqtt_client.h"
#include "mqtt.h"

// Sleep Modes
#include "esp_sleep.h"

// Time
#include "time.h"
#include "esp_netif_sntp.h" // for getting current time
#include "esp_sntp.h"

/**** Global Constants and Variables ****/
#define STARTUP -1
#define START_OF_DAY 0
#define END_OF_DAY 24

// Important State Variables
RTC_DATA_ATTR int state = -1;
RTC_DATA_ATTR i2c_master_dev_handle_t dev_handle;

// Measurements Collected
RTC_DATA_ATTR int time_measurement[24] = {0};
RTC_DATA_ATTR float temp[24] = {0};

/**** Main ****/
void app_main() {
    // Initialize I2C for Temp Sensor
    i2c_temp_init(&dev_handle);
    
    if (state == STARTUP) {
        // Connect to Wifi and start MQTT
        esp_mqtt_client_handle_t client = mqtt_init();
        esp_mqtt_client_start(client);

        // TODO: Use MQTT published time to set this instead of hard-coded value
        struct timeval time_init;
        time_init.tv_sec = 1764116241; 
        settimeofday(&time_init, NULL); // not bothering with timezones rn, it's in UTC
        
        // Set Temp Sensor into Shutdown Mode
        set_oneshot_mode(&dev_handle);

        state++; // Set state to 0 
        printf("Startup Complete!\n");
    }

    if (state == END_OF_DAY) {
        // TODO: Replace this code below with stuff for sending data over MQTT
        // After 24 measurements, print out array contents
        for(int i = 0; i < END_OF_DAY; i++){
            printf("[%d]: Time: %d, Temp: %f\n", i, time_measurement[i], temp[i]);
        }

        // Reset state to start measuring again on next wakeup
        state = START_OF_DAY;
    }

    /* Normal Measurement Procedure */
    float ic_temp = read_oneshot(&dev_handle);
    
    // Get the current time
    time_t now;
    struct tm timeinfo;
    time(&now);
    localtime_r(&now, &timeinfo);
    
    // Update Time & Temp Arrays in RTC Memory
    time_measurement[state] = now;
    temp[state] = ic_temp;
    
    // For debugging purposes
    printf("State: %d || ", state);
    printf("Epoch Time: %lld || ", now);
    printf("IC Temp: %.4f C\n", ic_temp);
    
    // Update State & Go to Deep Sleep
    state++;
    esp_sleep_enable_timer_wakeup(1000000);  
    esp_deep_sleep_start();
    
    // Technically an unnecessary loop, but we dont want to go past our code
    // into other memory if something goes wrong.
    while(1) {
        printf("This shouldn't be printing\n");
    }
}
    /* Old but useful reference code */

    // Send reading to server
    // char ic_output[50];
    // sprintf(ic_output, "%.4f", ic_temp); // save output float as a string
    // esp_mqtt_client_publish(client, "jgarci21/iteration1/ic_temp", ic_output, 0, 0, 0);

