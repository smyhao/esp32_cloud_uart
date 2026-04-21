#include "app_wifi.h"

#include <stdio.h>
#include <string.h>

#include "app_main.h"
#include "app_status_led.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"

static const char *TAG = "app_wifi";

static EventGroupHandle_t s_wifi_evt_group = NULL;
static bool s_connected = false;
static int s_retry_count = 0;
static esp_netif_t *s_sta_netif = NULL;
static esp_timer_handle_t s_reconnect_timer = NULL;
static esp_event_handler_instance_t s_wifi_handler = NULL;
static esp_event_handler_instance_t s_ip_handler = NULL;
static bool s_wifi_started = false;
static bool s_wifi_inited = false;

#define WIFI_CONNECTED_BIT BIT0
#define WIFI_FAIL_BIT      BIT1

static void reconnect_timer_cb(void *arg)
{
    if (s_connected) {
        return;
    }

    esp_err_t err = esp_wifi_connect();
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Deferred reconnect failed: %s", esp_err_to_name(err));
    }
}

static void wifi_event_handler(void *arg, esp_event_base_t evt_base, int32_t evt_id, void *evt_data)
{
    if (evt_base == WIFI_EVENT && evt_id == WIFI_EVENT_STA_START) {
        xEventGroupClearBits(s_wifi_evt_group, WIFI_FAIL_BIT);
        app_status_led_set(APP_LED_STATUS_WIFI_DISCONNECTED);
        esp_wifi_connect();
        return;
    }

    if (evt_base == WIFI_EVENT && evt_id == WIFI_EVENT_STA_DISCONNECTED) {
        wifi_event_sta_disconnected_t *event = (wifi_event_sta_disconnected_t *)evt_data;
        s_connected = false;
        xEventGroupClearBits(s_wifi_evt_group, WIFI_CONNECTED_BIT);
        app_status_led_set(APP_LED_STATUS_WIFI_DISCONNECTED);

        if (s_retry_count < MAX_WIFI_RECONNECT_RETRIES) {
            int delay_ms = WIFI_RECONNECT_DELAY_MS * (s_retry_count + 1);
            if (delay_ms > 60000) {
                delay_ms = 60000;
            }

            ESP_LOGW(TAG, "WiFi disconnected, reason=%d, retry %d in %d ms",
                     event ? event->reason : -1, s_retry_count, delay_ms);
            s_retry_count++;

            if (s_reconnect_timer) {
                esp_timer_stop(s_reconnect_timer);
                esp_timer_start_once(s_reconnect_timer, delay_ms * 1000ULL);
            }
        } else {
            ESP_LOGE(TAG, "WiFi connect failed after %d retries", MAX_WIFI_RECONNECT_RETRIES);
            xEventGroupSetBits(s_wifi_evt_group, WIFI_FAIL_BIT);
        }
        return;
    }

    if (evt_base == IP_EVENT && evt_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *event = (ip_event_got_ip_t *)evt_data;
        ESP_LOGI(TAG, "Got IP: " IPSTR, IP2STR(&event->ip_info.ip));
        s_connected = true;
        s_retry_count = 0;
        if (s_reconnect_timer) {
            esp_timer_stop(s_reconnect_timer);
        }
        xEventGroupClearBits(s_wifi_evt_group, WIFI_FAIL_BIT);
        xEventGroupSetBits(s_wifi_evt_group, WIFI_CONNECTED_BIT);
        app_status_led_set(APP_LED_STATUS_WIFI_CONNECTED);
    }
}

esp_err_t app_wifi_init(void)
{
    if (s_wifi_inited) {
        return ESP_OK;
    }

    s_wifi_evt_group = xEventGroupCreate();
    if (!s_wifi_evt_group) {
        return ESP_ERR_NO_MEM;
    }

    esp_err_t err = esp_netif_init();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        return err;
    }

    err = esp_event_loop_create_default();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        return err;
    }

    if (!s_sta_netif) {
        s_sta_netif = esp_netif_create_default_wifi_sta();
        if (!s_sta_netif) {
            return ESP_FAIL;
        }
    }

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    err = esp_wifi_init(&cfg);
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        return err;
    }

    err = esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID,
                                              &wifi_event_handler, NULL, &s_wifi_handler);
    if (err != ESP_OK) {
        return err;
    }

    err = esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP,
                                              &wifi_event_handler, NULL, &s_ip_handler);
    if (err != ESP_OK) {
        return err;
    }

    const esp_timer_create_args_t timer_args = {
        .callback = reconnect_timer_cb,
        .name = "wifi_retry",
        .dispatch_method = ESP_TIMER_TASK,
    };
    err = esp_timer_create(&timer_args, &s_reconnect_timer);
    if (err != ESP_OK) {
        return err;
    }

    s_wifi_inited = true;
    ESP_LOGI(TAG, "WiFi initialized");
    return ESP_OK;
}

esp_err_t app_wifi_connect(void)
{
    app_config_t *c = &g_config;
    wifi_config_t wifi_cfg = {0};

    if (strlen(c->wifi_ssid) == 0) {
        ESP_LOGE(TAG, "No SSID configured");
        app_status_led_set(APP_LED_STATUS_WIFI_DISCONNECTED);
        return ESP_ERR_INVALID_STATE;
    }

    xEventGroupClearBits(s_wifi_evt_group, WIFI_CONNECTED_BIT | WIFI_FAIL_BIT);
    s_connected = false;
    s_retry_count = 0;
    app_status_led_set(APP_LED_STATUS_WIFI_DISCONNECTED);

    strlcpy((char *)wifi_cfg.sta.ssid, c->wifi_ssid, sizeof(wifi_cfg.sta.ssid));
    strlcpy((char *)wifi_cfg.sta.password, c->wifi_password, sizeof(wifi_cfg.sta.password));
    wifi_cfg.sta.threshold.authmode = WIFI_AUTH_OPEN;

    esp_err_t err = esp_wifi_set_mode(WIFI_MODE_STA);
    if (err != ESP_OK) {
        return err;
    }

    err = esp_wifi_set_config(WIFI_IF_STA, &wifi_cfg);
    if (err != ESP_OK) {
        return err;
    }

    if (!c->wifi_dhcp_enable) {
        err = esp_netif_dhcpc_stop(s_sta_netif);
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "Stopping DHCP client returned: %s", esp_err_to_name(err));
        }

        esp_netif_ip_info_t ip_info = {0};
        esp_netif_str_to_ip4(c->wifi_static_ip, &ip_info.ip);
        esp_netif_str_to_ip4(c->wifi_gateway, &ip_info.gw);
        esp_netif_str_to_ip4(c->wifi_netmask, &ip_info.netmask);

        err = esp_netif_set_ip_info(s_sta_netif, &ip_info);
        if (err != ESP_OK) {
            return err;
        }
        ESP_LOGI(TAG, "Static IP configured: %s", c->wifi_static_ip);
    } else {
        err = esp_netif_dhcpc_start(s_sta_netif);
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "Starting DHCP client returned: %s", esp_err_to_name(err));
        }
    }

    if (!s_wifi_started) {
        err = esp_wifi_start();
        if (err != ESP_OK) {
            return err;
        }
        s_wifi_started = true;
    } else {
        err = esp_wifi_connect();
        if (err != ESP_OK) {
            return err;
        }
    }

    ESP_LOGI(TAG, "WiFi connecting to SSID: %s", c->wifi_ssid);

    EventBits_t bits = xEventGroupWaitBits(
        s_wifi_evt_group,
        WIFI_CONNECTED_BIT | WIFI_FAIL_BIT,
        pdFALSE,
        pdFALSE,
        pdMS_TO_TICKS(WIFI_CONNECT_TIMEOUT_MS));

    if ((bits & (WIFI_CONNECTED_BIT | WIFI_FAIL_BIT)) == 0) {
        ESP_LOGE(TAG, "Timed out waiting for WiFi connection");
        app_status_led_set(APP_LED_STATUS_WIFI_DISCONNECTED);
        return ESP_ERR_TIMEOUT;
    }

    if (bits & WIFI_CONNECTED_BIT) {
        ESP_LOGI(TAG, "Connected to AP");
        return ESP_OK;
    }

    ESP_LOGE(TAG, "Failed to connect to AP");
    app_status_led_set(APP_LED_STATUS_WIFI_DISCONNECTED);
    return ESP_FAIL;
}

void app_wifi_disconnect(void)
{
    s_connected = false;
    xEventGroupClearBits(s_wifi_evt_group, WIFI_CONNECTED_BIT | WIFI_FAIL_BIT);
    if (s_reconnect_timer) {
        esp_timer_stop(s_reconnect_timer);
    }
    app_status_led_set(APP_LED_STATUS_WIFI_DISCONNECTED);
    esp_wifi_disconnect();
}

bool app_wifi_is_connected(void)
{
    return s_connected;
}

esp_err_t app_wifi_get_ip(char *ip_buf, size_t len)
{
    esp_netif_ip_info_t ip_info;

    if (!s_sta_netif || !s_connected) {
        return ESP_ERR_INVALID_STATE;
    }

    if (esp_netif_get_ip_info(s_sta_netif, &ip_info) != ESP_OK) {
        return ESP_FAIL;
    }

    snprintf(ip_buf, len, IPSTR, IP2STR(&ip_info.ip));
    return ESP_OK;
}
