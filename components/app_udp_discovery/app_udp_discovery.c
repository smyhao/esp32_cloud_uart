/**
 * @file app_udp_discovery.c
 * @brief UDP 设备发现实现
 *
 * 监听 UDP 端口，当收到包含 UDP_DISCOVERY_MAGIC 的广播包时，
 * 回复设备信息（名称、IP、版本、TCP 端口等），便于客户端自动发现设备。
 */

#include "app_udp_discovery.h"
#include "app_main.h"
#include "app_wifi.h"
#include "esp_log.h"
#include "lwip/sockets.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <string.h>

static const char *TAG = "app_udp";
static volatile bool s_running = false;     /**< 运行状态标志 */
static TaskHandle_t s_task_handle = NULL;   /**< 任务句柄 */

#define UDP_DISCOVERY_MAGIC "CLOUD_UART_DISCOVER"   /**< 发现请求魔法字符串 */
#define UDP_RESPONSE_MAGIC  "CLOUD_UART_RESPONSE"   /**< 响应魔法字符串 */

/**
 * @brief UDP 发现任务
 *
 * 1. 创建 UDP 套接字并绑定到配置的端口
 * 2. 允许广播接收
 * 3. 循环接收数据包，过滤 discovery 请求
 * 4. 构造并发送响应包
 */
static void udp_task(void *arg)
{
    int sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_IP);
    if (sock < 0) {
        ESP_LOGE(TAG, "socket() failed: errno %d", errno);
        vTaskDelete(NULL);
        return;
    }

    int broadcast = 1;
    setsockopt(sock, SOL_SOCKET, SO_BROADCAST, &broadcast, sizeof(broadcast));

    struct sockaddr_in bind_addr = {
        .sin_family = AF_INET,
        .sin_port = htons(g_config.udp_port),
        .sin_addr.s_addr = htonl(INADDR_ANY),
    };

    if (bind(sock, (struct sockaddr *)&bind_addr, sizeof(bind_addr)) != 0) {
        ESP_LOGE(TAG, "bind() failed: errno %d", errno);
        close(sock);
        vTaskDelete(NULL);
        return;
    }

    ESP_LOGI(TAG, "UDP discovery listening on port %d", g_config.udp_port);

    uint8_t buf[256];
    while (s_running) {
        struct sockaddr_in src_addr;
        socklen_t addr_len = sizeof(src_addr);
        int len = recvfrom(sock, buf, sizeof(buf) - 1, 0,
                           (struct sockaddr *)&src_addr, &addr_len);
        if (len < 0) {
            if (s_running) ESP_LOGW(TAG, "recvfrom() error: errno %d", errno);
            continue;
        }

        buf[len] = '\0';
        /* 过滤非发现请求的数据包 */
        if (strncmp((char *)buf, UDP_DISCOVERY_MAGIC, strlen(UDP_DISCOVERY_MAGIC)) != 0) {
            continue;
        }

        ESP_LOGI(TAG, "Discovery request from %s:%d",
                 inet_ntoa(src_addr.sin_addr), ntohs(src_addr.sin_port));

        /* 获取当前 IP 地址 */
        char ip[16] = "0.0.0.0";
        app_wifi_get_ip(ip, sizeof(ip));

        /* 构造响应数据 */
        char resp[256];
        int resp_len = snprintf(resp, sizeof(resp),
            "%s|name=%s|ip=%s|ver=%s|tcp1=%d|tcp2=%d|online=%s",
            UDP_RESPONSE_MAGIC,
            g_config.device_name,
            ip,
            APP_FIRMWARE_VERSION,
            g_config.tcp_port_uart1,
            g_config.tcp_port_uart2,
            app_wifi_is_connected() ? "1" : "0");

        sendto(sock, resp, resp_len, 0,
               (struct sockaddr *)&src_addr, addr_len);
    }

    close(sock);
    ESP_LOGI(TAG, "UDP task exiting");
    vTaskDelete(NULL);
}

esp_err_t app_udp_discovery_init(void)
{
    return ESP_OK;
}

void app_udp_discovery_start(void)
{
    if (!g_config.udp_discovery_enable) {
        ESP_LOGI(TAG, "UDP discovery disabled");
        return;
    }
    s_running = true;
    xTaskCreate(udp_task, "udp_disc", UDP_TASK_STACK_SIZE, NULL, UDP_TASK_PRIORITY, &s_task_handle);
}

void app_udp_discovery_stop(void)
{
    s_running = false;
    if (s_task_handle) {
        vTaskDelay(pdMS_TO_TICKS(500));
        s_task_handle = NULL;
    }
}
