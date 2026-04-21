/**
 * @file app_boot_mode.h
 * @brief 启动模式检测接口
 *
 * 提供设备启动模式检测功能，支持通过三连上电进入配置模式，
 * 便于设备在没有网络连接时进行本地配置。
 */

#pragma once

#include "esp_err.h"

/**
 * @brief 设备运行模式枚举
 */
typedef enum {
    APP_MODE_NORMAL = 0,    /**< 正常模式：启动所有网络服务 */
    APP_MODE_CONFIG,        /**< 配置模式：仅启动 CLI，用于排查问题 */
    APP_MODE_SAFE,          /**< 安全模式：NVS 打开失败时进入，功能受限 */
} app_mode_t;

#define BOOT_COUNTER_THRESHOLD  3       /**< 进入配置模式的上电次数阈值 */
#define BOOT_STABLE_TIMEOUT_MS  8000    /**< 启动稳定超时（ms），超时后清零计数器 */

/**
 * @brief 获取当前启动模式
 * @return 当前模式
 */
app_mode_t app_boot_mode_get(void);

/**
 * @brief 初始化启动模式检测
 *
 * 读取 NVS 中的启动计数器并递增。若连续上电次数达到阈值则进入配置模式。
 * 否则启动定时器，在稳定运行后清零计数器。
 * @return ESP_OK 成功，其他为错误码
 */
esp_err_t app_boot_mode_init(void);
