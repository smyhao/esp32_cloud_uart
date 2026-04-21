#include "app_status_led.h"

#include <stdint.h>
#include <string.h>

#include "app_main.h"
#include "driver/gpio.h"
#include "driver/rmt_common.h"
#include "driver/rmt_encoder.h"
#include "driver/rmt_tx.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "ws2812_encoder.h"

#define STATUS_LED_RMT_RESOLUTION_HZ 10000000
#define STATUS_LED_RMT_MEM_SYMBOLS   64
#define STATUS_LED_RMT_QUEUE_DEPTH   4
#define STATUS_LED_TX_TIMEOUT_MS     20

static const char *TAG = "app_status_led";

static rmt_channel_handle_t s_tx_channel = NULL;
static rmt_encoder_handle_t s_encoder = NULL;
static bool s_ready = false;
static app_led_status_t s_current_status = APP_LED_STATUS_OFF;
static SemaphoreHandle_t s_lock = NULL;

static const char *status_to_string(app_led_status_t status)
{
    switch (status) {
    case APP_LED_STATUS_OFF:
        return "off";
    case APP_LED_STATUS_BOOTING:
        return "booting";
    case APP_LED_STATUS_CONFIG_MODE:
        return "config_mode";
    case APP_LED_STATUS_WIFI_DISCONNECTED:
        return "wifi_disconnected";
    case APP_LED_STATUS_WIFI_CONNECTED:
        return "wifi_connected";
    case APP_LED_STATUS_OTA_IN_PROGRESS:
        return "ota_in_progress";
    case APP_LED_STATUS_OTA_SUCCESS:
        return "ota_success";
    case APP_LED_STATUS_ERROR:
        return "error";
    default:
        return "unknown";
    }
}

static uint8_t clamp_u8(int value)
{
    if (value < 0) {
        return 0;
    }
    if (value > 255) {
        return 255;
    }
    return (uint8_t)value;
}

static uint8_t apply_brightness(uint8_t value)
{
    uint8_t brightness = clamp_u8(g_config.status_led_brightness);
    return (uint8_t)(((uint16_t)value * (uint16_t)brightness) / 255U);
}

static const char *get_effective_order(void)
{
    if (strlen(g_config.status_led_order) != 3) {
        return APP_DEFAULT_STATUS_LED_ORDER;
    }

    if ((g_config.status_led_order[0] != 'R' && g_config.status_led_order[0] != 'G' && g_config.status_led_order[0] != 'B') ||
        (g_config.status_led_order[1] != 'R' && g_config.status_led_order[1] != 'G' && g_config.status_led_order[1] != 'B') ||
        (g_config.status_led_order[2] != 'R' && g_config.status_led_order[2] != 'G' && g_config.status_led_order[2] != 'B')) {
        return APP_DEFAULT_STATUS_LED_ORDER;
    }

    if ((g_config.status_led_order[0] == g_config.status_led_order[1]) ||
        (g_config.status_led_order[0] == g_config.status_led_order[2]) ||
        (g_config.status_led_order[1] == g_config.status_led_order[2])) {
        return APP_DEFAULT_STATUS_LED_ORDER;
    }

    return g_config.status_led_order;
}

static uint8_t resolve_channel_value(char channel, uint8_t red, uint8_t green, uint8_t blue)
{
    switch (channel) {
    case 'R':
        return apply_brightness(red);
    case 'G':
        return apply_brightness(green);
    case 'B':
        return apply_brightness(blue);
    default:
        return 0;
    }
}

static void map_status_to_rgb(app_led_status_t status, uint8_t *red, uint8_t *green, uint8_t *blue)
{
    switch (status) {
    case APP_LED_STATUS_BOOTING:
        *red = 0;
        *green = 0;
        *blue = 96;
        break;
    case APP_LED_STATUS_CONFIG_MODE:
        *red = 255;
        *green = 180;
        *blue = 0;
        break;
    case APP_LED_STATUS_WIFI_DISCONNECTED:
        *red = 255;
        *green = 0;
        *blue = 0;
        break;
    case APP_LED_STATUS_WIFI_CONNECTED:
        *red = 0;
        *green = 255;
        *blue = 0;
        break;
    case APP_LED_STATUS_OTA_IN_PROGRESS:
        *red = 0;
        *green = 80;
        *blue = 255;
        break;
    case APP_LED_STATUS_OTA_SUCCESS:
        *red = 255;
        *green = 255;
        *blue = 255;
        break;
    case APP_LED_STATUS_ERROR:
        *red = 255;
        *green = 0;
        *blue = 160;
        break;
    case APP_LED_STATUS_OFF:
    default:
        *red = 0;
        *green = 0;
        *blue = 0;
        break;
    }
}

static esp_err_t transmit_rgb(uint8_t red, uint8_t green, uint8_t blue)
{
    const char *order;
    uint8_t pixels[3];

    if (!s_ready || !s_tx_channel || !s_encoder) {
        return ESP_OK;
    }

    order = get_effective_order();
    pixels[0] = resolve_channel_value(order[0], red, green, blue);
    pixels[1] = resolve_channel_value(order[1], red, green, blue);
    pixels[2] = resolve_channel_value(order[2], red, green, blue);

    rmt_transmit_config_t tx_config = {
        .loop_count = 0,
    };

    esp_err_t err = rmt_transmit(s_tx_channel, s_encoder, pixels, sizeof(pixels), &tx_config);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "rmt_transmit failed: %s", esp_err_to_name(err));
        return err;
    }

    err = rmt_tx_wait_all_done(s_tx_channel, STATUS_LED_TX_TIMEOUT_MS);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "rmt_tx_wait_all_done failed: %s", esp_err_to_name(err));
    }
    return err;
}

static void cleanup_driver(void)
{
    if (s_ready) {
        (void)transmit_rgb(0, 0, 0);
    }

    if (s_tx_channel) {
        (void)rmt_disable(s_tx_channel);
        (void)rmt_del_channel(s_tx_channel);
        s_tx_channel = NULL;
    }

    if (s_encoder) {
        (void)rmt_del_encoder(s_encoder);
        s_encoder = NULL;
    }

    s_ready = false;
}

static esp_err_t setup_driver(void)
{
    if (!g_config.status_led_enable) {
        ESP_LOGI(TAG, "Status LED disabled");
        return ESP_OK;
    }

    if (!GPIO_IS_VALID_OUTPUT_GPIO(g_config.status_led_gpio)) {
        ESP_LOGE(TAG, "Invalid status LED GPIO: %d", g_config.status_led_gpio);
        return ESP_ERR_INVALID_ARG;
    }

    rmt_tx_channel_config_t tx_chan_config = {
        .clk_src = RMT_CLK_SRC_DEFAULT,
        .gpio_num = g_config.status_led_gpio,
        .mem_block_symbols = STATUS_LED_RMT_MEM_SYMBOLS,
        .resolution_hz = STATUS_LED_RMT_RESOLUTION_HZ,
        .trans_queue_depth = STATUS_LED_RMT_QUEUE_DEPTH,
    };

    esp_err_t err = rmt_new_tx_channel(&tx_chan_config, &s_tx_channel);
    if (err != ESP_OK) {
        return err;
    }

    ws2812_encoder_config_t encoder_config = {
        .resolution = STATUS_LED_RMT_RESOLUTION_HZ,
    };
    err = rmt_new_ws2812_encoder(&encoder_config, &s_encoder);
    if (err != ESP_OK) {
        cleanup_driver();
        return err;
    }

    err = rmt_enable(s_tx_channel);
    if (err != ESP_OK) {
        cleanup_driver();
        return err;
    }

    s_ready = true;
    return ESP_OK;
}

static esp_err_t apply_current_status(void)
{
    uint8_t red = 0;
    uint8_t green = 0;
    uint8_t blue = 0;

    map_status_to_rgb(s_current_status, &red, &green, &blue);
    return transmit_rgb(red, green, blue);
}

esp_err_t app_status_led_init(void)
{
    if (!s_lock) {
        s_lock = xSemaphoreCreateMutex();
        if (!s_lock) {
            return ESP_ERR_NO_MEM;
        }
    }

    if (xSemaphoreTake(s_lock, pdMS_TO_TICKS(1000)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }
    cleanup_driver();
    esp_err_t err = setup_driver();
    if (err == ESP_OK) {
        err = apply_current_status();
    }
    xSemaphoreGive(s_lock);
    return err;
}

esp_err_t app_status_led_reconfigure(void)
{
    if (!s_lock) {
        return app_status_led_init();
    }

    if (xSemaphoreTake(s_lock, pdMS_TO_TICKS(1000)) != pdTRUE) {
        return ESP_ERR_TIMEOUT;
    }

    cleanup_driver();

    esp_err_t err = setup_driver();
    if (err != ESP_OK) {
        xSemaphoreGive(s_lock);
        return err;
    }

    err = apply_current_status();
    xSemaphoreGive(s_lock);
    return err;
}

void app_status_led_set(app_led_status_t status)
{
    if (!s_lock) {
        s_current_status = status;
        return;
    }

    if (xSemaphoreTake(s_lock, pdMS_TO_TICKS(1000)) != pdTRUE) {
        ESP_LOGW(TAG, "Timed out waiting for status LED lock");
        return;
    }

    if (status != s_current_status) {
        ESP_LOGI(TAG, "LED status -> %s", status_to_string(status));
    }
    s_current_status = status;
    if (apply_current_status() != ESP_OK) {
        ESP_LOGW(TAG, "Failed to update status LED");
    }
    xSemaphoreGive(s_lock);
}

app_led_status_t app_status_led_get(void)
{
    return s_current_status;
}

esp_err_t app_status_led_set_rgb(uint8_t red, uint8_t green, uint8_t blue)
{
    esp_err_t err;

    if (!s_lock) {
        return ESP_ERR_INVALID_STATE;
    }

    if (xSemaphoreTake(s_lock, pdMS_TO_TICKS(1000)) != pdTRUE) {
        ESP_LOGW(TAG, "Timed out waiting for status LED lock");
        return ESP_ERR_TIMEOUT;
    }

    ESP_LOGI(TAG, "LED raw rgb -> R:%u G:%u B:%u (order=%s)",
             red, green, blue, get_effective_order());
    err = transmit_rgb(red, green, blue);
    xSemaphoreGive(s_lock);
    return err;
}
