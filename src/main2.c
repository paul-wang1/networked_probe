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
#define OUTPUT_BUF_SIZE 1200

// Important State Variables
RTC_DATA_ATTR int state = -1;
RTC_DATA_ATTR i2c_master_dev_handle_t dev_handle;
RTC_DATA_ATTR int status = 0;
time_t now;
char error_log[100] = "NO ERRORS :)";

// Measurements Collected
RTC_DATA_ATTR time_t time_measurement[24] = {0};
RTC_DATA_ATTR float temp[24] = {0};

// JSON Formatting Function
void format_json_output(char *output_buffer);

/**** Main ****/
void app_main() {
    // For debugging, print a newline to make our output easier to see on the serial monitor
    printf("\n");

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

    // Store the current time
    struct tm timeinfo;
    time(&now);
    localtime_r(&now, &timeinfo);

    if (state == END_OF_DAY) {
        // Format our data into JSON
        char output_buffer[OUTPUT_BUF_SIZE];
        format_json_output(output_buffer);

        // Connect to Wifi and start MQTT
        esp_mqtt_client_handle_t client = mqtt_init();
        esp_mqtt_client_start(client);
        
        // TODO: Send out over MQTT here:
        // esp_mqtt_client_publish(client, "jgarci21/iteration1/ic_temp", ic_output, 0, 0, 0);

        // Reset state to start measuring again on next wakeup
        state = START_OF_DAY;
    }

    /* Normal Measurement Procedure */
    float ic_temp = read_oneshot(&dev_handle);
    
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

/* Format:
{
    "measurements": [
        [1764874933, 20.14],
        [1765004933, -13.00],
        [1767004933, 100.05]
    ],
    "board_time": 1768000000,
    "heartbeat": {
        "status": 0,
        "clock_skew_ms": -7,
        "battery_capacity": 58,
        "connections_missed": 2,
        "rssi": -30,
        "text": [
            "error: no wifi :(",
            "imagine this string was a descriptive error message"
        ]
    }
}
*/

void format_json_output(char *output_buffer) {
    snprintf(output_buffer,
             OUTPUT_BUF_SIZE,
"{\n\t\"measurements\": [\n\t[%lld, %.4f],\n\t[%lld, %.4f],\n\t[%lld, %.4f],\n\t[%lld, %.4f],\n\t[%lld, %.4f],\n\t[%lld, %.4f],\n\t[%lld, %.4f],\n\t[%lld, %.4f],\n\t[%lld, %.4f],\n\t[%lld, %.4f],\n\t[%lld, %.4f],\n\t[%lld, %.4f],\n\t[%lld, %.4f],\n\t[%lld, %.4f],\n\t[%lld, %.4f],\n\t[%lld, %.4f],\n\t[%lld, %.4f],\n\t[%lld, %.4f],\n\t[%lld, %.4f],\n\t[%lld, %.4f],\n\t[%lld, %.4f],\n\t[%lld, %.4f],\n\t[%lld, %.4f],\n\t[%lld, %.4f]],\n\t\"board_time\": %lld,\n\t\"heartbeat\": {\n\t\t\"status\": %d,\n\t\t\"text\": [\n\t\t\t\"%s\"\n\t\t]\n\t}\n}",
            time_measurement[0],
            temp[0],
            time_measurement[1],
            temp[1],
            time_measurement[2],
            temp[2],
            time_measurement[3],
            temp[3],
            time_measurement[4],
            temp[4],
            time_measurement[5],
            temp[5],
            time_measurement[6],
            temp[6],
            time_measurement[7],
            temp[7],
            time_measurement[8],
            temp[8],
            time_measurement[9],
            temp[9],
            time_measurement[10],
            temp[10],
            time_measurement[11],
            temp[11],
            time_measurement[12],
            temp[12],
            time_measurement[13],
            temp[13],
            time_measurement[14],
            temp[14],
            time_measurement[15],
            temp[15],
            time_measurement[16],
            temp[16],
            time_measurement[17],
            temp[17],
            time_measurement[18],
            temp[18],
            time_measurement[19],
            temp[19],
            time_measurement[20],
            temp[20],
            time_measurement[21],
            temp[21],
            time_measurement[22],
            temp[22],
            time_measurement[23],
            temp[23],
            now,
            status,
            error_log);

    // For debugging
    printf("%s", output_buffer);
}

/* Old but useful reference code */

// Send reading to server
// char ic_output[50];
// sprintf(ic_output, "%.4f", ic_temp); // save output float as a string
// esp_mqtt_client_publish(client, "jgarci21/iteration1/ic_temp", ic_output, 0, 0, 0);

