#include "app_config.h"

#include <string.h>

#include "esp_log.h"
#include "nvs.h"
#include "nvs_flash.h"

static const char *TAG = "app_config";
static const char *NVS_NAMESPACE = "cloud_uart";

#define SAVE_OR_RECORD(expr, first_err)                 \
    do {                                                \
        esp_err_t __err = (expr);                       \
        if ((__err != ESP_OK) && ((first_err) == ESP_OK)) { \
            (first_err) = __err;                        \
        }                                               \
    } while (0)

void app_config_set_defaults(app_config_t *cfg)
{
    if (!cfg) {
        return;
    }

    memset(cfg, 0, sizeof(*cfg));

    strlcpy(cfg->wifi_ssid, APP_DEFAULT_WIFI_SSID, sizeof(cfg->wifi_ssid));
    strlcpy(cfg->wifi_password, APP_DEFAULT_WIFI_PASSWORD, sizeof(cfg->wifi_password));
    cfg->wifi_dhcp_enable = APP_DEFAULT_WIFI_DHCP;
    strlcpy(cfg->wifi_static_ip, APP_DEFAULT_WIFI_STATIC_IP, sizeof(cfg->wifi_static_ip));
    strlcpy(cfg->wifi_gateway, APP_DEFAULT_WIFI_GATEWAY, sizeof(cfg->wifi_gateway));
    strlcpy(cfg->wifi_netmask, APP_DEFAULT_WIFI_NETMASK, sizeof(cfg->wifi_netmask));

    strlcpy(cfg->device_name, APP_DEFAULT_DEVICE_NAME, sizeof(cfg->device_name));
    strlcpy(cfg->admin_token, APP_DEFAULT_ADMIN_TOKEN, sizeof(cfg->admin_token));

    cfg->uart1_baud = APP_DEFAULT_UART1_BAUD;
    cfg->uart1_data_bits = APP_DEFAULT_UART1_DATA_BITS;
    cfg->uart1_stop_bits = APP_DEFAULT_UART1_STOP_BITS;
    cfg->uart1_parity = APP_DEFAULT_UART1_PARITY;

    cfg->uart2_baud = APP_DEFAULT_UART2_BAUD;
    cfg->uart2_data_bits = APP_DEFAULT_UART2_DATA_BITS;
    cfg->uart2_stop_bits = APP_DEFAULT_UART2_STOP_BITS;
    cfg->uart2_parity = APP_DEFAULT_UART2_PARITY;

    cfg->tcp_port_uart1 = APP_DEFAULT_TCP_PORT_UART1;
    cfg->tcp_port_uart2 = APP_DEFAULT_TCP_PORT_UART2;
    cfg->udp_port = APP_DEFAULT_UDP_PORT;
    cfg->udp_discovery_enable = APP_DEFAULT_UDP_DISCOVERY;
    cfg->target_ctrl_enable = APP_DEFAULT_TARGET_CTRL;
}

static esp_err_t read_str(nvs_handle_t h, const char *key, char *buf, size_t len)
{
    size_t required = len;
    esp_err_t err = nvs_get_str(h, key, buf, &required);
    if (err == ESP_OK) {
        return ESP_OK;
    }
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        return ESP_ERR_NOT_FOUND;
    }

    ESP_LOGE(TAG, "nvs_get_str(%s) failed: %s", key, esp_err_to_name(err));
    return err;
}

static esp_err_t write_str(nvs_handle_t h, const char *key, const char *val)
{
    esp_err_t err = nvs_set_str(h, key, val);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "nvs_set_str(%s) failed: %s", key, esp_err_to_name(err));
    }
    return err;
}

static esp_err_t read_int(nvs_handle_t h, const char *key, int *val)
{
    esp_err_t err = nvs_get_i32(h, key, (int32_t *)val);
    if (err == ESP_OK) {
        return ESP_OK;
    }
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        return ESP_ERR_NOT_FOUND;
    }

    ESP_LOGE(TAG, "nvs_get_i32(%s) failed: %s", key, esp_err_to_name(err));
    return err;
}

static esp_err_t write_int(nvs_handle_t h, const char *key, int val)
{
    esp_err_t err = nvs_set_i32(h, key, (int32_t)val);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "nvs_set_i32(%s) failed: %s", key, esp_err_to_name(err));
    }
    return err;
}

static esp_err_t read_bool(nvs_handle_t h, const char *key, bool *val)
{
    uint8_t v = 0;
    esp_err_t err = nvs_get_u8(h, key, &v);
    if (err == ESP_OK) {
        *val = (v != 0);
        return ESP_OK;
    }
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        return ESP_ERR_NOT_FOUND;
    }

    ESP_LOGE(TAG, "nvs_get_u8(%s) failed: %s", key, esp_err_to_name(err));
    return err;
}

static esp_err_t write_bool(nvs_handle_t h, const char *key, bool val)
{
    esp_err_t err = nvs_set_u8(h, key, val ? 1 : 0);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "nvs_set_u8(%s) failed: %s", key, esp_err_to_name(err));
    }
    return err;
}

esp_err_t app_config_load(app_config_t *cfg)
{
    if (!cfg) {
        return ESP_ERR_INVALID_ARG;
    }

    app_config_set_defaults(cfg);

    nvs_handle_t h;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READONLY, &h);
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        ESP_LOGW(TAG, "No saved config, using defaults");
        return ESP_OK;
    }
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "nvs_open failed: %s", esp_err_to_name(err));
        return err;
    }

    read_str(h, "wifi_ssid", cfg->wifi_ssid, sizeof(cfg->wifi_ssid));
    read_str(h, "wifi_password", cfg->wifi_password, sizeof(cfg->wifi_password));
    read_bool(h, "wifi_dhcp", &cfg->wifi_dhcp_enable);
    read_str(h, "wifi_ip", cfg->wifi_static_ip, sizeof(cfg->wifi_static_ip));
    read_str(h, "wifi_gw", cfg->wifi_gateway, sizeof(cfg->wifi_gateway));
    read_str(h, "wifi_mask", cfg->wifi_netmask, sizeof(cfg->wifi_netmask));
    read_str(h, "device_name", cfg->device_name, sizeof(cfg->device_name));
    read_str(h, "admin_token", cfg->admin_token, sizeof(cfg->admin_token));

    read_int(h, "uart1_baud", &cfg->uart1_baud);
    read_int(h, "uart1_data_bits", &cfg->uart1_data_bits);
    read_int(h, "uart1_stop_bits", &cfg->uart1_stop_bits);
    read_int(h, "uart1_parity", &cfg->uart1_parity);

    read_int(h, "uart2_baud", &cfg->uart2_baud);
    read_int(h, "uart2_data_bits", &cfg->uart2_data_bits);
    read_int(h, "uart2_stop_bits", &cfg->uart2_stop_bits);
    read_int(h, "uart2_parity", &cfg->uart2_parity);

    read_int(h, "tcp_port_uart1", &cfg->tcp_port_uart1);
    read_int(h, "tcp_port_uart2", &cfg->tcp_port_uart2);
    read_int(h, "udp_port", &cfg->udp_port);
    read_bool(h, "udp_disc", &cfg->udp_discovery_enable);
    read_bool(h, "target_ctrl", &cfg->target_ctrl_enable);

    nvs_close(h);
    ESP_LOGI(TAG, "Config loaded from NVS");
    return ESP_OK;
}

esp_err_t app_config_save(const app_config_t *cfg)
{
    if (!cfg) {
        return ESP_ERR_INVALID_ARG;
    }

    nvs_handle_t h;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &h);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "nvs_open for write failed: %s", esp_err_to_name(err));
        return err;
    }

    esp_err_t first_err = ESP_OK;

    SAVE_OR_RECORD(write_str(h, "wifi_ssid", cfg->wifi_ssid), first_err);
    SAVE_OR_RECORD(write_str(h, "wifi_password", cfg->wifi_password), first_err);
    SAVE_OR_RECORD(write_bool(h, "wifi_dhcp", cfg->wifi_dhcp_enable), first_err);
    SAVE_OR_RECORD(write_str(h, "wifi_ip", cfg->wifi_static_ip), first_err);
    SAVE_OR_RECORD(write_str(h, "wifi_gw", cfg->wifi_gateway), first_err);
    SAVE_OR_RECORD(write_str(h, "wifi_mask", cfg->wifi_netmask), first_err);
    SAVE_OR_RECORD(write_str(h, "device_name", cfg->device_name), first_err);
    SAVE_OR_RECORD(write_str(h, "admin_token", cfg->admin_token), first_err);

    SAVE_OR_RECORD(write_int(h, "uart1_baud", cfg->uart1_baud), first_err);
    SAVE_OR_RECORD(write_int(h, "uart1_data_bits", cfg->uart1_data_bits), first_err);
    SAVE_OR_RECORD(write_int(h, "uart1_stop_bits", cfg->uart1_stop_bits), first_err);
    SAVE_OR_RECORD(write_int(h, "uart1_parity", cfg->uart1_parity), first_err);

    SAVE_OR_RECORD(write_int(h, "uart2_baud", cfg->uart2_baud), first_err);
    SAVE_OR_RECORD(write_int(h, "uart2_data_bits", cfg->uart2_data_bits), first_err);
    SAVE_OR_RECORD(write_int(h, "uart2_stop_bits", cfg->uart2_stop_bits), first_err);
    SAVE_OR_RECORD(write_int(h, "uart2_parity", cfg->uart2_parity), first_err);

    SAVE_OR_RECORD(write_int(h, "tcp_port_uart1", cfg->tcp_port_uart1), first_err);
    SAVE_OR_RECORD(write_int(h, "tcp_port_uart2", cfg->tcp_port_uart2), first_err);
    SAVE_OR_RECORD(write_int(h, "udp_port", cfg->udp_port), first_err);
    SAVE_OR_RECORD(write_bool(h, "udp_disc", cfg->udp_discovery_enable), first_err);
    SAVE_OR_RECORD(write_bool(h, "target_ctrl", cfg->target_ctrl_enable), first_err);

    if (first_err != ESP_OK) {
        ESP_LOGE(TAG, "Config save aborted before commit: %s", esp_err_to_name(first_err));
        nvs_close(h);
        return first_err;
    }

    err = nvs_commit(h);
    nvs_close(h);

    if (err == ESP_OK) {
        ESP_LOGI(TAG, "Config saved to NVS");
    } else {
        ESP_LOGE(TAG, "nvs_commit failed: %s", esp_err_to_name(err));
    }

    return err;
}

esp_err_t app_config_reset(void)
{
    nvs_handle_t h;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &h);
    if (err != ESP_OK) {
        return err;
    }

    err = nvs_erase_all(h);
    if (err != ESP_OK) {
        nvs_close(h);
        return err;
    }

    err = nvs_commit(h);
    nvs_close(h);
    ESP_LOGW(TAG, "Factory reset: all config erased");
    return err;
}
