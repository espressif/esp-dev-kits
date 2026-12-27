/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 */

#include "factory_led.h"

#include <stdatomic.h>
#include <stdint.h>
#include "bsp/esp32_s31_function_coreboard.h"
#include "esp_check.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define LED_TASK_STACK              (2048)
#define LED_TASK_PRIORITY           (3)
#define LED_BRIGHTNESS              (20)     /* 0-255, kept dim for bench visibility */
#define LED_RAINBOW_STEP_MS         (20)     /* 20 ms/step -> ~7.2 s full hue cycle */
#define LED_USB_POLL_MS             (100)
#define LED_ETH_BLINK_MS            (300)
#define LED_ETH_YELLOW_R            (20)
#define LED_ETH_YELLOW_G            (14)
#define LED_ETH_YELLOW_B            (0)

static const char *TAG = "factory_led";

static atomic_bool s_eth_connected = false;
static atomic_bool s_usb_present = false;

/* Convert HSV (hue in [0, 359], saturation fixed at 255, val in [0, 255]) to RGB. */
static void hsv_to_rgb(uint16_t hue, uint8_t val, uint8_t *r, uint8_t *g, uint8_t *b)
{
    const uint8_t region = hue / 60;
    const uint32_t rem = (uint32_t)(hue % 60) * 255 / 60;
    const uint8_t q = (uint8_t)((uint32_t)val * (255 - rem) / 255);
    const uint8_t t = (uint8_t)((uint32_t)val * rem / 255);

    switch (region) {
    case 0:
        *r = val;
        *g = t;
        *b = 0;
        break;
    case 1:
        *r = q;
        *g = val;
        *b = 0;
        break;
    case 2:
        *r = 0;
        *g = val;
        *b = t;
        break;
    case 3:
        *r = 0;
        *g = q;
        *b = val;
        break;
    case 4:
        *r = t;
        *g = 0;
        *b = val;
        break;
    default:
        *r = val;
        *g = 0;
        *b = q;
        break;
    }
}

static void factory_led_task(void *arg)
{
    (void)arg;

    uint16_t hue = 0;
    bool eth_blink_on = false;

    for (;;) {
        if (atomic_load(&s_eth_connected)) {
            eth_blink_on = !eth_blink_on;
            if (eth_blink_on) {
                (void)bsp_led_set_rgb(BSP_LED_STATUS, LED_ETH_YELLOW_R, LED_ETH_YELLOW_G, LED_ETH_YELLOW_B);
            } else {
                (void)bsp_led_clear();
            }
            vTaskDelay(pdMS_TO_TICKS(LED_ETH_BLINK_MS));
        } else if (atomic_load(&s_usb_present)) {
            eth_blink_on = false;
            (void)bsp_led_set_rgb(BSP_LED_STATUS, 0, LED_BRIGHTNESS, 0);
            vTaskDelay(pdMS_TO_TICKS(LED_USB_POLL_MS));
        } else {
            eth_blink_on = false;
            uint8_t r = 0, g = 0, b = 0;
            hsv_to_rgb(hue, LED_BRIGHTNESS, &r, &g, &b);
            (void)bsp_led_set_rgb(BSP_LED_STATUS, r, g, b);
            hue = (uint16_t)((hue + 1U) % 360U);
            vTaskDelay(pdMS_TO_TICKS(LED_RAINBOW_STEP_MS));
        }
    }
}

esp_err_t factory_led_start(void)
{
    ESP_RETURN_ON_ERROR(bsp_led_init(), TAG, "LED init failed");

    BaseType_t ok = xTaskCreate(factory_led_task, "factory_led",
                                LED_TASK_STACK, NULL, LED_TASK_PRIORITY, NULL);
    ESP_RETURN_ON_FALSE(ok == pdPASS, ESP_ERR_NO_MEM, TAG, "LED task create failed");
    return ESP_OK;
}

void factory_led_set_eth_connected(bool connected)
{
    atomic_store(&s_eth_connected, connected);
}

void factory_led_set_usb_present(bool present)
{
    atomic_store(&s_usb_present, present);
}
