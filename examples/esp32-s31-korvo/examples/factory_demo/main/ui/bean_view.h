/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 */

#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "esp_gsp.h"

#ifdef __cplusplus
extern "C" {
#endif

#define BEAN_VIEW_SIZE 288
#define BEAN_VIEW_BUFFER_COUNT 2
#define BEAN_VIEW_PIXELS (BEAN_VIEW_SIZE * BEAN_VIEW_SIZE)

typedef struct {
    uint16_t *pixels;
    uint16_t *backdrop;
    float yaw;
    float pitch;
    float vel_yaw;
    float vel_pitch;
    float phase;
    int32_t last_x;
    int32_t last_y;
    uint8_t model;
    uint8_t light_rig;
    uint8_t cached_backdrop_rig;
    uint8_t telemetry_div;
    bool busy[BEAN_VIEW_BUFFER_COUNT];
    bool dirty;
    bool active;
    bool tracking;
    bool pointer_down;
    bool wireframe;
    bool auto_spin;
} bean_view_t;

/** @brief Render the active view when a canvas buffer is free. */
esp_gsp_err_t bean_view_refresh(esp_gsp_handle_t ui, bean_view_t *view);

/** @brief Handle scene transitions and controls for the 3D view. */
esp_gsp_err_t bean_view_event(esp_gsp_handle_t ui, bean_view_t *view, const esp_gsp_event_t *event);

/** @brief Consume model drags so they do not trigger a page swipe. */
bool bean_view_intercept(esp_gsp_handle_t ui, int32_t x, int32_t y, bool pressed, void *user_ctx);

#ifdef __cplusplus
}
#endif
