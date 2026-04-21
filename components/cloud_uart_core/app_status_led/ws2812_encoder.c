#include "ws2812_encoder.h"

#include <stdlib.h>

#include "esp_check.h"

typedef struct {
    rmt_encoder_t base;
    rmt_encoder_t *bytes_encoder;
    rmt_encoder_t *copy_encoder;
    int state;
    rmt_symbol_word_t reset_code;
} ws2812_encoder_impl_t;

static const char *TAG = "ws2812_encoder";

RMT_ENCODER_FUNC_ATTR
static size_t ws2812_encode(rmt_encoder_t *encoder, rmt_channel_handle_t channel,
                            const void *primary_data, size_t data_size,
                            rmt_encode_state_t *ret_state)
{
    ws2812_encoder_impl_t *ws2812 = __containerof(encoder, ws2812_encoder_impl_t, base);
    rmt_encoder_handle_t bytes_encoder = ws2812->bytes_encoder;
    rmt_encoder_handle_t copy_encoder = ws2812->copy_encoder;
    rmt_encode_state_t session_state = RMT_ENCODING_RESET;
    rmt_encode_state_t state = RMT_ENCODING_RESET;
    size_t encoded_symbols = 0;

    switch (ws2812->state) {
    case 0:
        encoded_symbols += bytes_encoder->encode(bytes_encoder, channel, primary_data, data_size,
                                                 &session_state);
        if (session_state & RMT_ENCODING_COMPLETE) {
            ws2812->state = 1;
        }
        if (session_state & RMT_ENCODING_MEM_FULL) {
            state |= RMT_ENCODING_MEM_FULL;
            goto out;
        }
        /* fall through */
    case 1:
        encoded_symbols += copy_encoder->encode(copy_encoder, channel, &ws2812->reset_code,
                                                sizeof(ws2812->reset_code), &session_state);
        if (session_state & RMT_ENCODING_COMPLETE) {
            ws2812->state = RMT_ENCODING_RESET;
            state |= RMT_ENCODING_COMPLETE;
        }
        if (session_state & RMT_ENCODING_MEM_FULL) {
            state |= RMT_ENCODING_MEM_FULL;
            goto out;
        }
        break;
    default:
        break;
    }

out:
    *ret_state = state;
    return encoded_symbols;
}

static esp_err_t ws2812_del(rmt_encoder_t *encoder)
{
    ws2812_encoder_impl_t *ws2812 = __containerof(encoder, ws2812_encoder_impl_t, base);
    rmt_del_encoder(ws2812->bytes_encoder);
    rmt_del_encoder(ws2812->copy_encoder);
    free(ws2812);
    return ESP_OK;
}

RMT_ENCODER_FUNC_ATTR
static esp_err_t ws2812_reset(rmt_encoder_t *encoder)
{
    ws2812_encoder_impl_t *ws2812 = __containerof(encoder, ws2812_encoder_impl_t, base);
    rmt_encoder_reset(ws2812->bytes_encoder);
    rmt_encoder_reset(ws2812->copy_encoder);
    ws2812->state = RMT_ENCODING_RESET;
    return ESP_OK;
}

esp_err_t rmt_new_ws2812_encoder(const ws2812_encoder_config_t *config,
                                 rmt_encoder_handle_t *ret_encoder)
{
    esp_err_t ret = ESP_OK;
    ws2812_encoder_impl_t *ws2812 = NULL;

    ESP_GOTO_ON_FALSE(config && ret_encoder, ESP_ERR_INVALID_ARG, err, TAG, "invalid argument");

    ws2812 = rmt_alloc_encoder_mem(sizeof(ws2812_encoder_impl_t));
    ESP_GOTO_ON_FALSE(ws2812, ESP_ERR_NO_MEM, err, TAG, "no memory for ws2812 encoder");

    ws2812->base.encode = ws2812_encode;
    ws2812->base.del = ws2812_del;
    ws2812->base.reset = ws2812_reset;

    rmt_bytes_encoder_config_t bytes_config = {
        .bit0 = {
            .level0 = 1,
            .duration0 = 0.3 * config->resolution / 1000000,
            .level1 = 0,
            .duration1 = 0.9 * config->resolution / 1000000,
        },
        .bit1 = {
            .level0 = 1,
            .duration0 = 0.9 * config->resolution / 1000000,
            .level1 = 0,
            .duration1 = 0.3 * config->resolution / 1000000,
        },
        .flags.msb_first = 1,
    };
    ESP_GOTO_ON_ERROR(rmt_new_bytes_encoder(&bytes_config, &ws2812->bytes_encoder),
                      err, TAG, "create bytes encoder failed");

    rmt_copy_encoder_config_t copy_config = {};
    ESP_GOTO_ON_ERROR(rmt_new_copy_encoder(&copy_config, &ws2812->copy_encoder),
                      err, TAG, "create copy encoder failed");

    uint32_t reset_ticks = config->resolution / 1000000 * 50 / 2;
    ws2812->reset_code = (rmt_symbol_word_t) {
        .level0 = 0,
        .duration0 = reset_ticks,
        .level1 = 0,
        .duration1 = reset_ticks,
    };

    *ret_encoder = &ws2812->base;
    return ESP_OK;

err:
    if (ws2812) {
        if (ws2812->bytes_encoder) {
            rmt_del_encoder(ws2812->bytes_encoder);
        }
        if (ws2812->copy_encoder) {
            rmt_del_encoder(ws2812->copy_encoder);
        }
        free(ws2812);
    }
    return ret;
}
