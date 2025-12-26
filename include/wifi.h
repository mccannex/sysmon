#ifndef WIFI_H
#define WIFI_H

#include "esp_err.h"

// WiFi configuration
#define WIFI_SSID "synaptic"
#define WIFI_PASSWORD "mangotan5"

// Function declarations
esp_err_t wifi_init(void);
esp_err_t wifi_connect(void);
esp_err_t wifi_wait_for_connection(void);

#endif // WIFI_H
