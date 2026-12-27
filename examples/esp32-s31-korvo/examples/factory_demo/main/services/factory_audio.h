/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "esp_codec_dev.h"
#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    FACTORY_AUDIO_STATE_IDLE = 0,
    FACTORY_AUDIO_STATE_RECORDING,
    FACTORY_AUDIO_STATE_PLAYING,
    FACTORY_AUDIO_STATE_ERROR,
} factory_audio_state_t;

typedef struct {
    factory_audio_state_t state;
    unsigned progress;
} factory_audio_snapshot_t;

typedef struct {
    SemaphoreHandle_t lock;
    TaskHandle_t task;
    esp_codec_dev_handle_t mic;
    esp_codec_dev_handle_t speaker;
    uint8_t *buffer;
    uint8_t *chunk;
    unsigned progress;
    bool stop_requested;
    bool initialized;
    factory_audio_state_t state;
} factory_audio_t;

/** @brief Initialize the codec and start the recording and playback task. */
esp_err_t factory_audio_init(factory_audio_t *audio);

/** @brief Start a recording, stop playback, or clear an error. Ignore taps while recording. */
void factory_audio_toggle(factory_audio_t *audio);

/** @brief Copy the current audio state and progress for the UI. */
void factory_audio_get_snapshot(factory_audio_t *audio, factory_audio_snapshot_t *snapshot);

#ifdef __cplusplus
}
#endif
