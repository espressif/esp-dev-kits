/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 */

#pragma once

#include <stdbool.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Start the WS2812 status LED indicator task.
 *
 * Priority order:
 *  1. Ethernet link up -> yellow blink
 *  2. USB device attached -> solid green
 *  3. Idle -> smooth HSV rainbow cycle
 */
esp_err_t factory_led_start(void);

/**
 * @brief Update the Ethernet link state reflected by the status LED.
 */
void factory_led_set_eth_connected(bool connected);

/**
 * @brief Update the USB device presence state reflected by the status LED.
 */
void factory_led_set_usb_present(bool present);

#ifdef __cplusplus
}
#endif
