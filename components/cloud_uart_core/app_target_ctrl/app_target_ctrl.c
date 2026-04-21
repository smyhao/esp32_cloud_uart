/**
 * @file app_target_ctrl.c
 * @brief 目标设备控制实现
 *
 * 使用开漏输出控制外部芯片的 RESET 和 BOOT 引脚：
 * - 输出 1：引脚被上拉电阻拉高（默认状态）
 * - 输出 0：引脚被拉低（激活状态）
 *
 * 支持两种操作：
 * 1. target_reset(): 普通复位
 * 2. target_enter_bootloader(): 进入 Bootloader（类似按住 BOOT 键后按 RESET）
 */

#include "app_target_ctrl.h"
#include "app_main.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "app_target";

/**
 * @brief 初始化目标设备控制 GPIO
 */
esp_err_t app_target_ctrl_init(void)
{
    if (!g_config.target_ctrl_enable) {
        ESP_LOGI(TAG, "Target control disabled");
        return ESP_OK;
    }

    gpio_config_t io_cfg = {
        .pin_bit_mask = (1ULL << TARGET_RESET_PIN) | (1ULL << TARGET_BOOT_PIN),
        .mode = GPIO_MODE_OUTPUT_OD,        /* 开漏输出，配合上拉电阻 */
        .pull_up_en = GPIO_PULLUP_ENABLE,   /* 启用内部上拉 */
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&io_cfg));

    /* 默认高电平（上拉） */
    gpio_set_level(TARGET_RESET_PIN, 1);
    gpio_set_level(TARGET_BOOT_PIN, 1);

    ESP_LOGI(TAG, "Target control initialized (RESET=%d, BOOT=%d)", TARGET_RESET_PIN, TARGET_BOOT_PIN);
    return ESP_OK;
}

/**
 * @brief 产生复位脉冲
 *
 * 拉低 RESET 100ms 后释放，再延时 50ms 等待芯片启动。
 */
void target_reset(void)
{
    if (!g_config.target_ctrl_enable) {
        ESP_LOGW(TAG, "Target control not enabled");
        return;
    }
    ESP_LOGI(TAG, "Target reset pulse");
    gpio_set_level(TARGET_RESET_PIN, 0);
    vTaskDelay(pdMS_TO_TICKS(100));
    gpio_set_level(TARGET_RESET_PIN, 1);
    vTaskDelay(pdMS_TO_TICKS(50));
}

/**
 * @brief 进入 Bootloader 模式
 *
 * 模拟"按住 BOOT 后按 RESET"的操作序列：
 * 1. 拉低 BOOT
 * 2. 拉低 RESET 100ms
 * 3. 释放 RESET，再延时 100ms
 * 4. 释放 BOOT
 */
void target_enter_bootloader(void)
{
    if (!g_config.target_ctrl_enable) {
        ESP_LOGW(TAG, "Target control not enabled");
        return;
    }
    ESP_LOGI(TAG, "Entering target bootloader mode");
    gpio_set_level(TARGET_BOOT_PIN, 0);
    gpio_set_level(TARGET_RESET_PIN, 0);
    vTaskDelay(pdMS_TO_TICKS(100));
    gpio_set_level(TARGET_RESET_PIN, 1);
    vTaskDelay(pdMS_TO_TICKS(100));
    gpio_set_level(TARGET_BOOT_PIN, 1);
    ESP_LOGI(TAG, "Target should be in bootloader");
}
