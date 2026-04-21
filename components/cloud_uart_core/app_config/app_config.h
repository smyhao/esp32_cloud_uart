#pragma once

#include <stdbool.h>

#include "esp_err.h"

#define APP_DEFAULT_WIFI_SSID             ""
#define APP_DEFAULT_WIFI_PASSWORD         ""
#define APP_DEFAULT_WIFI_DHCP             true
#define APP_DEFAULT_WIFI_STATIC_IP        "192.168.1.100"
#define APP_DEFAULT_WIFI_GATEWAY          "192.168.1.1"
#define APP_DEFAULT_WIFI_NETMASK          "255.255.255.0"

#define APP_DEFAULT_DEVICE_NAME           "esp32s3_cloud_uart"
#define APP_DEFAULT_ADMIN_TOKEN           "admin123"
#define APP_DEFAULT_ADMIN_USER            "admin"
#define APP_DEFAULT_ADMIN_PASSWORD        "admin"

#define APP_DEFAULT_UART1_BAUD            115200
#define APP_DEFAULT_UART1_DATA_BITS       8
#define APP_DEFAULT_UART1_STOP_BITS       1
#define APP_DEFAULT_UART1_PARITY          0

#define APP_DEFAULT_UART2_BAUD            115200
#define APP_DEFAULT_UART2_DATA_BITS       8
#define APP_DEFAULT_UART2_STOP_BITS       1
#define APP_DEFAULT_UART2_PARITY          0

#define APP_DEFAULT_TCP_PORT_UART1        8081
#define APP_DEFAULT_TCP_PORT_UART2        8082
#define APP_DEFAULT_UDP_PORT              9090
#define APP_DEFAULT_UDP_DISCOVERY         true
#define APP_DEFAULT_TARGET_CTRL           false

#define APP_DEFAULT_STATUS_LED_ENABLE     true
#define APP_DEFAULT_STATUS_LED_GPIO       21
#define APP_DEFAULT_STATUS_LED_BRIGHTNESS 48
#define APP_DEFAULT_STATUS_LED_ORDER      "GRB"

#define APP_FIRMWARE_VERSION              "1.0.0"

typedef struct {
    char wifi_ssid[33];
    char wifi_password[65];
    bool wifi_dhcp_enable;
    char wifi_static_ip[16];
    char wifi_gateway[16];
    char wifi_netmask[16];
    char device_name[32];
    char admin_token[32];
    char admin_user[32];
    char admin_password[32];

    int uart1_baud;
    int uart1_data_bits;
    int uart1_stop_bits;
    int uart1_parity;

    int uart2_baud;
    int uart2_data_bits;
    int uart2_stop_bits;
    int uart2_parity;

    int tcp_port_uart1;
    int tcp_port_uart2;
    int udp_port;
    bool udp_discovery_enable;
    bool target_ctrl_enable;

    bool status_led_enable;
    int status_led_gpio;
    int status_led_brightness;
    char status_led_order[4];
} app_config_t;

void app_config_set_defaults(app_config_t *cfg);
esp_err_t app_config_load(app_config_t *cfg);
esp_err_t app_config_save(const app_config_t *cfg);
esp_err_t app_config_reset(void);
