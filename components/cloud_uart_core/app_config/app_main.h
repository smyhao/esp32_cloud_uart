#pragma once

#include "app_config.h"
#include "esp_err.h"

#define UART1_TX_PIN 4
#define UART1_RX_PIN 5
#define UART2_TX_PIN 6
#define UART2_RX_PIN 7

#define TARGET_RESET_PIN 12
#define TARGET_BOOT_PIN 13

#define UART_BUF_SIZE 2048
#define UART_RD_BUF_SIZE 2048
#define TCP_RECV_BUF_SIZE 2048

#define MAX_WIFI_RECONNECT_RETRIES 10
#define WIFI_RECONNECT_DELAY_MS 5000
#define WIFI_CONNECT_TIMEOUT_MS 30000

#define CLI_TASK_STACK_SIZE 4096
#define CLI_TASK_PRIORITY 3

#define UART_SRV_TASK_STACK 4096
#define UART_SRV_TASK_PRIORITY 5

#define TCP_SRV_TASK_STACK 4096
#define TCP_SRV_TASK_PRIORITY 5

#define UDP_TASK_STACK_SIZE 5120
#define UDP_TASK_PRIORITY 3

extern app_config_t g_config;
