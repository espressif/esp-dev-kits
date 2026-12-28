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

typedef void (*factory_usb_presence_cb_t)(bool present);

/**
 * @brief Start the USB OTG Host hot-plug presence monitor.
 *
 * @param[in] on_presence_change Optional callback invoked on first device attach and last device removal.
 */
esp_err_t factory_usb_start(factory_usb_presence_cb_t on_presence_change);

#ifdef __cplusplus
}
#endif
