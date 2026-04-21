/**
 * @file app_cli.h
 * @brief 命令行接口模块接口
 *
 * 提供基于 UART0 的交互式命令行，支持设备配置、查看状态、重启等操作。
 * 在所有启动模式下均可用。
 */

#pragma once

#include "esp_err.h"

/**
 * @brief 初始化 CLI 模块
 * @return ESP_OK 成功
 */
esp_err_t app_cli_init(void);

/**
 * @brief 启动 CLI 任务
 *
 * 创建 FreeRTOS 任务运行交互式命令行，使用 linenoise 库提供行编辑功能。
 */
void app_cli_start(void);
