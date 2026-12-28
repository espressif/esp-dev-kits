/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 */

#pragma once

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Start the real-time ES8311 microphone-to-speaker loopback task.
 */
esp_err_t factory_audio_loopback_start(void);

#ifdef __cplusplus
}
#endif
