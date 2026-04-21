#include <stdio.h>
#include <string.h>

#include "esp_chip_info.h"
#include "esp_log.h"
#include "nvs_flash.h"

#include "app_boot_mode.h"
#include "app_cli.h"
#include "app_config.h"
#include "app_main.h"
#include "app_ota.h"
#include "app_status_led.h"
#include "app_target_ctrl.h"
#include "app_tcp_srv.h"
#include "app_uart_srv.h"
#include "app_udp_discovery.h"
#include "app_wifi.h"

static const char *TAG = "main";

app_config_t g_config;

void app_main(void)
{
    ESP_LOGI(TAG, "=== Cloud UART Server v%s ===", APP_FIRMWARE_VERSION);

    esp_chip_info_t chip;
    esp_chip_info(&chip);
    ESP_LOGI(TAG, "Chip: ESP32-S3 rev%d, %d cores, %s%s",
             chip.revision, chip.cores,
             (chip.features & CHIP_FEATURE_WIFI_BGN) ? "WiFi" : "",
             (chip.features & CHIP_FEATURE_BT) ? "/BT" : "");

    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGW(TAG, "NVS partition needs erase, reformatting...");
        ret = nvs_flash_erase();
        if (ret == ESP_OK) {
            ret = nvs_flash_init();
        }
    }
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "NVS init failed: %s", esp_err_to_name(ret));
        return;
    }

    ret = app_config_load(&g_config);
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "Config load failed, continuing with defaults: %s", esp_err_to_name(ret));
    }

    ret = app_status_led_init();
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "Status LED init failed: %s", esp_err_to_name(ret));
    }
    app_status_led_set(APP_LED_STATUS_BOOTING);

    ret = app_ota_init();
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "OTA init warning: %s", esp_err_to_name(ret));
    }

    ret = app_boot_mode_init();
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "Boot mode init returned: %s", esp_err_to_name(ret));
    }

    app_mode_t mode = app_boot_mode_get();
    ESP_LOGI(TAG, "Boot mode: %s",
             mode == APP_MODE_CONFIG ? "CONFIG" :
             mode == APP_MODE_SAFE ? "SAFE" : "NORMAL");

    if (app_cli_init() != ESP_OK) {
        app_status_led_set(APP_LED_STATUS_ERROR);
        ESP_LOGE(TAG, "CLI init failed");
        return;
    }
    app_cli_start();

    if (mode == APP_MODE_CONFIG || mode == APP_MODE_SAFE) {
        app_status_led_set(APP_LED_STATUS_CONFIG_MODE);
        ESP_LOGI(TAG, "Config/Safe mode: only CLI active. Configure and 'save' + 'reboot'.");
        return;
    }

    ESP_LOGI(TAG, "Starting normal operation...");

    ret = app_wifi_init();
    if (ret != ESP_OK) {
        app_status_led_set(APP_LED_STATUS_ERROR);
        ESP_LOGE(TAG, "WiFi init failed: %s", esp_err_to_name(ret));
        return;
    }

    if (strlen(g_config.wifi_ssid) > 0) {
        ret = app_wifi_connect();
        if (ret != ESP_OK) {
            app_status_led_set(APP_LED_STATUS_WIFI_DISCONNECTED);
            ESP_LOGE(TAG, "WiFi connect failed - use CLI to configure: %s", esp_err_to_name(ret));
            return;
        }
    } else {
        app_status_led_set(APP_LED_STATUS_WIFI_DISCONNECTED);
        ESP_LOGW(TAG, "No WiFi SSID configured - use CLI to set 'wifi.ssid' and 'wifi.pass'");
        return;
    }

    ret = app_uart_srv_init();
    if (ret != ESP_OK) {
        app_status_led_set(APP_LED_STATUS_ERROR);
        ESP_LOGE(TAG, "UART service init failed: %s", esp_err_to_name(ret));
        return;
    }
    app_uart_srv_start(UART_NUM_1);
    app_uart_srv_start(UART_NUM_2);

    ret = app_tcp_srv_init();
    if (ret != ESP_OK) {
        app_status_led_set(APP_LED_STATUS_ERROR);
        ESP_LOGE(TAG, "TCP service init failed: %s", esp_err_to_name(ret));
        return;
    }
    app_tcp_srv_start();

    ret = app_udp_discovery_init();
    if (ret != ESP_OK) {
        app_status_led_set(APP_LED_STATUS_ERROR);
        ESP_LOGE(TAG, "UDP discovery init failed: %s", esp_err_to_name(ret));
        return;
    }
    app_udp_discovery_start();

    ret = app_target_ctrl_init();
    if (ret != ESP_OK) {
        app_status_led_set(APP_LED_STATUS_ERROR);
        ESP_LOGE(TAG, "Target control init failed: %s", esp_err_to_name(ret));
        return;
    }

    app_status_led_set(APP_LED_STATUS_WIFI_CONNECTED);
    ESP_LOGI(TAG, "=== System ready ===");
}
