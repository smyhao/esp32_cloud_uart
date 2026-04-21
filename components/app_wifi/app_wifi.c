/**
 * @file app_wifi.c
 * @brief WiFi STA 模式实现
 *
 * 实现 WiFi  station 模式的完整生命周期管理：
 * - 初始化 TCP/IP 协议栈和 WiFi 驱动
 * - 注册事件处理器处理连接状态变化
 * - 支持自动重连（带指数退避）
 * - 支持 DHCP 和静态 IP 配置
 */

#include "app_wifi.h"
#include "app_main.h"
#include "esp_wifi.h"
#include "esp_netif.h"
#include "esp_event.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include <string.h>

static const char *TAG = "app_wifi";

static EventGroupHandle_t s_wifi_evt_group;     /**< WiFi 事件组，用于同步连接结果 */
static bool s_connected = false;                /**< 当前连接状态 */
static int s_retry_count = 0;                   /**< 当前重连次数 */
static esp_netif_t *s_sta_netif = NULL;         /**< STA 网络接口句柄 */

#define WIFI_CONNECTED_BIT  BIT0    /**< 连接成功事件位 */
#define WIFI_FAIL_BIT       BIT1    /**< 连接失败事件位 */

/**
 * @brief WiFi 事件处理回调
 *
 * 处理以下事件：
 * - STA_START: 开始连接
 * - STA_DISCONNECTED: 断开时自动重连（带退避）
 * - GOT_IP: 获取 IP 后设置连接标志
 */
static void wifi_event_handler(void *arg, esp_event_base_t evt_base,
                               int32_t evt_id, void *evt_data)
{
    if (evt_base == WIFI_EVENT && evt_id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (evt_base == WIFI_EVENT && evt_id == WIFI_EVENT_STA_DISCONNECTED) {
        s_connected = false;
        if (s_retry_count < MAX_WIFI_RECONNECT_RETRIES) {
            /* 指数退避重连：每次延迟增加，最大 60 秒 */
            int delay_ms = WIFI_RECONNECT_DELAY_MS * (s_retry_count + 1);
            if (delay_ms > 60000) delay_ms = 60000;
            ESP_LOGW(TAG, "WiFi disconnected, retry %d in %d ms", s_retry_count, delay_ms);
            vTaskDelay(pdMS_TO_TICKS(delay_ms));
            esp_wifi_connect();
            s_retry_count++;
        } else {
            ESP_LOGE(TAG, "WiFi connect failed after %d retries", MAX_WIFI_RECONNECT_RETRIES);
            xEventGroupSetBits(s_wifi_evt_group, WIFI_FAIL_BIT);
        }
    } else if (evt_base == IP_EVENT && evt_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *event = (ip_event_got_ip_t *)evt_data;
        ESP_LOGI(TAG, "Got IP: " IPSTR, IP2STR(&event->ip_info.ip));
        s_connected = true;
        s_retry_count = 0;
        xEventGroupSetBits(s_wifi_evt_group, WIFI_CONNECTED_BIT);
    }
}

/**
 * @brief 初始化 WiFi 模块
 *
 * 1. 创建事件组
 * 2. 初始化 TCP/IP 协议栈和默认事件循环
 * 3. 创建默认 WiFi STA 接口
 * 4. 初始化 WiFi 驱动并注册事件处理器
 */
esp_err_t app_wifi_init(void)
{
    s_wifi_evt_group = xEventGroupCreate();

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    s_sta_netif = esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    esp_event_handler_instance_t inst_wifi, inst_ip;
    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID,
                                                        &wifi_event_handler, NULL, &inst_wifi));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP,
                                                        &wifi_event_handler, NULL, &inst_ip));

    ESP_LOGI(TAG, "WiFi initialized");
    return ESP_OK;
}

/**
 * @brief 连接 WiFi
 *
 * 使用全局配置 g_config 中的 SSID 和密码进行连接。
 * 若配置了静态 IP，则在启动前关闭 DHCP 并设置 IP 信息。
 * 阻塞等待连接结果（成功或失败）。
 */
esp_err_t app_wifi_connect(void)
{
    app_config_t *c = &g_config;

    if (strlen(c->wifi_ssid) == 0) {
        ESP_LOGE(TAG, "No SSID configured");
        return ESP_ERR_INVALID_STATE;
    }

    wifi_config_t wifi_cfg = {};
    strlcpy((char *)wifi_cfg.sta.ssid, c->wifi_ssid, sizeof(wifi_cfg.sta.ssid));
    strlcpy((char *)wifi_cfg.sta.password, c->wifi_password, sizeof(wifi_cfg.sta.password));
    wifi_cfg.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_cfg));

    /* 静态 IP 配置 */
    if (!c->wifi_dhcp_enable) {
        esp_netif_dhcpc_stop(s_sta_netif);
        esp_netif_ip_info_t ip_info = {};
        esp_netif_str_to_ip4(c->wifi_static_ip, &ip_info.ip);
        esp_netif_str_to_ip4(c->wifi_gateway, &ip_info.gw);
        esp_netif_str_to_ip4(c->wifi_netmask, &ip_info.netmask);
        esp_netif_set_ip_info(s_sta_netif, &ip_info);
        ESP_LOGI(TAG, "Static IP configured: %s", c->wifi_static_ip);
    }

    ESP_ERROR_CHECK(esp_wifi_start());
    ESP_LOGI(TAG, "WiFi connecting to SSID: %s", c->wifi_ssid);

    /* 阻塞等待连接结果 */
    EventBits_t bits = xEventGroupWaitBits(s_wifi_evt_group,
                                           WIFI_CONNECTED_BIT | WIFI_FAIL_BIT,
                                           pdFALSE, pdFALSE,
                                           portMAX_DELAY);

    if (bits & WIFI_CONNECTED_BIT) {
        ESP_LOGI(TAG, "Connected to AP");
        return ESP_OK;
    }

    ESP_LOGE(TAG, "Failed to connect to AP");
    return ESP_FAIL;
}

void app_wifi_disconnect(void)
{
    s_connected = false;
    esp_wifi_disconnect();
}

bool app_wifi_is_connected(void)
{
    return s_connected;
}

esp_err_t app_wifi_get_ip(char *ip_buf, size_t len)
{
    if (!s_sta_netif || !s_connected) return ESP_ERR_INVALID_STATE;
    esp_netif_ip_info_t ip_info;
    if (esp_netif_get_ip_info(s_sta_netif, &ip_info) != ESP_OK) return ESP_FAIL;
    snprintf(ip_buf, len, IPSTR, IP2STR(&ip_info.ip));
    return ESP_OK;
}
