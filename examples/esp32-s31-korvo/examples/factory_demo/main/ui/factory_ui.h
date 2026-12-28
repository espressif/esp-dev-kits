/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 */

#pragma once

#include "esp_gsp.h"
#include "factory_audio.h"
#include "factory_board.h"
#include "factory_camera.h"
#include "factory_usb_hid.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    factory_audio_t *audio;
    factory_board_t *board;
    factory_camera_t *camera;
    factory_usb_hid_t *usb_hid;
} factory_ui_services_t;

/**
 * @brief Refresh all status cards and indicators on the Factory Demo screen.
 */
void factory_ui_update_status(esp_gsp_handle_t ui, const factory_ui_services_t *svc);

/**
 * @brief Submit the latest ready camera preview frame to the Factory Demo canvas.
 */
void factory_ui_submit_camera_frame(esp_gsp_handle_t ui, factory_camera_t *camera);

#ifdef __cplusplus
}
#endif
