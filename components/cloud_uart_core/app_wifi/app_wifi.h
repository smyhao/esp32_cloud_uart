#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "esp_err.h"

esp_err_t app_wifi_init(void);
esp_err_t app_wifi_connect(void);
void app_wifi_disconnect(void);
bool app_wifi_is_connected(void);
esp_err_t app_wifi_get_ip(char *ip_buf, size_t len);
