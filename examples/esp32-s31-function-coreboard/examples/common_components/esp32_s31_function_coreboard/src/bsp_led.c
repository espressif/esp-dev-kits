/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "bsp/esp32_s31_function_coreboard.h"
#include "esp_check.h"
#include "esp_log.h"
#include "led_strip.h"

#define BSP_LED_RMT_RESOLUTION_HZ     (10 * 1000 * 1000)

static const char *TAG = "bsp_led";

static led_strip_handle_t s_led_strip;

esp_err_t bsp_led_init(void)
{
    if (s_led_strip) {
        return ESP_OK;
    }

    const led_strip_config_t strip_cfg = {
        .strip_gpio_num = BSP_LED_WS2812,
        .max_leds = BSP_LED_NUM,
        .led_model = LED_MODEL_WS2812,
        .color_component_format = LED_STRIP_COLOR_COMPONENT_FMT_GRB,
        .flags = {
            .invert_out = false,
        },
    };
    const led_strip_rmt_config_t rmt_cfg = {
        .clk_src = RMT_CLK_SRC_DEFAULT,
        .resolution_hz = BSP_LED_RMT_RESOLUTION_HZ,
        .mem_block_symbols = 0,
        .flags = {
            .with_dma = false,
        },
    };

    ESP_RETURN_ON_ERROR(led_strip_new_rmt_device(&strip_cfg, &rmt_cfg, &s_led_strip),
                        TAG, "create WS2812 LED strip failed");
    esp_err_t ret = led_strip_clear(s_led_strip);
    if (ret != ESP_OK) {
        led_strip_del(s_led_strip);
        s_led_strip = NULL;
        return ret;
    }
    ESP_LOGI(TAG, "WS2812 LED initialized on GPIO%d", BSP_LED_WS2812);
    return ESP_OK;
}

esp_err_t bsp_led_set_rgb(bsp_led_t led, uint8_t red, uint8_t green, uint8_t blue)
{
    ESP_RETURN_ON_FALSE(led < BSP_LED_NUM, ESP_ERR_INVALID_ARG, TAG, "invalid LED index");
    ESP_RETURN_ON_ERROR(bsp_led_init(), TAG, "LED init failed");
    ESP_RETURN_ON_ERROR(led_strip_set_pixel(s_led_strip, led, red, green, blue),
                        TAG, "set LED pixel failed");
    return led_strip_refresh(s_led_strip);
}

esp_err_t bsp_led_clear(void)
{
    ESP_RETURN_ON_ERROR(bsp_led_init(), TAG, "LED init failed");
    return led_strip_clear(s_led_strip);
}
