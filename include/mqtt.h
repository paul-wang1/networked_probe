#include "nvs_flash.h"
#include "esp_netif.h"
#include "mqtt_client.h"
#include "minimal_wifi.h"

// Wifi  & MQTT constants
#define WIFI_SSID      "Tufts_Wireless"
#define WIFI_PASS      ""
#define BROKER_URI "mqtt://bell-mqtt.eecs.tufts.edu"

// Handle Wifi Connection & Connecting to MQTT
esp_mqtt_client_handle_t mqtt_init();