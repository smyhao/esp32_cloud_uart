/**
 * @file app_wifi.h
 * @brief WiFi 管理模块接口
 *
 * 提供 WiFi STA 模式的初始化和连接功能，支持 DHCP 和静态 IP 配置，
 * 具有自动重连机制。
 */

#pragma once

#include "esp_err.h"
#include <stdbool.h>

/**
 * @brief 初始化 WiFi 模块
 * @return ESP_OK 成功
 */
esp_err_t app_wifi_init(void);

/**
 * @brief 连接到配置的 WiFi 热点
 *
 * 阻塞等待连接结果，支持超时和重试。
 * @return ESP_OK 连接成功，其他为错误码
 */
esp_err_t app_wifi_connect(void);

/**
 * @brief 断开 WiFi 连接
 */
void app_wifi_disconnect(void);

/**
 * @brief 检查当前是否已连接 WiFi
 * @return true 已连接
 */
bool app_wifi_is_connected(void);

/**
 * @brief 获取当前 IP 地址字符串
 * @param ip_buf 输出缓冲区
 * @param len 缓冲区大小
 * @return ESP_OK 成功
 */
esp_err_t app_wifi_get_ip(char *ip_buf, size_t len);
