/**
 * @file app_udp_discovery.h
 * @brief UDP 设备发现服务接口
 *
 * 提供基于 UDP 广播的设备发现功能，允许局域网内的客户端
 * 通过发送特定魔法字符串发现本设备的存在和状态。
 */

#pragma once

#include "esp_err.h"

/**
 * @brief 初始化 UDP 发现模块
 * @return ESP_OK 成功
 */
esp_err_t app_udp_discovery_init(void);

/**
 * @brief 启动 UDP 发现服务任务
 *
 * 若配置中禁用了 UDP 发现，则直接返回。
 */
void app_udp_discovery_start(void);

/**
 * @brief 停止 UDP 发现服务
 */
void app_udp_discovery_stop(void);
