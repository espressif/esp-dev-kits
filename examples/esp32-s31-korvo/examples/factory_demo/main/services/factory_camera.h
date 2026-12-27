/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "driver/ppa.h"
#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FACTORY_CAMERA_PREVIEW_WIDTH    (240)
#define FACTORY_CAMERA_PREVIEW_HEIGHT   (240)
#define FACTORY_CAMERA_PREVIEW_STRIDE   (FACTORY_CAMERA_PREVIEW_WIDTH * sizeof(uint16_t))
#define FACTORY_CAMERA_PREVIEW_BYTES    (FACTORY_CAMERA_PREVIEW_STRIDE * FACTORY_CAMERA_PREVIEW_HEIGHT)
#define FACTORY_CAMERA_PREVIEW_BUFFERS  (3)

typedef enum {
    FACTORY_CAMERA_STATE_IDLE = 0,
    FACTORY_CAMERA_STATE_STARTING,
    FACTORY_CAMERA_STATE_PREVIEW,
    FACTORY_CAMERA_STATE_ERROR,
} factory_camera_state_t;

typedef struct {
    factory_camera_state_t state;
    uint32_t frame_width;
    uint32_t frame_height;
    uint32_t frame_count;
} factory_camera_snapshot_t;

typedef struct {
    QueueHandle_t free_queue;
    void *pixels;
} factory_camera_preview_t;

typedef struct {
    SemaphoreHandle_t lock;
    TaskHandle_t task;
    QueueHandle_t free_previews;
    factory_camera_preview_t previews[FACTORY_CAMERA_PREVIEW_BUFFERS];
    factory_camera_preview_t *ready_preview;
    bool capture_enabled;
    int64_t preview_started_us;
    int64_t preview_deadline_us;
    factory_camera_snapshot_t snapshot;
    ppa_client_handle_t ppa_srm;
    void *source_buf;
} factory_camera_t;

/** @brief Allocate the preview buffer pool and initialize its free queue. */
esp_err_t factory_camera_init(factory_camera_t *camera);

/** @brief Take the pending frame or return NULL. Release each frame exactly once. */
factory_camera_preview_t *factory_camera_take_preview(factory_camera_t *camera);

/** @brief Return a frame to its pool after canvas release or a failed submission. */
void factory_camera_release_preview(void *ctx);

/** @brief Start the capture task so the camera can warm up before UI initialization. */
esp_err_t factory_camera_start_preview(factory_camera_t *camera);

/** @brief Wait for the first captured frame, measuring the timeout from started_at. */
esp_err_t factory_camera_wait_first_frame(factory_camera_t *camera, TickType_t started_at, uint32_t timeout_ms);

/** @brief Enable or pause capture and discard any frame from the previous scene. */
void factory_camera_set_preview_enabled(factory_camera_t *camera, bool enabled);

/** @brief Renew the preview timeout only after the canvas accepts a frame. */
void factory_camera_preview_submitted(factory_camera_t *camera);

/** @brief Copy the capture status and report a stalled preview without stopping capture. */
void factory_camera_get_snapshot(factory_camera_t *camera, factory_camera_snapshot_t *snapshot);

#ifdef __cplusplus
}
#endif
