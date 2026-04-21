#include "app_ota.h"

#include <string.h>

#include "app_status_led.h"
#include "app_wifi.h"
#include "esp_crt_bundle.h"
#include "esp_https_ota.h"
#include "esp_log.h"
#include "esp_ota_ops.h"

static const char *TAG = "app_ota";

static bool is_https_url(const char *url)
{
    return (strncmp(url, "https://", 8) == 0);
}

esp_err_t app_ota_init(void)
{
    const esp_partition_t *running = esp_ota_get_running_partition();
    if (running) {
        ESP_LOGI(TAG, "Running partition: %s", running->label);
        esp_ota_img_states_t ota_state = ESP_OTA_IMG_UNDEFINED;
        esp_err_t err = esp_ota_get_state_partition(running, &ota_state);
        if (err == ESP_OK && ota_state == ESP_OTA_IMG_PENDING_VERIFY) {
            err = esp_ota_mark_app_valid_cancel_rollback();
            if (err == ESP_OK) {
                ESP_LOGI(TAG, "Marked current OTA image as valid");
            } else {
                ESP_LOGW(TAG, "Failed to mark image valid: %s", esp_err_to_name(err));
                return err;
            }
        }
    }

    ESP_LOGI(TAG, "OTA module initialized");
    return ESP_OK;
}

esp_err_t app_ota_start(const char *url)
{
    if (!url || url[0] == '\0') {
        return ESP_ERR_INVALID_ARG;
    }

    if (!app_wifi_is_connected()) {
        ESP_LOGE(TAG, "OTA requires Wi-Fi connection");
        return ESP_ERR_INVALID_STATE;
    }

    if (!is_https_url(url)) {
        ESP_LOGE(TAG, "Only HTTPS OTA URLs are supported by this build");
        return ESP_ERR_INVALID_ARG;
    }

    ESP_LOGI(TAG, "Starting OTA from %s", url);
    app_status_led_set(APP_LED_STATUS_OTA_IN_PROGRESS);

    esp_http_client_config_t http_cfg = {
        .url = url,
        .timeout_ms = 15000,
        .keep_alive_enable = true,
        .crt_bundle_attach = esp_crt_bundle_attach,
    };

    esp_https_ota_config_t ota_cfg = {
        .http_config = &http_cfg,
    };

    esp_err_t err = esp_https_ota(&ota_cfg);
    if (err == ESP_OK) {
        ESP_LOGI(TAG, "OTA finished successfully");
        app_status_led_set(APP_LED_STATUS_OTA_SUCCESS);
        return ESP_OK;
    }

    ESP_LOGE(TAG, "OTA failed: %s", esp_err_to_name(err));
    app_status_led_set(app_wifi_is_connected() ? APP_LED_STATUS_WIFI_CONNECTED
                                               : APP_LED_STATUS_WIFI_DISCONNECTED);
    return err;
}
