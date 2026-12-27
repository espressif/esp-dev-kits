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

typedef struct {
    uint32_t drink;
    uint32_t brew_started_ms;
    uint32_t last_sample;
    uint32_t wave_next_ms;
    uint16_t scene;
    int32_t peak_bar;
    int32_t brew_temp;
    int32_t cup_ml;
    int32_t last_progress;
    uint8_t swipe_fx;
    uint8_t wave_step;
    bool preinfusion;
    bool double_shot;
    bool steam_visible;
    bool cards_flipped;
} coffee_demo_t;

/** @brief Update the drink selection, recipe and scene in response to UI events. */
esp_gsp_err_t coffee_demo_on_event(esp_gsp_handle_t ui, coffee_demo_t *demo,
                                   const esp_gsp_event_t *event, uint32_t now_ms);

/** @brief Update the active scene using elapsed time in milliseconds. */
void coffee_demo_refresh(esp_gsp_handle_t ui, coffee_demo_t *demo, uint32_t now_ms);

#ifdef __cplusplus
}
#endif
