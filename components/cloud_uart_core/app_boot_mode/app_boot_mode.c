/**
 * @file app_boot_mode.c
 * @brief 启动模式检测实现
 *
 * 通过 NVS 记录启动计数器，实现三连上电进入配置模式的功能。
 * 若在 BOOT_STABLE_TIMEOUT_MS 内未再次上电，计数器自动清零。
 */

#include "app_boot_mode.h"
#include "app_config.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "app_boot";
static const char *NVS_NS = "cloud_uart";   /**< NVS 命名空间 */
static app_mode_t s_mode = APP_MODE_NORMAL; /**< 当前启动模式 */

/**
 * @brief 启动稳定定时器回调
 *
 * 设备稳定运行后清零启动计数器，避免正常重启误进入配置模式。
 */
static void boot_stable_timer_cb(void *arg)
{
    nvs_handle_t h;
    if (nvs_open(NVS_NS, NVS_READWRITE, &h) == ESP_OK) {
        nvs_set_i32(h, "boot_counter", 0);
        nvs_commit(h);
        nvs_close(h);
        ESP_LOGI(TAG, "Boot stable, counter cleared");
    }
}

/**
 * @brief 初始化启动模式检测
 *
 * 1. 从 NVS 读取 boot_counter 并递增
 * 2. 若计数器 >= BOOT_COUNTER_THRESHOLD，进入配置模式并清零计数器
 * 3. 否则启动一次性定时器，在 BOOT_STABLE_TIMEOUT_MS 后清零计数器
 */
esp_err_t app_boot_mode_init(void)
{
    nvs_handle_t h;
    esp_err_t err = nvs_open(NVS_NS, NVS_READWRITE, &h);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to open NVS: %s", esp_err_to_name(err));
        s_mode = APP_MODE_SAFE;
        return err;
    }

    int32_t counter = 0;
    nvs_get_i32(h, "boot_counter", &counter);
    counter++;
    nvs_set_i32(h, "boot_counter", counter);
    nvs_commit(h);
    nvs_close(h);

    ESP_LOGI(TAG, "Boot counter: %ld", (long)counter);

    /* 连续上电次数达到阈值，进入配置模式 */
    if (counter >= BOOT_COUNTER_THRESHOLD) {
        s_mode = APP_MODE_CONFIG;
        ESP_LOGW(TAG, ">>> CONFIG MODE entered (triple power-cycle detected)");
        if (nvs_open(NVS_NS, NVS_READWRITE, &h) == ESP_OK) {
            nvs_set_i32(h, "boot_counter", 0);
            nvs_commit(h);
            nvs_close(h);
        }
        return ESP_OK;
    }

    /* 启动定时器，稳定运行后清零计数器 */
    const esp_timer_create_args_t timer_args = {
        .name = "boot_stable",
        .callback = boot_stable_timer_cb,
        .dispatch_method = ESP_TIMER_TASK,
    };
    esp_timer_handle_t timer;
    err = esp_timer_create(&timer_args, &timer);
    if (err == ESP_OK) {
        err = esp_timer_start_once(timer, BOOT_STABLE_TIMEOUT_MS * 1000ULL);
    }
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Failed to start boot stable timer: %s", esp_err_to_name(err));
    }

    s_mode = APP_MODE_NORMAL;
    ESP_LOGI(TAG, "Normal boot mode");
    return ESP_OK;
}

app_mode_t app_boot_mode_get(void)
{
    return s_mode;
}
