/**
 * @file app_ota.h
 * @brief OTA 空中升级接口
 *
 * 提供固件空中升级的接口（当前为占位实现）。
 * 后续可扩展为通过 HTTP 下载新固件并写入 OTA 分区。
 */

#pragma once

#include "esp_err.h"

/**
 * @brief 初始化 OTA 模块
 * @return ESP_OK 成功
 */
esp_err_t app_ota_init(void);

/**
 * @brief 启动 OTA 升级
 * @param url 固件下载 URL
 * @return ESP_OK 成功，ESP_ERR_NOT_SUPPORTED 未实现
 */
esp_err_t app_ota_start(const char *url);
