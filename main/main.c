/**
 * @file main.c
 * @brief Cloud UART 主程序入口
 *
 * 本文件是 ESP32-S3 Cloud UART 服务器的启动入口，负责：
 * - 初始化芯片信息和日志输出
 * - 初始化 NVS（非易失性存储）
 * - 加载设备配置
 * - 检测启动模式（正常/配置/安全模式）
 * - 启动 CLI 命令行接口
 * - 在正常模式下初始化并启动 WiFi、UART 服务、TCP 桥接、UDP 发现等功能
 */

#include <stdio.h>
#include "esp_log.h"
#include "esp_chip_info.h"
#include "nvs_flash.h"

#include "app_main.h"
#include "app_config.h"
#include "app_boot_mode.h"
#include "app_cli.h"
#include "app_wifi.h"
#include "app_uart_srv.h"
#include "app_tcp_srv.h"
#include "app_udp_discovery.h"
#include "app_target_ctrl.h"
#include "app_ota.h"

static const char *TAG = "main";

/* 全局设备配置实例 */
app_config_t g_config;

/**
 * @brief 主应用程序入口
 *
 * 系统启动后，FreeRTOS 会调用此函数。按照严格的初始化顺序：
 * 1. 打印芯片信息和固件版本
 * 2. 初始化 NVS（失败时自动擦除重试）
 * 3. 从 NVS 加载配置，若不存在则使用默认值
 * 4. 检测启动模式（支持三连上电进入配置模式）
 * 5. 启动 CLI（始终可用）
 * 6. 配置/安全模式下仅保留 CLI，正常模式下启动所有网络服务
 */
void app_main(void)
{
    ESP_LOGI(TAG, "=== Cloud UART Server v%s ===", APP_FIRMWARE_VERSION);

    /* 读取并打印芯片信息 */
    esp_chip_info_t chip;
    esp_chip_info(&chip);
    ESP_LOGI(TAG, "Chip: ESP32-S3 rev%d, %d cores, %s%s",
             chip.revision, chip.cores,
             (chip.features & CHIP_FEATURE_WIFI_BGN) ? "WiFi" : "",
             (chip.features & CHIP_FEATURE_BT) ? "/BT" : "");

    /* 初始化 NVS，用于存储配置数据 */
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGW(TAG, "NVS partition needs erase, reformatting...");
        nvs_flash_erase();
        nvs_flash_init();
    }

    /* 从 NVS 加载配置，若不存在则使用默认值 */
    app_config_load(&g_config);

    /* 启动模式检测（三连上电进入配置模式） */
    app_boot_mode_init();
    app_mode_t mode = app_boot_mode_get();
    ESP_LOGI(TAG, "Boot mode: %s",
             mode == APP_MODE_CONFIG ? "CONFIG" :
             mode == APP_MODE_SAFE   ? "SAFE" : "NORMAL");

    /* CLI 始终通过 UART0 提供，用于本地配置和调试 */
    app_cli_init();
    app_cli_start();

    /* 配置模式或安全模式下仅保留 CLI，不启动网络服务 */
    if (mode == APP_MODE_CONFIG || mode == APP_MODE_SAFE) {
        ESP_LOGI(TAG, "Config/Safe mode: only CLI active. Configure and 'save' + 'reboot'.");
        return;
    }

    /* 正常模式：启动完整功能 */
    ESP_LOGI(TAG, "Starting normal operation...");

    /* 初始化 WiFi */
    if (app_wifi_init() != ESP_OK) {
        ESP_LOGE(TAG, "WiFi init failed");
        return;
    }
    /* 若已配置 SSID 则连接 WiFi */
    if (strlen(g_config.wifi_ssid) > 0) {
        if (app_wifi_connect() != ESP_OK) {
            ESP_LOGE(TAG, "WiFi connect failed - use CLI to configure");
            return;
        }
    } else {
        ESP_LOGW(TAG, "No WiFi SSID configured - use CLI to set 'wifi.ssid' and 'wifi.pass'");
        return;
    }

    /* 启动 UART 服务（UART1 和 UART2） */
    app_uart_srv_init();
    app_uart_srv_start(UART_NUM_1);
    app_uart_srv_start(UART_NUM_2);

    /* 启动 TCP 透明桥接服务 */
    app_tcp_srv_init();
    app_tcp_srv_start();

    /* 启动 UDP 设备发现服务 */
    app_udp_discovery_init();
    app_udp_discovery_start();

    /* 初始化目标设备控制（复位/进入 Bootloader） */
    app_target_ctrl_init();

    /* 初始化 OTA 模块 */
    app_ota_init();

    ESP_LOGI(TAG, "=== System ready ===");
}
