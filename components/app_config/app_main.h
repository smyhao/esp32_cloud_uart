/**
 * @file app_main.h
 * @brief 全局公共头文件
 *
 * 定义了项目中所有组件共享的硬件引脚、缓冲区大小、任务参数等宏，
 * 并声明了全局配置变量 g_config。
 */

#pragma once

#include "app_config.h"
#include "esp_err.h"

/* ========== UART 引脚定义 ========== */
#define UART1_TX_PIN    4       /**< UART1 发送引脚 */
#define UART1_RX_PIN    5       /**< UART1 接收引脚 */
#define UART2_TX_PIN    6       /**< UART2 发送引脚 */
#define UART2_RX_PIN    7       /**< UART2 接收引脚 */

/* ========== 目标设备控制引脚定义 ========== */
#define TARGET_RESET_PIN    12  /**< 目标芯片复位引脚（开漏输出） */
#define TARGET_BOOT_PIN     13  /**< 目标芯片 Boot 引脚（开漏输出） */

/* ========== 缓冲区大小 ========== */
#define UART_BUF_SIZE       2048    /**< UART 驱动内部缓冲区大小 */
#define UART_RD_BUF_SIZE    2048    /**< UART 读取缓冲区大小 */
#define TCP_RECV_BUF_SIZE   2048    /**< TCP 接收缓冲区大小 */

/* ========== WiFi 重连参数 ========== */
#define MAX_WIFI_RECONNECT_RETRIES  10      /**< 最大重连次数 */
#define WIFI_RECONNECT_DELAY_MS     5000    /**< 基础重连延迟（ms），会随重试指数退避 */

/* ========== FreeRTOS 任务参数 ========== */
#define CLI_TASK_STACK_SIZE     4096    /**< CLI 任务栈大小 */
#define CLI_TASK_PRIORITY       3       /**< CLI 任务优先级 */

#define UART_SRV_TASK_STACK     4096    /**< UART 服务任务栈大小 */
#define UART_SRV_TASK_PRIORITY  5       /**< UART 服务任务优先级 */

#define TCP_SRV_TASK_STACK      4096    /**< TCP 服务任务栈大小 */
#define TCP_SRV_TASK_PRIORITY   5       /**< TCP 服务任务优先级 */

#define UDP_TASK_STACK_SIZE     3072    /**< UDP 发现任务栈大小 */
#define UDP_TASK_PRIORITY       3       /**< UDP 发现任务优先级 */

/* 全局设备配置变量，定义在 main.c 中 */
extern app_config_t g_config;
