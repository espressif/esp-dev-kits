/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 */

#include "factory_ui.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>
#include "bundle_gsp.h"
#include "esp_log.h"

#define UI_COLOR_CARD_DEFAULT     (0x17426AU)
#define UI_COLOR_CARD_OK          (0x124B38U)
#define UI_COLOR_CARD_WARN        (0x5A4412U)
#define UI_COLOR_CARD_ERROR       (0x582026U)
#define UI_COLOR_BTN_IDLE         (0x1A2D43U)

static const char *TAG = "factory_ui";

static esp_err_t (*const s_led_button_set_color[FACTORY_BOARD_BUTTON_COUNT])(esp_gsp_handle_t, uint32_t) = {
    gsp_factory_led_0_set_color,
    gsp_factory_led_1_set_color,
    gsp_factory_led_2_set_color,
    gsp_factory_led_3_set_color,
};

static uint16_t rgb888_to_rgb565(uint32_t rgb)
{
    return (uint16_t)(((rgb >> 8) & 0xF800U) | ((rgb >> 5) & 0x07E0U) | ((rgb >> 3) & 0x001FU));
}

static const char *audio_state_label(factory_audio_state_t state)
{
    switch (state) {
    case FACTORY_AUDIO_STATE_IDLE:
        return "Idle";
    case FACTORY_AUDIO_STATE_RECORDING:
        return "Recording";
    case FACTORY_AUDIO_STATE_PLAYING:
        return "Playing";
    case FACTORY_AUDIO_STATE_ERROR:
        return "Error";
    default:
        return "Unknown";
    }
}

static const char *audio_button_label(factory_audio_state_t state)
{
    switch (state) {
    case FACTORY_AUDIO_STATE_RECORDING:
        return "Recording";
    case FACTORY_AUDIO_STATE_PLAYING:
        return "Stop";
    case FACTORY_AUDIO_STATE_ERROR:
        return "Reset";
    case FACTORY_AUDIO_STATE_IDLE:
    default:
        return "Record";
    }
}

static const char *camera_short_status(factory_camera_state_t state)
{
    switch (state) {
    case FACTORY_CAMERA_STATE_STARTING:
        return "WAIT";
    case FACTORY_CAMERA_STATE_PREVIEW:
        return "OK";
    case FACTORY_CAMERA_STATE_ERROR:
        return "ERR";
    default:
        return "IDLE";
    }
}

static uint32_t sd_card_color(const char *sd_status)
{
    if (strcmp(sd_status, "OK") == 0) {
        return UI_COLOR_CARD_OK;
    }
    if (strstr(sd_status, "failed")) {
        return UI_COLOR_CARD_ERROR;
    }
    return UI_COLOR_CARD_DEFAULT;
}

static uint32_t usb_card_color(factory_usb_hid_state_t state)
{
    switch (state) {
    case FACTORY_USB_HID_STATE_CONNECTED:
        return UI_COLOR_CARD_OK;
    case FACTORY_USB_HID_STATE_WAITING:
        return UI_COLOR_CARD_WARN;
    case FACTORY_USB_HID_STATE_ERROR:
        return UI_COLOR_CARD_ERROR;
    default:
        return UI_COLOR_CARD_DEFAULT;
    }
}

void factory_ui_update_status(esp_gsp_handle_t ui, const factory_ui_services_t *svc)
{
    factory_audio_snapshot_t audio = {0};
    factory_board_snapshot_t board = {0};
    factory_camera_snapshot_t camera = {0};
    factory_usb_hid_snapshot_t usb = {0};

    factory_audio_get_snapshot(svc->audio, &audio);
    factory_board_get_snapshot(svc->board, &board);
    factory_camera_get_snapshot(svc->camera, &camera);
    factory_usb_hid_get_snapshot(svc->usb_hid, &usb);

    /* Audio card */
    gsp_factory_audio_button_set_text(ui, audio_button_label(audio.state));
    gsp_factory_audio_status_set_text(ui, audio_state_label(audio.state));
    gsp_factory_audio_progress_set_value(ui, (int32_t)audio.progress);

    /* Camera card */
    char text[160];
    snprintf(text, sizeof(text), "CAM: %s\n%" PRIu32 "x%" PRIu32,
             camera_short_status(camera.state),
             camera.frame_width ? camera.frame_width : FACTORY_CAMERA_PREVIEW_WIDTH,
             camera.frame_height ? camera.frame_height : FACTORY_CAMERA_PREVIEW_HEIGHT);
    gsp_factory_camera_status_set_text(ui, text);

    /* Storage card */
    gsp_factory_storage_card_set_color(ui, rgb888_to_rgb565(sd_card_color(board.sd_status)));
    gsp_factory_storage_status_set_text(ui, board.sd_status);

    /* USB HID card */
    gsp_factory_usb_card_set_color(ui, rgb888_to_rgb565(usb_card_color(usb.state)));
    snprintf(text, sizeof(text), "%s: %s", usb.device, usb.status);
    gsp_factory_usb_status_set_text(ui, text);
    snprintf(text, sizeof(text), "Input:%" PRIu32 "  %s", usb.input_count, usb.last_input);
    gsp_factory_usb_input_set_text(ui, text);

    /* Buttons & LED card */
    for (int i = 0; i < FACTORY_BOARD_BUTTON_COUNT; i++) {
        const bool active = board.hw_pressed[i] || board.active_led_button == i;
        const uint32_t color = active ? factory_board_button_ui_color(i) : UI_COLOR_BTN_IDLE;
        s_led_button_set_color[i](ui, rgb888_to_rgb565(color));
    }
    snprintf(text, sizeof(text), "%s | LED: %s", board.button_status, board.led_name);
    gsp_factory_button_status_set_text(ui, text);
}

void factory_ui_submit_camera_frame(esp_gsp_handle_t ui, factory_camera_t *camera)
{
    factory_camera_preview_t *preview = factory_camera_take_preview(camera);
    if (!preview) {
        return;
    }

    esp_gsp_canvas_frame_t frame = ESP_GSP_CANVAS_FRAME_INIT();
    frame.pixels = preview->pixels;
    frame.size_bytes = FACTORY_CAMERA_PREVIEW_BYTES;
    frame.stride_bytes = FACTORY_CAMERA_PREVIEW_STRIDE;
    frame.on_release = factory_camera_release_preview;
    frame.release_ctx = preview;

    esp_gsp_err_t ret = gsp_factory_camera_preview_canvas_try_submit_frame(ui, &frame);
    if (ret == ESP_GSP_OK) {
        factory_camera_preview_submitted(camera);
    } else {
        factory_camera_release_preview(preview);
        if (ret != ESP_GSP_ERR_TIMEOUT) {
            ESP_LOGW(TAG, "Submit camera preview failed (%d)", ret);
        }
    }
}
