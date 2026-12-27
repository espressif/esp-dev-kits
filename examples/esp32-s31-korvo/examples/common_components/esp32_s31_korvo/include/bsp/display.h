/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief ESP32-S31-Korvo BSP display interface
 */

#pragma once

#include <stdint.h>
#include "esp_err.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_touch.h"

#ifdef __cplusplus
extern "C" {
#endif

/** @defgroup display Display
 *  @brief RGB LCD and touch BSP API
 *  @{
 */

#define BSP_LCD_H_RES                 (800)
#define BSP_LCD_V_RES                 (480)
#define BSP_LCD_PIXEL_CLOCK_HZ        (24 * 1000 * 1000)
#define BSP_LCD_DATA_WIDTH            (16)
#define BSP_LCD_BITS_PER_PIXEL        (16)

#define BSP_LCD_HSYNC_PULSE_WIDTH     (1)
#define BSP_LCD_HSYNC_BACK_PORCH      (40)
#define BSP_LCD_HSYNC_FRONT_PORCH     (20)
#define BSP_LCD_VSYNC_PULSE_WIDTH     (1)
#define BSP_LCD_VSYNC_BACK_PORCH      (10)
#define BSP_LCD_VSYNC_FRONT_PORCH     (5)

typedef enum {
    BSP_LCD_ROTATE_0,
    BSP_LCD_ROTATE_90,
    BSP_LCD_ROTATE_180,
    BSP_LCD_ROTATE_270,
} bsp_lcd_rotation_t;

/**
 * @brief Create the RGB panel or return the existing panel.
 *
 * @param[in] num_fbs Number of framebuffers, from 1 to ESP_RGB_LCD_PANEL_MAX_FB_NUM.
 * @param[out] ret_panel RGB panel handle.
 * @return ESP_OK on success, ESP_ERR_INVALID_STATE if the existing panel uses a different
 *         framebuffer count, or another ESP-IDF error code on failure.
 */
esp_err_t bsp_display_new(uint8_t num_fbs, esp_lcd_panel_handle_t *ret_panel);

/**
 * @brief Create the GT1151 touch controller or return the existing handle.
 *
 * @param[in] rotation Coordinate mapping applied only when the controller is first created.
 * @param[out] ret_touch Touch controller handle.
 * @return ESP_OK on success or an ESP-IDF error code on failure.
 */
esp_err_t bsp_touch_new(bsp_lcd_rotation_t rotation, esp_lcd_touch_handle_t *ret_touch);

/**
 * @brief Turn on LCD backlight if the control GPIO is available.
 */
esp_err_t bsp_display_backlight_on(void);

/**
 * @brief Turn off LCD backlight if the control GPIO is available.
 */
esp_err_t bsp_display_backlight_off(void);

/** @} */

#ifdef __cplusplus
}
#endif
