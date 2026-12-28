/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief ESP BSP: ESP32-S31-Function-CoreBoard
 */

#pragma once

#include "driver/gpio.h"
#include "bsp/audio.h"
#include "bsp/ethernet.h"
#include "bsp/led.h"

#ifdef __cplusplus
extern "C" {
#endif

/**************************************************************************************************
 * BSP Board Name & Capabilities
 **************************************************************************************************/

#define BSP_BOARD_ESP32_S31_FUNCTION_COREBOARD

#define BSP_CAPS_AUDIO            1
#define BSP_CAPS_AUDIO_SPEAKER    1
#define BSP_CAPS_AUDIO_MIC        1
#define BSP_CAPS_ETHERNET         1
#define BSP_CAPS_LED              1

/**************************************************************************************************
 * Audio (ES8311 + NS4150B PA)
 **************************************************************************************************/

#define BSP_AUDIO_I2C_PORT        (I2C_NUM_1)
#define BSP_AUDIO_I2C_SDA         (GPIO_NUM_51)
#define BSP_AUDIO_I2C_SCL         (GPIO_NUM_50)
#define BSP_AUDIO_I2S_PORT        (I2S_NUM_0)
#define BSP_AUDIO_I2S_MCLK        (GPIO_NUM_52)
#define BSP_AUDIO_I2S_SCLK        (GPIO_NUM_53)
#define BSP_AUDIO_I2S_LRCLK       (GPIO_NUM_55)
#define BSP_AUDIO_I2S_DSIN        (GPIO_NUM_54)
#define BSP_AUDIO_I2S_SDOUT       (GPIO_NUM_56)
#define BSP_AUDIO_PA_CTRL         (GPIO_NUM_57)

/**************************************************************************************************
 * Addressable RGB LED (WS2812)
 **************************************************************************************************/

#define BSP_LED_WS2812            (GPIO_NUM_60)

#ifdef __cplusplus
}
#endif
