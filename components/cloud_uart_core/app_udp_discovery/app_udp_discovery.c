#include "app_udp_discovery.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>

#include "app_main.h"
#include "app_wifi.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lwip/inet.h"
#include "lwip/sockets.h"

static const char *TAG = "app_udp";
static volatile bool s_running = false;
static TaskHandle_t s_task_handle = NULL;
static int s_sock = -1;

#define UDP_DISCOVERY_MAGIC "CLOUD_UART_DISCOVER"
#define UDP_RESPONSE_MAGIC "CLOUD_UART_RESPONSE"

static void udp_task(void *arg)
{
    int sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_IP);
    if (sock < 0) {
        ESP_LOGE(TAG, "socket() failed: errno %d", errno);
        s_task_handle = NULL;
        vTaskDelete(NULL);
        return;
    }

    s_sock = sock;

    int broadcast = 1;
    struct timeval recv_timeout = { .tv_sec = 0, .tv_usec = 500000 };
    setsockopt(sock, SOL_SOCKET, SO_BROADCAST, &broadcast, sizeof(broadcast));
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &recv_timeout, sizeof(recv_timeout));

    struct sockaddr_in bind_addr = {
        .sin_family = AF_INET,
        .sin_port = htons(g_config.udp_port),
        .sin_addr.s_addr = htonl(INADDR_ANY),
    };

    if (bind(sock, (struct sockaddr *)&bind_addr, sizeof(bind_addr)) != 0) {
        ESP_LOGE(TAG, "bind() failed: errno %d", errno);
        close(sock);
        s_sock = -1;
        s_task_handle = NULL;
        vTaskDelete(NULL);
        return;
    }

    ESP_LOGI(TAG, "UDP discovery listening on port %d", g_config.udp_port);

    uint8_t buf[256];
    while (s_running) {
        struct sockaddr_in src_addr;
        socklen_t addr_len = sizeof(src_addr);
        int len = recvfrom(sock, buf, sizeof(buf) - 1, 0, (struct sockaddr *)&src_addr, &addr_len);
        if (len < 0) {
            if (!s_running) {
                break;
            }
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                continue;
            }
            ESP_LOGW(TAG, "recvfrom() error: errno %d", errno);
            continue;
        }

        buf[len] = '\0';
        if (strncmp((char *)buf, UDP_DISCOVERY_MAGIC, strlen(UDP_DISCOVERY_MAGIC)) != 0) {
            continue;
        }

        ESP_LOGI(TAG, "Discovery request from %s:%d",
                 inet_ntoa(src_addr.sin_addr), ntohs(src_addr.sin_port));

        char ip[16] = "0.0.0.0";
        app_wifi_get_ip(ip, sizeof(ip));

        char resp[256];
        int resp_len = snprintf(
            resp,
            sizeof(resp),
            "%s|name=%s|ip=%s|ver=%s|tcp1=%d|tcp2=%d|online=%s",
            UDP_RESPONSE_MAGIC,
            g_config.device_name,
            ip,
            APP_FIRMWARE_VERSION,
            g_config.tcp_port_uart1,
            g_config.tcp_port_uart2,
            app_wifi_is_connected() ? "1" : "0");

        sendto(sock, resp, resp_len, 0, (struct sockaddr *)&src_addr, addr_len);
    }

    close(sock);
    s_sock = -1;
    s_task_handle = NULL;
    ESP_LOGI(TAG, "UDP task exiting");
    vTaskDelete(NULL);
}

esp_err_t app_udp_discovery_init(void)
{
    return ESP_OK;
}

void app_udp_discovery_start(void)
{
    if (s_running) {
        return;
    }

    if (!g_config.udp_discovery_enable) {
        ESP_LOGI(TAG, "UDP discovery disabled");
        return;
    }

    s_running = true;
    if (xTaskCreate(udp_task, "udp_disc", UDP_TASK_STACK_SIZE, NULL, UDP_TASK_PRIORITY, &s_task_handle) != pdPASS) {
        s_running = false;
        s_task_handle = NULL;
        ESP_LOGE(TAG, "Failed to create UDP discovery task");
    }
}

void app_udp_discovery_stop(void)
{
    s_running = false;
    for (int i = 0; i < 10 && s_task_handle; i++) {
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}
