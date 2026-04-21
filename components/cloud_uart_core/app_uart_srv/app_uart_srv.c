#include "app_uart_srv.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app_main.h"
#include "driver/gpio.h"
#include "driver/uart.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "app_uart_srv";

static uart_service_t s_services[2];

static uart_word_length_t to_word_length(int bits)
{
    switch (bits) {
        case 5:
            return UART_DATA_5_BITS;
        case 6:
            return UART_DATA_6_BITS;
        case 7:
            return UART_DATA_7_BITS;
        default:
            return UART_DATA_8_BITS;
    }
}

static uart_stop_bits_t to_stop_bits(int bits)
{
    return (bits == 2) ? UART_STOP_BITS_2 : UART_STOP_BITS_1;
}

static uart_parity_t to_parity(int parity)
{
    switch (parity) {
        case 1:
            return UART_PARITY_ODD;
        case 2:
            return UART_PARITY_EVEN;
        default:
            return UART_PARITY_DISABLE;
    }
}

static void uart_rx_task(void *arg)
{
    uart_service_t *svc = (uart_service_t *)arg;
    uint8_t *buf = malloc(UART_RD_BUF_SIZE);

    if (!buf) {
        ESP_LOGE(TAG, "[%s] Failed to alloc RX buf", svc->name);
        svc->rx_task_handle = NULL;
        vTaskDelete(NULL);
        return;
    }

    ESP_LOGI(TAG, "[%s] RX task started", svc->name);

    while (svc->running) {
        int len = uart_read_bytes(svc->uart_num, buf, UART_RD_BUF_SIZE, pdMS_TO_TICKS(100));
        if (len > 0 && svc->tx_ringbuf) {
            if (xRingbufferSend(svc->tx_ringbuf, buf, (size_t)len, pdMS_TO_TICKS(100)) != pdTRUE) {
                ESP_LOGW(TAG, "[%s] TX ringbuf full, %d bytes dropped", svc->name, len);
            }
        }
    }

    free(buf);
    svc->rx_task_handle = NULL;
    vTaskDelete(NULL);
}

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

    svc->tx_task_handle = NULL;
    vTaskDelete(NULL);
}

static void init_service(uart_service_t *svc, uart_port_t port, int tx, int rx,
                         int baud, int db, int sb, int parity, int tcp_port, const char *name)
{
    svc->uart_num = port;
    svc->tx_pin = tx;
    svc->rx_pin = rx;
    svc->baud = baud;
    svc->data_bits = db;
    svc->stop_bits = sb;
    svc->parity = parity;
    svc->tcp_port = tcp_port;
    svc->tx_ringbuf = NULL;
    svc->rx_ringbuf = NULL;
    svc->uart_evt_queue = NULL;
    svc->rx_task_handle = NULL;
    svc->tx_task_handle = NULL;
    svc->name = name;
    svc->running = false;
}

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

uart_service_t *app_uart_srv_get(uart_port_t uart_num)
{
    for (int i = 0; i < 2; i++) {
        if (s_services[i].uart_num == uart_num) {
            return &s_services[i];
        }
    }
    return NULL;
}

void app_uart_srv_start(uart_port_t uart_num)
{
    uart_service_t *svc = app_uart_srv_get(uart_num);
    if (!svc || svc->running) {
        return;
    }

    svc->running = true;

    char name[16];
    snprintf(name, sizeof(name), "u%d_rx", uart_num);
    if (xTaskCreate(uart_rx_task, name, UART_SRV_TASK_STACK, svc,
                    UART_SRV_TASK_PRIORITY, &svc->rx_task_handle) != pdPASS) {
        svc->running = false;
        ESP_LOGE(TAG, "[%s] failed to create RX task", svc->name);
        return;
    }

    snprintf(name, sizeof(name), "u%d_tx", uart_num);
    if (xTaskCreate(uart_tx_task, name, UART_SRV_TASK_STACK, svc,
                    UART_SRV_TASK_PRIORITY, &svc->tx_task_handle) != pdPASS) {
        svc->running = false;
        ESP_LOGE(TAG, "[%s] failed to create TX task", svc->name);
        return;
    }

    ESP_LOGI(TAG, "[%s] started", svc->name);
}

void app_uart_srv_stop(uart_port_t uart_num)
{
    uart_service_t *svc = app_uart_srv_get(uart_num);
    if (!svc || !svc->running) {
        return;
    }

    svc->running = false;
    for (int i = 0; i < 10 && (svc->rx_task_handle || svc->tx_task_handle); i++) {
        vTaskDelay(pdMS_TO_TICKS(50));
    }

    if (svc->rx_task_handle || svc->tx_task_handle) {
        ESP_LOGW(TAG, "[%s] tasks are still shutting down", svc->name);
    }

    ESP_LOGI(TAG, "[%s] stopped", svc->name);
}

esp_err_t app_uart_srv_send(uart_port_t uart_num, const uint8_t *data, size_t len)
{
    uart_service_t *svc = app_uart_srv_get(uart_num);
    if (len == 0) {
        return ESP_OK;
    }
    if (!svc || !svc->running || !svc->rx_ringbuf) {
        return ESP_ERR_INVALID_STATE;
    }

    return (xRingbufferSend(svc->rx_ringbuf, data, len, pdMS_TO_TICKS(200)) == pdTRUE)
               ? ESP_OK
               : ESP_ERR_TIMEOUT;
}
