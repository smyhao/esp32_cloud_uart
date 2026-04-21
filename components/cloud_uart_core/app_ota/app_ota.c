/**
 * @file app_ota.c
 * @brief OTA 空中升级实现（占位）
 *
 * 当前为占位实现，仅打印日志。
 * 后续可基于 esp_https_ota 实现完整的 HTTP OTA 升级流程。
 */

#include "app_ota.h"
#include "esp_log.h"

static const char *TAG = "app_ota";

esp_err_t app_ota_init(void)
{
    ESP_LOGI(TAG, "OTA module initialized (stub)");
    return ESP_OK;
}

esp_err_t app_ota_start(const char *url)
{
    if (!url) return ESP_ERR_INVALID_ARG;
    ESP_LOGW(TAG, "OTA not yet implemented. Requested URL: %s", url);
    return ESP_ERR_NOT_SUPPORTED;
}
