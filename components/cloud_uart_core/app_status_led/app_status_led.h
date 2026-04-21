#pragma once

#include <stdint.h>

#include "esp_err.h"

typedef enum {
    APP_LED_STATUS_OFF = 0,
    APP_LED_STATUS_BOOTING,
    APP_LED_STATUS_CONFIG_MODE,
    APP_LED_STATUS_WIFI_DISCONNECTED,
    APP_LED_STATUS_WIFI_CONNECTED,
    APP_LED_STATUS_OTA_IN_PROGRESS,
    APP_LED_STATUS_OTA_SUCCESS,
    APP_LED_STATUS_ERROR,
} app_led_status_t;

esp_err_t app_status_led_init(void);
esp_err_t app_status_led_reconfigure(void);
void app_status_led_set(app_led_status_t status);
app_led_status_t app_status_led_get(void);
esp_err_t app_status_led_set_rgb(uint8_t red, uint8_t green, uint8_t blue);
