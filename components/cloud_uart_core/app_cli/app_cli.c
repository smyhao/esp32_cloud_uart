/**
 * @file app_cli.c
 * @brief 命令行接口实现
 *
 * 基于 ESP-IDF esp_console 组件实现交互式命令行，支持：
 * - 查看和修改 WiFi、UART、设备名称等配置
 * - 保存配置到 NVS、重启设备、恢复出厂设置
 * - 查看当前 IP 地址和设备状态
 */

#include "app_cli.h"
#include "app_main.h"
#include "app_config.h"
#include "app_boot_mode.h"
#include "app_wifi.h"
#include "esp_console.h"
#include "esp_log.h"
#include "esp_system.h"
#include "linenoise/linenoise.h"
#include "argtable3/argtable3.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *TAG = "app_cli";

/* 命令函数前向声明 */
static int cmd_help(int argc, char **argv);
static int cmd_show(int argc, char **argv);
static int cmd_save(int argc, char **argv);
static int cmd_reboot(int argc, char **argv);
static int cmd_factory_reset(int argc, char **argv);
static int cmd_set_wifi_ssid(int argc, char **argv);
static int cmd_set_wifi_pass(int argc, char **argv);
static int cmd_set_wifi_mode(int argc, char **argv);
static int cmd_set_wifi_ip(int argc, char **argv);
static int cmd_set_wifi_mask(int argc, char **argv);
static int cmd_set_wifi_gw(int argc, char **argv);
static int cmd_set_uart1_baud(int argc, char **argv);
static int cmd_set_uart2_baud(int argc, char **argv);
static int cmd_set_token(int argc, char **argv);
static int cmd_set_device_name(int argc, char **argv);
static int cmd_ip(int argc, char **argv);

/**
 * @brief 注册所有 CLI 命令
 */
static void register_commands(void)
{
    const esp_console_cmd_t cmds[] = {
        { .command = "help", .help = "List all commands", .func = &cmd_help },
        { .command = "show", .help = "Show current config", .func = &cmd_show },
        { .command = "save", .help = "Save config to NVS", .func = &cmd_save },
        { .command = "reboot", .help = "Reboot device", .func = &cmd_reboot },
        { .command = "factory_reset", .help = "Erase all config and reboot", .func = &cmd_factory_reset },
        { .command = "wifi.ssid", .help = "Set Wi-Fi SSID: wifi.ssid <ssid>", .func = &cmd_set_wifi_ssid },
        { .command = "wifi.pass", .help = "Set Wi-Fi password: wifi.pass <password>", .func = &cmd_set_wifi_pass },
        { .command = "wifi.mode", .help = "Set IP mode: wifi.mode dhcp|static", .func = &cmd_set_wifi_mode },
        { .command = "wifi.ip", .help = "Set static IP: wifi.ip <ip>", .func = &cmd_set_wifi_ip },
        { .command = "wifi.mask", .help = "Set netmask: wifi.mask <mask>", .func = &cmd_set_wifi_mask },
        { .command = "wifi.gw", .help = "Set gateway: wifi.gw <gw>", .func = &cmd_set_wifi_gw },
        { .command = "uart1.baud", .help = "Set UART1 baud rate: uart1.baud <rate>", .func = &cmd_set_uart1_baud },
        { .command = "uart2.baud", .help = "Set UART2 baud rate: uart2.baud <rate>", .func = &cmd_set_uart2_baud },
        { .command = "token", .help = "Set admin token: token <value>", .func = &cmd_set_token },
        { .command = "device.name", .help = "Set device name: device.name <name>", .func = &cmd_set_device_name },
        { .command = "ip", .help = "Show current IP address", .func = &cmd_ip },
    };
    for (int i = 0; i < sizeof(cmds) / sizeof(cmds[0]); i++) {
        ESP_ERROR_CHECK(esp_console_cmd_register(&cmds[i]));
    }
}

/**
 * @brief help 命令：列出所有可用命令
 */
static int cmd_help(int argc, char **argv)
{
    printf("Available commands:\n");
    printf("  help             - List all commands\n");
    printf("  show             - Show current config\n");
    printf("  wifi.ssid <val>  - Set Wi-Fi SSID\n");
    printf("  wifi.pass <val>  - Set Wi-Fi password\n");
    printf("  wifi.mode dhcp|static - Set IP mode\n");
    printf("  wifi.ip <val>    - Set static IP\n");
    printf("  wifi.mask <val>  - Set netmask\n");
    printf("  wifi.gw <val>    - Set gateway\n");
    printf("  uart1.baud <val> - Set UART1 baud rate\n");
    printf("  uart2.baud <val> - Set UART2 baud rate\n");
    printf("  token <val>      - Set admin token\n");
    printf("  device.name <val>- Set device name\n");
    printf("  save             - Save config to NVS\n");
    printf("  reboot           - Reboot device\n");
    printf("  factory_reset    - Erase all config and reboot\n");
    printf("  ip               - Show current IP address\n");
    return 0;
}

/**
 * @brief ip 命令：显示当前 IP 地址
 */
static int cmd_ip(int argc, char **argv)
{
    if (app_wifi_is_connected()) {
        char ip[16];
        if (app_wifi_get_ip(ip, sizeof(ip)) == ESP_OK) {
            printf("IP: %s\n", ip);
        } else {
            printf("Failed to get IP\n");
        }
    } else {
        printf("WiFi not connected\n");
    }
    return 0;
}

/**
 * @brief show 命令：显示当前完整配置
 */
static int cmd_show(int argc, char **argv)
{
    app_config_t *c = &g_config;
    app_mode_t mode = app_boot_mode_get();
    const char *mode_str = (mode == APP_MODE_CONFIG) ? "CONFIG" :
                           (mode == APP_MODE_SAFE)   ? "SAFE" : "NORMAL";

    printf("=== Device Config ===\n");
    printf("  Mode:        %s\n", mode_str);
    printf("  Device Name: %s\n", c->device_name);
    printf("  Token:       %s\n", c->admin_token);
    printf("  Version:     %s\n", APP_FIRMWARE_VERSION);
    printf("\n=== Wi-Fi ===\n");
    printf("  SSID:        %s\n", c->wifi_ssid);
    printf("  Password:    %s\n", strlen(c->wifi_password) > 0 ? "******" : "(empty)");
    printf("  DHCP:        %s\n", c->wifi_dhcp_enable ? "yes" : "no");
    if (!c->wifi_dhcp_enable) {
        printf("  Static IP:   %s\n", c->wifi_static_ip);
        printf("  Gateway:     %s\n", c->wifi_gateway);
        printf("  Netmask:     %s\n", c->wifi_netmask);
    }
    printf("\n=== UART1 ===\n");
    printf("  Baud:        %d\n", c->uart1_baud);
    printf("  Data Bits:   %d\n", c->uart1_data_bits);
    printf("  Stop Bits:   %d\n", c->uart1_stop_bits);
    printf("  Parity:      %d\n", c->uart1_parity);
    printf("\n=== UART2 ===\n");
    printf("  Baud:        %d\n", c->uart2_baud);
    printf("  Data Bits:   %d\n", c->uart2_data_bits);
    printf("  Stop Bits:   %d\n", c->uart2_stop_bits);
    printf("  Parity:      %d\n", c->uart2_parity);
    printf("\n=== Network ===\n");
    printf("  TCP Port UART1: %d\n", c->tcp_port_uart1);
    printf("  TCP Port UART2: %d\n", c->tcp_port_uart2);
    printf("  UDP Port:       %d\n", c->udp_port);
    printf("  UDP Discovery:  %s\n", c->udp_discovery_enable ? "yes" : "no");
    printf("  Target Ctrl:    %s\n", c->target_ctrl_enable ? "yes" : "no");
    return 0;
}

/**
 * @brief save 命令：保存当前配置到 NVS
 */
static int cmd_save(int argc, char **argv)
{
    esp_err_t err = app_config_save(&g_config);
    if (err == ESP_OK) {
        printf("Config saved OK.\n");
    } else {
        printf("Save FAILED: %s\n", esp_err_to_name(err));
    }
    return 0;
}

/**
 * @brief reboot 命令：重启设备
 */
static int cmd_reboot(int argc, char **argv)
{
    printf("Rebooting...\n");
    fflush(stdout);
    vTaskDelay(pdMS_TO_TICKS(500));
    esp_restart();
    return 0;
}

/**
 * @brief factory_reset 命令：恢复出厂设置并重启
 */
static int cmd_factory_reset(int argc, char **argv)
{
    printf("Factory reset: erasing all config...\n");
    esp_err_t err = app_config_reset();
    if (err != ESP_OK) {
        printf("Factory reset FAILED: %s\n", esp_err_to_name(err));
        return 1;
    }
    fflush(stdout);
    vTaskDelay(pdMS_TO_TICKS(500));
    esp_restart();
    return 0;
}

/**
 * @brief 检查命令是否有参数
 * @return 0 有参数，-1 无参数
 */
static int require_arg(int argc, char **argv, const char *cmd_name)
{
    if (argc < 2) {
        printf("Usage: %s <value>\n", cmd_name);
        return -1;
    }
    return 0;
}

/**
 * @brief 将多个参数合并为一个字符串（支持带空格的值）
 * @param argc 参数个数
 * @param argv 参数数组
 * @param buf 输出缓冲区
 * @param buf_len 缓冲区大小
 */
static void join_args(int argc, char **argv, char *buf, size_t buf_len)
{
    buf[0] = '\0';
    for (int i = 1; i < argc; i++) {
        if (i > 1) strlcat(buf, " ", buf_len);
        strlcat(buf, argv[i], buf_len);
    }
}

static int cmd_set_wifi_ssid(int argc, char **argv)
{
    if (require_arg(argc, argv, "wifi.ssid") < 0) return 1;
    join_args(argc, argv, g_config.wifi_ssid, sizeof(g_config.wifi_ssid));
    printf("wifi.ssid = %s\n", g_config.wifi_ssid);
    return 0;
}

static int cmd_set_wifi_pass(int argc, char **argv)
{
    if (require_arg(argc, argv, "wifi.pass") < 0) return 1;
    join_args(argc, argv, g_config.wifi_password, sizeof(g_config.wifi_password));
    printf("wifi.password set.\n");
    return 0;
}

static int cmd_set_wifi_mode(int argc, char **argv)
{
    if (require_arg(argc, argv, "wifi.mode") < 0) return 1;
    if (strcmp(argv[1], "dhcp") == 0) {
        g_config.wifi_dhcp_enable = true;
        printf("wifi.mode = dhcp\n");
    } else if (strcmp(argv[1], "static") == 0) {
        g_config.wifi_dhcp_enable = false;
        printf("wifi.mode = static\n");
    } else {
        printf("Unknown mode. Use 'dhcp' or 'static'.\n");
        return 1;
    }
    return 0;
}

static int cmd_set_wifi_ip(int argc, char **argv)
{
    if (require_arg(argc, argv, "wifi.ip") < 0) return 1;
    strlcpy(g_config.wifi_static_ip, argv[1], sizeof(g_config.wifi_static_ip));
    printf("wifi.ip = %s\n", g_config.wifi_static_ip);
    return 0;
}

static int cmd_set_wifi_mask(int argc, char **argv)
{
    if (require_arg(argc, argv, "wifi.mask") < 0) return 1;
    strlcpy(g_config.wifi_netmask, argv[1], sizeof(g_config.wifi_netmask));
    printf("wifi.mask = %s\n", g_config.wifi_netmask);
    return 0;
}

static int cmd_set_wifi_gw(int argc, char **argv)
{
    if (require_arg(argc, argv, "wifi.gw") < 0) return 1;
    strlcpy(g_config.wifi_gateway, argv[1], sizeof(g_config.wifi_gateway));
    printf("wifi.gw = %s\n", g_config.wifi_gateway);
    return 0;
}

static int cmd_set_uart1_baud(int argc, char **argv)
{
    if (require_arg(argc, argv, "uart1.baud") < 0) return 1;
    g_config.uart1_baud = atoi(argv[1]);
    printf("uart1.baud = %d\n", g_config.uart1_baud);
    return 0;
}

static int cmd_set_uart2_baud(int argc, char **argv)
{
    if (require_arg(argc, argv, "uart2.baud") < 0) return 1;
    g_config.uart2_baud = atoi(argv[1]);
    printf("uart2.baud = %d\n", g_config.uart2_baud);
    return 0;
}

static int cmd_set_token(int argc, char **argv)
{
    if (require_arg(argc, argv, "token") < 0) return 1;
    join_args(argc, argv, g_config.admin_token, sizeof(g_config.admin_token));
    printf("admin_token set.\n");
    return 0;
}

static int cmd_set_device_name(int argc, char **argv)
{
    if (require_arg(argc, argv, "device.name") < 0) return 1;
    join_args(argc, argv, g_config.device_name, sizeof(g_config.device_name));
    printf("device.name = %s\n", g_config.device_name);
    return 0;
}

/**
 * @brief CLI 任务：运行交互式命令行
 */
static void cli_task(void *arg)
{
    esp_console_repl_t *repl = NULL;
    esp_console_repl_config_t repl_cfg = ESP_CONSOLE_REPL_CONFIG_DEFAULT();
    repl_cfg.prompt = "cloud_uart>";
    repl_cfg.max_cmdline_length = 256;

    esp_console_dev_uart_config_t uart_cfg = ESP_CONSOLE_DEV_UART_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_console_new_repl_uart(&uart_cfg, &repl_cfg, &repl));

    register_commands();

    ESP_ERROR_CHECK(esp_console_start_repl(repl));

    ESP_LOGI(TAG, "CLI task started");
    vTaskDelete(NULL);
}

esp_err_t app_cli_init(void)
{
    linenoiseSetDumbMode(1);
    return ESP_OK;
}

void app_cli_start(void)
{
    if (xTaskCreate(cli_task, "cli_task", CLI_TASK_STACK_SIZE, NULL, CLI_TASK_PRIORITY, NULL) != pdPASS) {
        ESP_LOGE(TAG, "Failed to create CLI task");
    }
}
