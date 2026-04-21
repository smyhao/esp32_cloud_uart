/**
 * @file app_config.h
 * @brief 设备配置数据结构及接口
 *
 * 定义了设备运行所需的全部配置项（WiFi、UART、TCP/UDP 等），
 * 以及配置的默认值。提供加载、保存、重置配置的 API。
 */

#pragma once

#include <stdbool.h>
#include "esp_err.h"

/* ========== 默认值宏定义 ========== */

/* WiFi 默认配置 */
#define APP_DEFAULT_WIFI_SSID       ""              /**< 默认 WiFi SSID（空字符串表示未配置） */
#define APP_DEFAULT_WIFI_PASSWORD   ""              /**< 默认 WiFi 密码 */
#define APP_DEFAULT_WIFI_DHCP       true            /**< 默认使用 DHCP */
#define APP_DEFAULT_WIFI_STATIC_IP  "192.168.1.100" /**< 默认静态 IP */
#define APP_DEFAULT_WIFI_GATEWAY    "192.168.1.1"   /**< 默认网关 */
#define APP_DEFAULT_WIFI_NETMASK    "255.255.255.0" /**< 默认子网掩码 */

/* 设备标识默认配置 */
#define APP_DEFAULT_DEVICE_NAME     "esp32s3_cloud_uart"    /**< 默认设备名称 */
#define APP_DEFAULT_ADMIN_TOKEN     "admin123"              /**< 默认管理员令牌 */

/* UART1 默认配置 */
#define APP_DEFAULT_UART1_BAUD      115200  /**< UART1 默认波特率 */
#define APP_DEFAULT_UART1_DATA_BITS 8       /**< UART1 默认数据位 */
#define APP_DEFAULT_UART1_STOP_BITS 1       /**< UART1 默认停止位 */
#define APP_DEFAULT_UART1_PARITY    0       /**< UART1 默认校验（0=无） */

/* UART2 默认配置 */
#define APP_DEFAULT_UART2_BAUD      115200  /**< UART2 默认波特率 */
#define APP_DEFAULT_UART2_DATA_BITS 8       /**< UART2 默认数据位 */
#define APP_DEFAULT_UART2_STOP_BITS 1       /**< UART2 默认停止位 */
#define APP_DEFAULT_UART2_PARITY    0       /**< UART2 默认校验（0=无） */

/* 网络服务默认配置 */
#define APP_DEFAULT_TCP_PORT_UART1  8081    /**< UART1 对应的 TCP 端口 */
#define APP_DEFAULT_TCP_PORT_UART2  8082    /**< UART2 对应的 TCP 端口 */
#define APP_DEFAULT_UDP_PORT        9090    /**< UDP 发现服务端口 */
#define APP_DEFAULT_UDP_DISCOVERY   true    /**< 默认启用 UDP 发现 */
#define APP_DEFAULT_TARGET_CTRL     false   /**< 默认禁用目标设备控制 */

/* 固件版本 */
#define APP_FIRMWARE_VERSION        "1.0.0"

/**
 * @brief 设备配置结构体
 *
 * 包含所有运行时可配置参数，存储于 NVS 中，支持通过 CLI 修改。
 */
typedef struct {
    char wifi_ssid[33];         /**< WiFi SSID（最大 32 字符 + \0） */
    char wifi_password[65];     /**< WiFi 密码（最大 64 字符 + \0） */
    bool wifi_dhcp_enable;      /**< DHCP 开关 */
    char wifi_static_ip[16];    /**< 静态 IP 地址字符串 */
    char wifi_gateway[16];      /**< 网关地址字符串 */
    char wifi_netmask[16];      /**< 子网掩码字符串 */
    char device_name[32];       /**< 设备名称 */
    char admin_token[32];       /**< 管理员令牌（用于后续鉴权扩展） */

    int uart1_baud;             /**< UART1 波特率 */
    int uart1_data_bits;        /**< UART1 数据位（5/6/7/8） */
    int uart1_stop_bits;        /**< UART1 停止位（1/2） */
    int uart1_parity;           /**< UART1 校验（0=无, 1=奇, 2=偶） */

    int uart2_baud;             /**< UART2 波特率 */
    int uart2_data_bits;        /**< UART2 数据位 */
    int uart2_stop_bits;        /**< UART2 停止位 */
    int uart2_parity;           /**< UART2 校验 */

    int tcp_port_uart1;         /**< UART1 TCP 监听端口 */
    int tcp_port_uart2;         /**< UART2 TCP 监听端口 */
    int udp_port;               /**< UDP 发现服务端口 */
    bool udp_discovery_enable;  /**< UDP 发现服务开关 */
    bool target_ctrl_enable;    /**< 目标设备控制开关 */
} app_config_t;

/**
 * @brief 将配置设置为默认值
 * @param cfg 配置结构体指针
 */
void app_config_set_defaults(app_config_t *cfg);

/**
 * @brief 从 NVS 加载配置
 * @param cfg 配置结构体指针，加载前会先填充默认值
 * @return ESP_OK 成功，其他为错误码
 */
esp_err_t app_config_load(app_config_t *cfg);

/**
 * @brief 保存配置到 NVS
 * @param cfg 配置结构体指针
 * @return ESP_OK 成功，其他为错误码
 */
esp_err_t app_config_save(const app_config_t *cfg);

/**
 * @brief 恢复出厂设置，擦除 NVS 中所有配置
 * @return ESP_OK 成功，其他为错误码
 */
esp_err_t app_config_reset(void);
