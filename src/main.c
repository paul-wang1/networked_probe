// EE153 Networked Temperature Probe
// Juan Garcia, Paul Wang, Asher Milberg
// December 2025

/**** Includes ****/

// Various Debugging 
#include "freertos/FreeRTOS.h"
#include "freertos/task.h" // Used for timer delay
#include "driver/gpio.h" // GPIO pin controls

// I2D
#include "driver/i2c_master.h"

// Sleep Modes
#include "esp_sleep.h"

// Getting real time
#include "time.h"
#include "esp_netif_sntp.h" // for getting current time
#include "esp_sntp.h"

// For connecting to server via MQTT
#include "nvs_flash.h"
#include "esp_netif.h"
#include "mqtt_client.h"
#include "minimal_wifi.h"

/**** Global Constants and Variables ****/

// Wifi  & MQTT constants
#define WIFI_SSID      "Tufts_Wireless"
#define WIFI_PASS      ""
#define BROKER_URI "mqtt://bell-mqtt.eecs.tufts.edu"

// Constants For I2C Communication
#define I2C_MASTER_SCL_IO 3
#define I2C_MASTER_SDA_IO 2

// Count # of Measurements
RTC_DATA_ATTR int state = 0;

// Measurements Collected
RTC_DATA_ATTR int time_measurement[24] = {0};
RTC_DATA_ATTR float temp[24] = {0};

/**** Global Constants and Variables ****/

void app_main() {
    /* Set up the I2C Connection */
    i2c_master_bus_config_t i2c_mst_config = {
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .i2c_port   = I2C_NUM_0, // pick default port
        .scl_io_num = I2C_MASTER_SCL_IO,
        .sda_io_num = I2C_MASTER_SDA_IO,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true, 
    };
    i2c_master_bus_handle_t bus_handle;
    ESP_ERROR_CHECK(i2c_new_master_bus(&i2c_mst_config, &bus_handle));

    i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = 0x48, // Address of temp IC when ADD0 is grounded
        .scl_speed_hz = 100000, // 100kHz
    };
    i2c_master_dev_handle_t dev_handle;
    ESP_ERROR_CHECK(i2c_master_bus_add_device(bus_handle, &dev_cfg, &dev_handle));

    /* Set up Wifi for MQTT Communication */
        // Enable Flash (aka non-volatile storage, NVS)
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
      ESP_ERROR_CHECK(nvs_flash_erase());
      ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    // Normally we'd need to initialize the event loop and the network stack,
    // but both of these will be done when we connect to WiFi.
    printf("Connecting to WiFi...");
    wifi_connect(WIFI_SSID, WIFI_PASS);

    // Initialize the MQTT client
    // Read the documentation for more information on what you can configure:
    // https://docs.espressif.com/projects/esp-idf/en/latest/esp32c3/api-reference/protocols/mqtt.html
    esp_mqtt_client_config_t mqtt_cfg = {
        .broker.address.uri = BROKER_URI,
    };
    esp_mqtt_client_handle_t client = esp_mqtt_client_init(&mqtt_cfg);
    esp_mqtt_client_start(client);

    // Set up the time only if starting up first time
    if (state == 0) {
        // TODO: Use MQTT published time to set this instead of hard-coded value
        struct timeval time_init;
        time_init.tv_sec = 1764116241; 
        settimeofday(&time_init, NULL); // not bothering with timezones rn, it's in UTC

        printf("DONE SETTING UP TIME!\n");
    }

    while(1) { // While loop is techically unnecessary...
        if (state >= 24) {
            // After 24 measurements, print out array contents
            for(int i = 0; i < 24; i++){
                printf("[%d]: Time: %d, Temp: %f\n", i, time_measurement[i], temp[i]);
            }
        } else {
            // Try to read from the IC
            uint8_t temp_data[2] = {0};
            esp_err_t i2c_error = i2c_master_receive(dev_handle, temp_data, 2, -1);
            if (i2c_error != ESP_OK) {
                printf("I2C read failure: %s\n", esp_err_to_name(i2c_error));
            }

            // Format reading from the IC according to datasheet
            uint16_t raw_reading;
            raw_reading = temp_data[0] << 4;                 // Ignore bottom 4 bits
            raw_reading = raw_reading | (temp_data[1] >> 4); // Combine both bytes we read in
            float ic_temp = 0.0625 * raw_reading;            // Convert reading to Celsius

            // For debugging purposes
            printf("State: %d ", state);
            printf("IC Temp: %.4f C\n", ic_temp);

            // Send reading to server
            // char ic_output[50];
            // sprintf(ic_output, "%.4f", ic_temp); // save output float as a string
            // esp_mqtt_client_publish(client, "jgarci21/iteration1/ic_temp", ic_output, 0, 0, 0);

            // Get the current time
            time_t now;
            struct tm timeinfo;
            time(&now);
            localtime_r(&now, &timeinfo);

            // Update Measurement Arrays in RTC Memory
            time_measurement[state] = now;
            temp[state] = ic_temp;
        }
        
        // Update State & Go to Deep Sleep
        state++;
        esp_sleep_enable_timer_wakeup(1000000);  
        esp_deep_sleep_start();
    }
}

