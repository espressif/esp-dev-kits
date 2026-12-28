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

typedef void (*factory_eth_link_cb_t)(bool connected);

/**
 * @brief Initialize and start the on-board Gigabit Ethernet link monitor.
 *
 * Must be called before starting I2S/audio so EMAC MPLL setup completes first.
 *
 * @param[in] on_link_change Optional callback invoked on link up/down events.
 */
esp_err_t factory_eth_start(factory_eth_link_cb_t on_link_change);

#ifdef __cplusplus
}
#endif
