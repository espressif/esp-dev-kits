/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "usb/hid_host.h"
#include "usb/hid_usage_keyboard.h"

#ifdef __cplusplus
extern "C" {
#endif

#define FACTORY_USB_HID_MAX_INTERFACES  (8)

typedef enum {
    FACTORY_USB_HID_STATE_IDLE = 0,
    FACTORY_USB_HID_STATE_WAITING,
    FACTORY_USB_HID_STATE_CONNECTED,
    FACTORY_USB_HID_STATE_DISCONNECTED,
    FACTORY_USB_HID_STATE_ERROR,
} factory_usb_hid_state_t;

typedef struct {
    factory_usb_hid_state_t state;
    uint32_t input_count;
    char device[24];
    char last_input[64];
    char status[96];
} factory_usb_hid_snapshot_t;

typedef struct {
    hid_host_device_handle_t handle;
    hid_protocol_t protocol;
    bool started;
    bool report_error;
    uint8_t prev_keys[HID_KEYBOARD_KEY_MAX];
    int mouse_x;
    int mouse_y;
} factory_usb_hid_interface_t;

typedef struct {
    SemaphoreHandle_t lock;
    QueueHandle_t event_queue;
    factory_usb_hid_snapshot_t snapshot;
    factory_usb_hid_interface_t interfaces[FACTORY_USB_HID_MAX_INTERFACES];
} factory_usb_hid_t;

/** @brief Start the USB host task to monitor HID interfaces and input reports. */
esp_err_t factory_usb_hid_init(factory_usb_hid_t *hid);

/** @brief Copy the current device status and last input under the HID lock. */
void factory_usb_hid_get_snapshot(factory_usb_hid_t *hid, factory_usb_hid_snapshot_t *snapshot);

#ifdef __cplusplus
}
#endif
