/**
 * @file app_uart_srv.h
 * @brief UART 服务模块接口
 *
 * 管理 UART1 和 UART2 的硬件初始化和数据收发，
 * 通过环形缓冲区实现与 TCP 服务的数据交换。
 */

#pragma once

#include "driver/uart.h"
#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/ringbuf.h"

/**
 * @brief UART 服务上下文结构体
 *
 * 每个 UART 端口对应一个此结构体，包含硬件配置、环形缓冲区和任务句柄。
 */
typedef struct {
    uart_port_t uart_num;           /**< UART 端口号 */
    int tx_pin;                     /**< TX 引脚 */
    int rx_pin;                     /**< RX 引脚 */
    int baud;                       /**< 波特率 */
    int data_bits;                  /**< 数据位 */
    int stop_bits;                  /**< 停止位 */
    int parity;                     /**< 校验位 */
    int tcp_port;                   /**< 关联的 TCP 端口 */
    RingbufHandle_t tx_ringbuf;     /**< UART RX -> TCP 数据环形缓冲区 */
    RingbufHandle_t rx_ringbuf;     /**< TCP RX -> UART TX 数据环形缓冲区 */
    QueueHandle_t uart_evt_queue;   /**< UART 事件队列（当前未使用） */
    TaskHandle_t rx_task_handle;    /**< UART 接收任务句柄 */
    TaskHandle_t tx_task_handle;    /**< UART 发送任务句柄 */
    const char *name;               /**< 服务名称（用于日志） */
    volatile bool running;          /**< 运行状态标志 */
} uart_service_t;

/**
 * @brief 初始化 UART 服务模块
 * @return ESP_OK 成功
 */
esp_err_t app_uart_srv_init(void);

/**
 * @brief 获取指定 UART 端口的服务上下文
 * @param uart_num UART 端口号
 * @return 服务上下文指针，未找到返回 NULL
 */
uart_service_t *app_uart_srv_get(uart_port_t uart_num);

/**
 * @brief 启动指定 UART 端口的数据收发任务
 * @param uart_num UART 端口号
 */
void app_uart_srv_start(uart_port_t uart_num);

/**
 * @brief 停止指定 UART 端口的数据收发任务
 * @param uart_num UART 端口号
 */
void app_uart_srv_stop(uart_port_t uart_num);

/**
 * @brief 向指定 UART 发送数据（通过环形缓冲区）
 * @param uart_num UART 端口号
 * @param data 数据指针
 * @param len 数据长度
 * @return ESP_OK 成功，ESP_ERR_INVALID_STATE 服务未运行，ESP_ERR_TIMEOUT 缓冲区满
 */
esp_err_t app_uart_srv_send(uart_port_t uart_num, const uint8_t *data, size_t len);
