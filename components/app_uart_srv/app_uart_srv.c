/**
 * @file app_uart_srv.c
 * @brief UART 服务实现
 *
 * 实现 UART1 和 UART2 的驱动初始化和数据收发：
 * - 每个 UART 有独立的 RX 和 TX 任务
 * - 使用 FreeRTOS 环形缓冲区作为 UART 与 TCP 之间的数据通道
 * - RX 任务：从 UART 读取数据，写入 tx_ringbuf（供 TCP 发送）
 * - TX 任务：从 rx_ringbuf 读取数据（来自 TCP），写入 UART
 */

#include "app_uart_srv.h"
#include "app_main.h"
#include "esp_log.h"
#include "driver/uart.h"
#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <string.h>

static const char *TAG = "app_uart_srv";

/* 两个 UART 服务的静态实例：UART1 和 UART2 */
static uart_service_t s_services[2];

/**
 * @brief 将整数值转换为 UART 数据位枚举
 */
static uart_word_length_t to_word_length(int bits)
{
    switch (bits) {
        case 5: return UART_DATA_5_BITS;
        case 6: return UART_DATA_6_BITS;
        case 7: return UART_DATA_7_BITS;
        default: return UART_DATA_8_BITS;
    }
}

/**
 * @brief 将整数值转换为 UART 停止位枚举
 */
static uart_stop_bits_t to_stop_bits(int bits)
{
    switch (bits) {
        case 2: return UART_STOP_BITS_2;
        default: return UART_STOP_BITS_1;
    }
}

/**
 * @brief 将整数值转换为 UART 校验位枚举
 */
static uart_parity_t to_parity(int p)
{
    switch (p) {
        case 1: return UART_PARITY_ODD;
        case 2: return UART_PARITY_EVEN;
        default: return UART_PARITY_DISABLE;
    }
}

/**
 * @brief UART 接收任务
 *
 * 持续从 UART 读取数据，写入 tx_ringbuf。
 * 若环形缓冲区满则丢弃数据并输出警告。
 */
static void uart_rx_task(void *arg)
{
    uart_service_t *svc = (uart_service_t *)arg;
    uint8_t *buf = malloc(UART_RD_BUF_SIZE);
    if (!buf) {
        ESP_LOGE(TAG, "[%s] Failed to alloc RX buf", svc->name);
        vTaskDelete(NULL);
        return;
    }

    ESP_LOGI(TAG, "[%s] RX task started", svc->name);

    while (svc->running) {
        int len = uart_read_bytes(svc->uart_num, buf, UART_RD_BUF_SIZE, pdMS_TO_TICKS(100));
        if (len > 0 && svc->tx_ringbuf) {
            BaseType_t ret = xRingbufferSend(svc->tx_ringbuf, buf, len, pdMS_TO_TICKS(100));
            if (ret != pdTRUE) {
                ESP_LOGW(TAG, "[%s] TX ringbuf full, %d bytes dropped", svc->name, len);
            }
        }
    }

    free(buf);
    vTaskDelete(NULL);
}

/**
 * @brief UART 发送任务
 *
 * 从 rx_ringbuf 读取来自 TCP 的数据，写入 UART。
 */
static void uart_tx_task(void *arg)
{
    uart_service_t *svc = (uart_service_t *)arg;

    ESP_LOGI(TAG, "[%s] TX task started", svc->name);

    while (svc->running) {
        size_t item_size = 0;
        uint8_t *data = (uint8_t *)xRingbufferReceive(svc->rx_ringbuf, &item_size, pdMS_TO_TICKS(100));
        if (data && item_size > 0) {
            uart_write_bytes(svc->uart_num, data, item_size);
            vRingbufferReturnItem(svc->rx_ringbuf, data);
        }
    }

    vTaskDelete(NULL);
}

/**
 * @brief 初始化单个 UART 服务结构体
 */
static void init_service(uart_service_t *svc, uart_port_t port, int tx, int rx,
                         int baud, int db, int sb, int par, int tcp_port, const char *name)
{
    svc->uart_num = port;
    svc->tx_pin = tx;
    svc->rx_pin = rx;
    svc->baud = baud;
    svc->data_bits = db;
    svc->stop_bits = sb;
    svc->parity = par;
    svc->tcp_port = tcp_port;
    svc->name = name;
    svc->tx_ringbuf = NULL;
    svc->rx_ringbuf = NULL;
    svc->uart_evt_queue = NULL;
    svc->rx_task_handle = NULL;
    svc->tx_task_handle = NULL;
    svc->running = false;
}

/**
 * @brief 初始化 UART 服务模块
 *
 * 配置 UART1 和 UART2 的硬件参数，安装驱动，创建环形缓冲区。
 */
esp_err_t app_uart_srv_init(void)
{
    app_config_t *c = &g_config;

    init_service(&s_services[0], UART_NUM_1,
                 UART1_TX_PIN, UART1_RX_PIN,
                 c->uart1_baud, c->uart1_data_bits, c->uart1_stop_bits, c->uart1_parity,
                 c->tcp_port_uart1, "UART1");

    init_service(&s_services[1], UART_NUM_2,
                 UART2_TX_PIN, UART2_RX_PIN,
                 c->uart2_baud, c->uart2_data_bits, c->uart2_stop_bits, c->uart2_parity,
                 c->tcp_port_uart2, "UART2");

    for (int i = 0; i < 2; i++) {
        uart_service_t *svc = &s_services[i];

        uart_config_t uart_cfg = {
            .baud_rate = svc->baud,
            .data_bits = to_word_length(svc->data_bits),
            .parity = to_parity(svc->parity),
            .stop_bits = to_stop_bits(svc->stop_bits),
            .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
            .source_clk = UART_SCLK_DEFAULT,
        };

        ESP_ERROR_CHECK(uart_driver_install(svc->uart_num, UART_BUF_SIZE * 2, UART_BUF_SIZE * 2, 0, NULL, 0));
        ESP_ERROR_CHECK(uart_param_config(svc->uart_num, &uart_cfg));
        ESP_ERROR_CHECK(uart_set_pin(svc->uart_num, svc->tx_pin, svc->rx_pin, -1, -1));
        gpio_pullup_en(svc->rx_pin);

        svc->tx_ringbuf = xRingbufferCreate(8192, RINGBUF_TYPE_NOSPLIT);
        svc->rx_ringbuf = xRingbufferCreate(8192, RINGBUF_TYPE_NOSPLIT);
        if (!svc->tx_ringbuf || !svc->rx_ringbuf) {
            ESP_LOGE(TAG, "[%s] Failed to create ringbufs", svc->name);
            return ESP_ERR_NO_MEM;
        }

        ESP_LOGI(TAG, "[%s] initialized: baud=%d pins=%d/%d tcp_port=%d",
                 svc->name, svc->baud, svc->tx_pin, svc->rx_pin, svc->tcp_port);
    }

    return ESP_OK;
}

/**
 * @brief 启动指定 UART 端口的数据收发任务
 */
void app_uart_srv_start(uart_port_t uart_num)
{
    uart_service_t *svc = app_uart_srv_get(uart_num);
    if (!svc || svc->running) return;

    svc->running = true;

    char name[16];
    snprintf(name, sizeof(name), "u%d_rx", uart_num);
    xTaskCreate(uart_rx_task, name, UART_SRV_TASK_STACK, svc, UART_SRV_TASK_PRIORITY, &svc->rx_task_handle);

    snprintf(name, sizeof(name), "u%d_tx", uart_num);
    xTaskCreate(uart_tx_task, name, UART_SRV_TASK_STACK, svc, UART_SRV_TASK_PRIORITY, &svc->tx_task_handle);

    ESP_LOGI(TAG, "[%s] started", svc->name);
}

/**
 * @brief 停止指定 UART 端口的数据收发任务
 */
void app_uart_srv_stop(uart_port_t uart_num)
{
    uart_service_t *svc = app_uart_srv_get(uart_num);
    if (!svc || !svc->running) return;

    svc->running = false;
    vTaskDelay(pdMS_TO_TICKS(300));

    if (svc->rx_task_handle) { vTaskDelete(svc->rx_task_handle); svc->rx_task_handle = NULL; }
    if (svc->tx_task_handle) { vTaskDelete(svc->tx_task_handle); svc->tx_task_handle = NULL; }

    ESP_LOGI(TAG, "[%s] stopped", svc->name);
}

uart_service_t *app_uart_srv_get(uart_port_t uart_num)
{
    for (int i = 0; i < 2; i++) {
        if (s_services[i].uart_num == uart_num) return &s_services[i];
    }
    return NULL;
}

/**
 * @brief 向 UART 发送数据（外部调用，如 TCP 服务）
 *
 * 将数据写入 rx_ringbuf，由 uart_tx_task 取出并发送。
 */
esp_err_t app_uart_srv_send(uart_port_t uart_num, const uint8_t *data, size_t len)
{
    uart_service_t *svc = app_uart_srv_get(uart_num);
    if (!svc || !svc->running || !svc->rx_ringbuf) return ESP_ERR_INVALID_STATE;
    BaseType_t ret = xRingbufferSend(svc->rx_ringbuf, data, len, pdMS_TO_TICKS(200));
    return (ret == pdTRUE) ? ESP_OK : ESP_ERR_TIMEOUT;
}
