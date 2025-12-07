// Minimal code to initialize and read a value from the ADC
// Based on Espressif example: 
// https://github.com/espressif/esp-idf/blob/f68c131e5603feca21659e92ad85f0c3369692fe/examples/peripherals/adc/oneshot_read/main/oneshot_read_main.c
// Steven Bell <sbell@ece.tufts.edu>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h" // Used for timer delay
#include "esp_adc/adc_oneshot.h"
#include "driver/gpio.h" // GPIO pin controls
#include "math.h" // For calculating logarithms

// For connecting to server via MQTT
#include "nvs_flash.h"
#include "esp_netif.h"
#include "mqtt_client.h"
#include "minimal_wifi.h"

// Wifi constants
#define WIFI_SSID      "Tufts_Wireless"
#define WIFI_PASS      ""

#define BROKER_URI "mqtt://bell-mqtt.eecs.tufts.edu"


/* Pick your ADC channel here.  Channels 0-4 correspond to GPIO 0-4, and are
 * on ADC 1. ADC 2 doesn't work on ESP32-C3 due to a silicon bug, so GPIO 5
 * isn't available. */
#define ADC_CHANNEL ADC_CHANNEL_1

#define GPIO_BASE_ADDR (0x60004000) // Base Address for GPIO Registers
#define GPIO_OUT_W1TS_REG (GPIO_BASE_ADDR + 0x0008) // GPIO Set Register
#define GPIO_OUT_W1TC_REG (GPIO_BASE_ADDR + 0x000C) // GPIO Clear Register

// Specific to using one GPIO Pin
// #define LED_GPIO 2 

// Constants for thermistor resistance calculation
#define RESISTOR_10K 10000
#define BIAS_V 5000 // input voltage in mV
float voltage_to_resistance(int therm_voltage);

// Constants for the Steinhart-Hart computation to get temperature reading
#define R1 400000
#define R2 10000
#define R3 0.5

#define T1 223.15 // in kelvin
#define T2 298.15
#define T3 393.15

#define L1 logf(R1)
#define L2 logf(R2)
#define L3 logf(R3)

#define Y1 (1 / T1)
#define Y2 (1 / T2)
#define Y3 (1 / T3)

#define G2 ((Y2 - Y1) / (L2 - L1))
#define G3 ((Y3 - Y1) / (L3 - L1))

#define C_CONST (((G3 - G2) / (L3 - L2)) / (L1 + L2 + L3))
#define B_CONST (G2 - (C_CONST * ((L1 * L1) + (L1 * L2) + (L2 * L2))))
#define A_CONST (Y1 - (L1 * (B_CONST + ((L1 * L1) * C_CONST))))
float res_to_kelvin(float resistance);
float kelvin_to_celsius(float kelvin);
float kelvin_to_fahrenheit(float kelvin);


void app_main() {
    // Configure the ADC
    adc_oneshot_unit_init_cfg_t adc1_init_cfg = {
        .unit_id = ADC_UNIT_1
    };
    adc_oneshot_unit_handle_t adc1_handle;
    adc_oneshot_new_unit(&adc1_init_cfg, &adc1_handle);


    // Configure the channel within the ADC
    adc_oneshot_chan_cfg_t adc1_cfg = {
        .bitwidth = ADC_BITWIDTH_DEFAULT, // Default is 12 bits (max)
        .atten = ADC_ATTEN_DB_12 // attentuate the ADC to have a range from 0 to 2500 mV
    };

    adc_oneshot_config_channel(adc1_handle, ADC_CHANNEL, &adc1_cfg);

    // Calibrate ADC fitting curve
    adc_cali_curve_fitting_config_t cali_config = {
    .unit_id = ADC_UNIT_1,
    .atten = ADC_ATTEN_DB_12,
    .bitwidth = ADC_BITWIDTH_DEFAULT,
    };
    adc_cali_handle_t cali_handle;
    adc_cali_create_scheme_curve_fitting(&cali_config, &cali_handle);

    // // Configure the LED pin
    // gpio_reset_pin(LED_GPIO);
    // gpio_set_direction(LED_GPIO, GPIO_MODE_OUTPUT);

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

    while(1){
        // Sample the ADC and save the result
        int adc_raw;
        adc_oneshot_read(adc1_handle, ADC_CHANNEL, &adc_raw);

        // Convert reading to a voltage
        int adc_voltage;
        adc_cali_raw_to_voltage(cali_handle, adc_raw, &adc_voltage);
        printf("ADC Therm Voltage: %d\n", adc_voltage);
        
        // Calculate the resistance of the thermistor
        float therm_res = voltage_to_resistance(adc_voltage);
        printf("ADC Therm Resistance: %.4f\n", therm_res);
        
        // Use the resistance to calculate degrees in Kelvin
        float kelvin_reading = res_to_kelvin(therm_res);
        printf("ADC Kelvin Reading: %.4f\n", kelvin_reading);
        
        float celsius_reading = kelvin_to_celsius(kelvin_reading);
        printf("ADC Celsius Reading: %.4f\n", celsius_reading);
        
        float fahrenheit_reading = kelvin_to_fahrenheit(kelvin_reading);
        printf("ADC Fahrenheit Reading: %.4f\n", fahrenheit_reading);

        // Put final output value into a buffer
        char temperature_output[50];
        sprintf(temperature_output, "%.4f", celsius_reading);
        printf("OUTPUTTING: ");
        printf(temperature_output);
        printf("\n");
        
        // Use MQTT protocol to output temperature reading
        esp_mqtt_client_publish(client, "jgarci21/iteration1/thermistor_temp", temperature_output, 0, 0, 0);
        printf("\n");

        vTaskDelay(1000 / portTICK_PERIOD_MS);
    }

    // If we had other things to do with the ADC, we could release it with
    // adc_oneshot_del_unit(adc1_handle);

}

// Takes an input (in mV) and calculates the resistance of the thermistor 
float voltage_to_resistance(int therm_voltage) {
    if (therm_voltage == 5000) {
        return 0;
    }

    float t_vol = therm_voltage;
    float denom = BIAS_V - t_vol;
    float voltage_result = t_vol / denom;

    return RESISTOR_10K * voltage_result;
}

float res_to_kelvin(float resistance) {
    float ln_res = logf(resistance);
    float second_part = B_CONST * ln_res;
    float third_part = C_CONST * (ln_res * ln_res * ln_res);

    float near_result = A_CONST + second_part + third_part;
    return (1 / near_result);
}

float kelvin_to_celsius(float kelvin) {
    return kelvin - 273.15;
}

float kelvin_to_fahrenheit(float kelvin) {
    return (1.8 * (kelvin - 273.15)) + 32;
}
