/**
 * @file app_config.c
 * @brief 配置管理实现
 *
 * 基于 ESP-IDF NVS（Non-Volatile Storage）实现配置的持久化存储。
 * 支持字符串、整数、布尔值三种数据类型的读写。
 */

#include "app_config.h"
#include <string.h>
#include "nvs_flash.h"
#include "nvs.h"
#include "esp_log.h"

static const char *TAG = "app_config";
static const char *NVS_NAMESPACE = "cloud_uart";    /**< NVS 命名空间 */

/**
 * @brief 将配置结构体填充为默认值
 */
void app_config_set_defaults(app_config_t *cfg)
{
    if (!cfg) return;
    memset(cfg, 0, sizeof(*cfg));

    strlcpy(cfg->wifi_ssid, APP_DEFAULT_WIFI_SSID, sizeof(cfg->wifi_ssid));
    strlcpy(cfg->wifi_password, APP_DEFAULT_WIFI_PASSWORD, sizeof(cfg->wifi_password));
    cfg->wifi_dhcp_enable = APP_DEFAULT_WIFI_DHCP;
    strlcpy(cfg->wifi_static_ip, APP_DEFAULT_WIFI_STATIC_IP, sizeof(cfg->wifi_static_ip));
    strlcpy(cfg->wifi_gateway, APP_DEFAULT_WIFI_GATEWAY, sizeof(cfg->wifi_gateway));
    strlcpy(cfg->wifi_netmask, APP_DEFAULT_WIFI_NETMASK, sizeof(cfg->wifi_netmask));

    strlcpy(cfg->device_name, APP_DEFAULT_DEVICE_NAME, sizeof(cfg->device_name));
    strlcpy(cfg->admin_token, APP_DEFAULT_ADMIN_TOKEN, sizeof(cfg->admin_token));

    cfg->uart1_baud       = APP_DEFAULT_UART1_BAUD;
    cfg->uart1_data_bits  = APP_DEFAULT_UART1_DATA_BITS;
    cfg->uart1_stop_bits  = APP_DEFAULT_UART1_STOP_BITS;
    cfg->uart1_parity     = APP_DEFAULT_UART1_PARITY;

    cfg->uart2_baud       = APP_DEFAULT_UART2_BAUD;
    cfg->uart2_data_bits  = APP_DEFAULT_UART2_DATA_BITS;
    cfg->uart2_stop_bits  = APP_DEFAULT_UART2_STOP_BITS;
    cfg->uart2_parity     = APP_DEFAULT_UART2_PARITY;

    cfg->tcp_port_uart1      = APP_DEFAULT_TCP_PORT_UART1;
    cfg->tcp_port_uart2      = APP_DEFAULT_TCP_PORT_UART2;
    cfg->udp_port            = APP_DEFAULT_UDP_PORT;
    cfg->udp_discovery_enable = APP_DEFAULT_UDP_DISCOVERY;
    cfg->target_ctrl_enable  = APP_DEFAULT_TARGET_CTRL;
}

/* ========== NVS 辅助读写函数 ========== */

/**
 * @brief 从 NVS 读取字符串
 * @param h NVS 句柄
 * @param key 键名
 * @param buf 输出缓冲区
 * @param len 缓冲区大小
 * @return ESP_OK 成功，ESP_ERR_NOT_FOUND 键不存在，其他为错误码
 */
static esp_err_t read_str(nvs_handle_t h, const char *key, char *buf, size_t len)
{
    size_t required = len;
    esp_err_t err = nvs_get_str(h, key, buf, &required);
    if (err == ESP_OK) return ESP_OK;
    if (err == ESP_ERR_NVS_NOT_FOUND) return ESP_ERR_NOT_FOUND;
    ESP_LOGE(TAG, "nvs_get_str(%s) failed: %s", key, esp_err_to_name(err));
    return err;
}

/**
 * @brief 向 NVS 写入字符串
 */
static esp_err_t write_str(nvs_handle_t h, const char *key, const char *val)
{
    esp_err_t err = nvs_set_str(h, key, val);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "nvs_set_str(%s) failed: %s", key, esp_err_to_name(err));
    }
    return err;
}

/**
 * @brief 从 NVS 读取 32 位整数
 */
static esp_err_t read_int(nvs_handle_t h, const char *key, int *val)
{
    esp_err_t err = nvs_get_i32(h, key, (int32_t *)val);
    if (err == ESP_OK) return ESP_OK;
    if (err == ESP_ERR_NVS_NOT_FOUND) return ESP_ERR_NOT_FOUND;
    ESP_LOGE(TAG, "nvs_get_i32(%s) failed: %s", key, esp_err_to_name(err));
    return err;
}

/**
 * @brief 向 NVS 写入 32 位整数
 */
static esp_err_t write_int(nvs_handle_t h, const char *key, int val)
{
    esp_err_t err = nvs_set_i32(h, key, (int32_t)val);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "nvs_set_i32(%s) failed: %s", key, esp_err_to_name(err));
    }
    return err;
}

/**
 * @brief 从 NVS 读取布尔值（以 u8 存储）
 */
static esp_err_t read_bool(nvs_handle_t h, const char *key, bool *val)
{
    uint8_t v = 0;
    esp_err_t err = nvs_get_u8(h, key, &v);
    if (err == ESP_OK) { *val = (v != 0); return ESP_OK; }
    if (err == ESP_ERR_NVS_NOT_FOUND) return ESP_ERR_NOT_FOUND;
    return err;
}

/**
 * @brief 向 NVS 写入布尔值（以 u8 存储）
 */
static esp_err_t write_bool(nvs_handle_t h, const char *key, bool val)
{
    return nvs_set_u8(h, key, val ? 1 : 0);
}

/* ========== 配置加载与保存 ========== */

/**
 * @brief 从 NVS 加载配置
 *
 * 先填充默认值，然后尝试从 NVS 读取覆盖。
 * 若 NVS 中无保存的配置，则保留默认值并返回 ESP_OK。
 */
esp_err_t app_config_load(app_config_t *cfg)
{
    if (!cfg) return ESP_ERR_INVALID_ARG;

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

    /* WiFi 配置 */
    read_str(h, "wifi_ssid",      cfg->wifi_ssid,      sizeof(cfg->wifi_ssid));
    read_str(h, "wifi_password",  cfg->wifi_password,  sizeof(cfg->wifi_password));
    read_bool(h, "wifi_dhcp",     &cfg->wifi_dhcp_enable);
    read_str(h, "wifi_ip",        cfg->wifi_static_ip, sizeof(cfg->wifi_static_ip));
    read_str(h, "wifi_gw",        cfg->wifi_gateway,   sizeof(cfg->wifi_gateway));
    read_str(h, "wifi_mask",      cfg->wifi_netmask,   sizeof(cfg->wifi_netmask));
    read_str(h, "device_name",    cfg->device_name,    sizeof(cfg->device_name));
    read_str(h, "admin_token",    cfg->admin_token,    sizeof(cfg->admin_token));

    /* UART 配置 */
    read_int(h, "uart1_baud",      &cfg->uart1_baud);
    read_int(h, "uart1_data_bits", &cfg->uart1_data_bits);
    read_int(h, "uart1_stop_bits", &cfg->uart1_stop_bits);
    read_int(h, "uart1_parity",    &cfg->uart1_parity);

    read_int(h, "uart2_baud",      &cfg->uart2_baud);
    read_int(h, "uart2_data_bits", &cfg->uart2_data_bits);
    read_int(h, "uart2_stop_bits", &cfg->uart2_stop_bits);
    read_int(h, "uart2_parity",    &cfg->uart2_parity);

    /* 网络服务配置 */
    read_int(h,  "tcp_port_uart1", &cfg->tcp_port_uart1);
    read_int(h,  "tcp_port_uart2", &cfg->tcp_port_uart2);
    read_int(h,  "udp_port",       &cfg->udp_port);
    read_bool(h, "udp_disc",       &cfg->udp_discovery_enable);
    read_bool(h, "target_ctrl",    &cfg->target_ctrl_enable);

    nvs_close(h);
    ESP_LOGI(TAG, "Config loaded from NVS");
    return ESP_OK;
}

/**
 * @brief 保存配置到 NVS
 *
 * 以读写模式打开 NVS，写入所有配置项后提交。
 */
esp_err_t app_config_save(const app_config_t *cfg)
{
    if (!cfg) return ESP_ERR_INVALID_ARG;

    nvs_handle_t h;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &h);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "nvs_open for write failed: %s", esp_err_to_name(err));
        return err;
    }

    /* WiFi 配置 */
    write_str(h, "wifi_ssid",      cfg->wifi_ssid);
    write_str(h, "wifi_password",  cfg->wifi_password);
    write_bool(h, "wifi_dhcp",     cfg->wifi_dhcp_enable);
    write_str(h, "wifi_ip",        cfg->wifi_static_ip);
    write_str(h, "wifi_gw",        cfg->wifi_gateway);
    write_str(h, "wifi_mask",      cfg->wifi_netmask);
    write_str(h, "device_name",    cfg->device_name);
    write_str(h, "admin_token",    cfg->admin_token);

    /* UART 配置 */
    write_int(h, "uart1_baud",      cfg->uart1_baud);
    write_int(h, "uart1_data_bits", cfg->uart1_data_bits);
    write_int(h, "uart1_stop_bits", cfg->uart1_stop_bits);
    write_int(h, "uart1_parity",    cfg->uart1_parity);

    write_int(h, "uart2_baud",      cfg->uart2_baud);
    write_int(h, "uart2_data_bits", cfg->uart2_data_bits);
    write_int(h, "uart2_stop_bits", cfg->uart2_stop_bits);
    write_int(h, "uart2_parity",    cfg->uart2_parity);

    /* 网络服务配置 */
    write_int(h,  "tcp_port_uart1", cfg->tcp_port_uart1);
    write_int(h,  "tcp_port_uart2", cfg->tcp_port_uart2);
    write_int(h,  "udp_port",       cfg->udp_port);
    write_bool(h, "udp_disc",       cfg->udp_discovery_enable);
    write_bool(h, "target_ctrl",    cfg->target_ctrl_enable);

    err = nvs_commit(h);
    nvs_close(h);

    if (err == ESP_OK) {
        ESP_LOGI(TAG, "Config saved to NVS");
    } else {
        ESP_LOGE(TAG, "nvs_commit failed: %s", esp_err_to_name(err));
    }
    return err;
}

/**
 * @brief 恢复出厂设置，擦除 NVS 中所有配置
 */
esp_err_t app_config_reset(void)
{
    nvs_handle_t h;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &h);
    if (err != ESP_OK) return err;
    nvs_erase_all(h);
    err = nvs_commit(h);
    nvs_close(h);
    ESP_LOGW(TAG, "Factory reset: all config erased");
    return err;
}
