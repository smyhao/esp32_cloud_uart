#pragma once

#include "esp_err.h"

esp_err_t app_ota_init(void);
esp_err_t app_ota_start(const char *url);
