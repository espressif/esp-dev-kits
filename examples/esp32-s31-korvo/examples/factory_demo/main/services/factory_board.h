/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 */

#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "bsp/esp32_s31_korvo.h"
#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FACTORY_BOARD_BUTTON_COUNT    (4)
#define FACTORY_BOARD_STATUS_LEN      (96)
#define FACTORY_BOARD_LED_NAME_LEN    (24)

typedef struct factory_board_t factory_board_t;

typedef struct {
    factory_board_t *board;
    int index;
} factory_board_btn_ctx_t;

typedef struct {
    bool hw_pressed[FACTORY_BOARD_BUTTON_COUNT];
    int active_led_button;
    char led_name[FACTORY_BOARD_LED_NAME_LEN];
    char button_status[FACTORY_BOARD_STATUS_LEN];
    char sd_status[FACTORY_BOARD_STATUS_LEN];
} factory_board_snapshot_t;

struct factory_board_t {
    SemaphoreHandle_t lock;
    TaskHandle_t sd_task;
    button_handle_t buttons[BSP_BUTTON_NUM];
    factory_board_btn_ctx_t btn_ctx[BSP_BUTTON_NUM];
    int button_count;
    factory_board_snapshot_t snapshot;
};

/** @brief Initialize the status LED and register the physical button callbacks. */
esp_err_t factory_board_init(factory_board_t *board);

/** @brief Start the worker that handles SD card checks outside the UI task. */
esp_err_t factory_board_start_sd_task(factory_board_t *board);

/** @brief Apply the selected LED color and record which input triggered the change. */
void factory_board_select_led_button(factory_board_t *board, int index, const char *source);

/** @brief Request an asynchronous read/write check on the SD card. */
void factory_board_trigger_sd_probe(factory_board_t *board);

/** @brief Copy the button, LED and SD card status under the board lock. */
void factory_board_get_snapshot(factory_board_t *board, factory_board_snapshot_t *snapshot);

/** @brief Return the RGB color for a button or the default color for an invalid index. */
uint32_t factory_board_button_ui_color(int index);

#ifdef __cplusplus
}
#endif
