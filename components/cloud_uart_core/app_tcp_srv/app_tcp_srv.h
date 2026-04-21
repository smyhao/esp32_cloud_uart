/**
 * @file app_tcp_srv.h
 * @brief TCP 桥接服务接口
 *
 * 提供 TCP 服务器功能，将客户端的 TCP 连接与 UART 服务进行双向数据转发，
 * 实现 TCP-UART 透明桥接。支持 UART1 和 UART2 两个端口。
 */

#pragma once

#include "esp_err.h"
#include "driver/uart.h"

/**
 * @brief 初始化 TCP 服务模块
 * @return ESP_OK 成功
 */
esp_err_t app_tcp_srv_init(void);

/**
 * @brief 启动 TCP 监听和桥接任务
 *
 * 为 UART1 和 UART2 各创建一个 TCP 服务器任务。
 */
void app_tcp_srv_start(void);

/**
 * @brief 停止 TCP 服务
 */
void app_tcp_srv_stop(void);
