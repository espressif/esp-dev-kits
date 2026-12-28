/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "factory_usb_hid.h"

#include <stdio.h>
#include <string.h>
#include "esp_check.h"
#include "esp_intr_alloc.h"
#include "esp_log.h"
#include "usb/hid_usage_mouse.h"
#include "usb/usb_host.h"

#define USB_HID_EVENT_QUEUE_LEN       (10)
#define USB_HID_TASK_STACK            (4096)
/* Keep USB host processing above camera/display/audio so enumeration is not starved. */
#define USB_HID_USB_TASK_PRIORITY     (7)
#define USB_HID_APP_TASK_PRIORITY     (6)
#define USB_HID_DRIVER_TASK_PRIORITY  (7)

typedef struct {
    hid_host_device_handle_t handle;
    hid_host_driver_event_t event;
} factory_usb_hid_event_t;

static const char *TAG = "factory_usb_hid";

static const char *hid_device_name(hid_protocol_t proto)
{
    switch (proto) {
    case HID_PROTOCOL_KEYBOARD:
        return "Keyboard";
    case HID_PROTOCOL_MOUSE:
        return "Mouse";
    default:
        return "Generic";
    }
}

static void hid_set_status(factory_usb_hid_t *hid, factory_usb_hid_state_t state,
                           const char *device, const char *status)
{
    xSemaphoreTake(hid->lock, portMAX_DELAY);
    hid->snapshot.state = state;
    if (device) {
        strlcpy(hid->snapshot.device, device, sizeof(hid->snapshot.device));
    }
    if (status) {
        strlcpy(hid->snapshot.status, status, sizeof(hid->snapshot.status));
    }
    xSemaphoreGive(hid->lock);
}

/* A composite device may expose several interfaces. Each owns its input history.
 * The lock protects the slots and dashboard together. Never hold it across USB calls. */
static factory_usb_hid_interface_t *hid_find_locked(factory_usb_hid_t *hid, hid_host_device_handle_t handle)
{
    for (size_t i = 0; i < FACTORY_USB_HID_MAX_INTERFACES; i++) {
        if (hid->interfaces[i].handle == handle) {
            return &hid->interfaces[i];
        }
    }
    return NULL;
}

static void hid_show_connected(factory_usb_hid_snapshot_t *snapshot, hid_protocol_t protocol)
{
    snapshot->state = FACTORY_USB_HID_STATE_CONNECTED;
    strlcpy(snapshot->device, hid_device_name(protocol), sizeof(snapshot->device));
    strlcpy(snapshot->status, "Connected", sizeof(snapshot->status));
    snapshot->last_input[0] = '\0';
}

static bool hid_interface_unavailable(factory_usb_hid_t *hid, hid_host_device_handle_t handle,
                                      const char *error, bool remove)
{
    xSemaphoreTake(hid->lock, portMAX_DELAY);
    factory_usb_hid_interface_t *slot = hid_find_locked(hid, handle);
    if (slot) {
        factory_usb_hid_snapshot_t *snapshot = &hid->snapshot;
        snapshot->state = error ? FACTORY_USB_HID_STATE_ERROR : FACTORY_USB_HID_STATE_DISCONNECTED;
        strlcpy(snapshot->device, hid_device_name(slot->protocol), sizeof(snapshot->device));
        strlcpy(snapshot->status, error ? error : "Disconnected", sizeof(snapshot->status));
        snapshot->last_input[0] = '\0';
        if (remove) {
            *slot = (factory_usb_hid_interface_t){0};
        } else {
            slot->report_error = true;
        }

        /* Prefer a working interface. If only failed ones remain, keep the error visible. */
        for (size_t i = 0; i < FACTORY_USB_HID_MAX_INTERFACES; i++) {
            const factory_usb_hid_interface_t *other = &hid->interfaces[i];
            if (!other->started || other == slot) {
                continue;
            }
            if (!other->report_error) {
                hid_show_connected(snapshot, other->protocol);
                break;
            }
            snapshot->state = FACTORY_USB_HID_STATE_ERROR;
            strlcpy(snapshot->device, hid_device_name(other->protocol), sizeof(snapshot->device));
            strlcpy(snapshot->status, "Input error", sizeof(snapshot->status));
        }
    }
    xSemaphoreGive(hid->lock);
    return slot != NULL;
}

static void hid_handle_keyboard_report(factory_usb_hid_snapshot_t *snapshot, factory_usb_hid_interface_t *slot,
                                       const uint8_t *data, size_t length)
{
    if (length < sizeof(hid_keyboard_input_report_boot_t)) {
        return;
    }

    const hid_keyboard_input_report_boot_t *report = (const hid_keyboard_input_report_boot_t *)data;
    for (size_t i = 0; i < HID_KEYBOARD_KEY_MAX; i++) {
        const uint8_t key = report->key[i];
        if (key > HID_KEY_ERROR_UNDEFINED && !memchr(slot->prev_keys, key, sizeof(slot->prev_keys))) {
            snapshot->input_count++;
            snprintf(snapshot->last_input, sizeof(snapshot->last_input), "Key code: 0x%02x", key);
        }
    }
    memcpy(slot->prev_keys, report->key, sizeof(slot->prev_keys));
}

static void hid_handle_mouse_report(factory_usb_hid_snapshot_t *snapshot, factory_usb_hid_interface_t *slot,
                                    const uint8_t *data, size_t length)
{
    if (length < sizeof(hid_mouse_input_report_boot_t)) {
        return;
    }

    const hid_mouse_input_report_boot_t *report = (const hid_mouse_input_report_boot_t *)data;
    slot->mouse_x += report->x_displacement;
    slot->mouse_y += report->y_displacement;
    snapshot->input_count++;
    snprintf(snapshot->last_input, sizeof(snapshot->last_input), "Mouse: x=%d y=%d L=%d R=%d",
             slot->mouse_x, slot->mouse_y, report->buttons.button1, report->buttons.button2);
}

static void hid_handle_report(factory_usb_hid_t *hid, hid_host_device_handle_t handle,
                              const uint8_t *data, size_t length)
{
    xSemaphoreTake(hid->lock, portMAX_DELAY);
    factory_usb_hid_interface_t *slot = hid_find_locked(hid, handle);
    if (slot) {
        factory_usb_hid_snapshot_t *snapshot = &hid->snapshot;
        const uint32_t previous_count = snapshot->input_count;
        switch (slot->protocol) {
        case HID_PROTOCOL_KEYBOARD:
            hid_handle_keyboard_report(snapshot, slot, data, length);
            break;
        case HID_PROTOCOL_MOUSE:
            hid_handle_mouse_report(snapshot, slot, data, length);
            break;
        default:
            snapshot->input_count++;
            snprintf(snapshot->last_input, sizeof(snapshot->last_input), "Generic report: %u bytes", (unsigned)length);
            break;
        }
        if (snapshot->input_count != previous_count) {
            slot->report_error = false;
            snapshot->state = FACTORY_USB_HID_STATE_CONNECTED;
            strlcpy(snapshot->device, hid_device_name(slot->protocol), sizeof(snapshot->device));
            strlcpy(snapshot->status, "Input", sizeof(snapshot->status));
        }
    }
    xSemaphoreGive(hid->lock);
}

static void hid_interface_cb(hid_host_device_handle_t handle,
                             const hid_host_interface_event_t event, void *arg)
{
    factory_usb_hid_t *hid = arg;
    uint8_t data[64] = {0};
    size_t data_length = 0;

    switch (event) {
    case HID_HOST_INTERFACE_EVENT_INPUT_REPORT:
        if (hid_host_device_get_raw_input_report_data(handle, data, sizeof(data), &data_length) != ESP_OK) {
            hid_interface_unavailable(hid, handle, "Report failed", false);
            return;
        }
        hid_handle_report(hid, handle, data, data_length);
        break;
    case HID_HOST_INTERFACE_EVENT_DISCONNECTED:
        hid_interface_unavailable(hid, handle, NULL, true);
        ESP_LOGI(TAG, "HID interface disconnected");
        ESP_ERROR_CHECK_WITHOUT_ABORT(hid_host_device_close(handle));
        break;
    case HID_HOST_INTERFACE_EVENT_TRANSFER_ERROR:
        hid_interface_unavailable(hid, handle, "Transfer error", false);
        break;
    default:
        ESP_LOGW(TAG, "Unhandled HID interface event: %d", event);
        break;
    }
}

static esp_err_t hid_start_interface(hid_host_device_handle_t handle, const hid_host_dev_params_t *params)
{
    if (params->sub_class == HID_SUBCLASS_BOOT_INTERFACE) {
        ESP_RETURN_ON_ERROR(hid_class_request_set_protocol(handle, HID_REPORT_PROTOCOL_BOOT),
                            TAG, "HID boot protocol request failed");
        if (params->proto == HID_PROTOCOL_KEYBOARD) {
            ESP_RETURN_ON_ERROR(hid_class_request_set_idle(handle, 0, 0), TAG, "HID idle request failed");
        }
    }
    return hid_host_device_start(handle);
}

static void hid_handle_device_event(factory_usb_hid_t *hid, hid_host_device_handle_t handle,
                                    hid_host_driver_event_t event)
{
    /* A device can disappear while its connection event is still queued. */
    hid_host_dev_params_t params;
    if (event != HID_HOST_DRIVER_EVENT_CONNECTED || hid_host_device_get_params(handle, &params) != ESP_OK) {
        return;
    }

    /* Reserve before open, since disconnect can arrive during the class requests. */
    xSemaphoreTake(hid->lock, portMAX_DELAY);
    if (hid_find_locked(hid, handle)) {
        xSemaphoreGive(hid->lock);
        return;
    }
    factory_usb_hid_interface_t *slot = hid_find_locked(hid, NULL);
    if (!slot) {
        xSemaphoreGive(hid->lock);
        ESP_LOGW(TAG, "HID interface limit reached");
        return;
    }
    slot->handle = handle;
    slot->protocol = params.sub_class == HID_SUBCLASS_BOOT_INTERFACE ? params.proto : HID_PROTOCOL_NONE;
    xSemaphoreGive(hid->lock);

    const hid_host_device_config_t dev_cfg = {
        .callback = hid_interface_cb,
        .callback_arg = hid,
    };
    esp_err_t ret = hid_host_device_open(handle, &dev_cfg);
    const bool opened = ret == ESP_OK;
    if (opened) {
        ret = hid_start_interface(handle, &params);
    }
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "HID interface unavailable (%s)", esp_err_to_name(ret));
        if (hid_interface_unavailable(hid, handle, "Setup failed", true) && opened) {
            ESP_ERROR_CHECK_WITHOUT_ABORT(hid_host_device_close(handle));
        }
        return;
    }

    xSemaphoreTake(hid->lock, portMAX_DELAY);
    if (slot->handle != handle) {
        xSemaphoreGive(hid->lock);
        return;
    }
    slot->started = true;
    if (!slot->report_error) {
        hid_show_connected(&hid->snapshot, slot->protocol);
    }
    xSemaphoreGive(hid->lock);
    ESP_LOGI(TAG, "HID interface started (%s)", hid_device_name(params.proto));
}

static void hid_driver_cb(hid_host_device_handle_t handle,
                          const hid_host_driver_event_t event, void *arg)
{
    factory_usb_hid_t *hid = arg;
    const factory_usb_hid_event_t queued = {
        .handle = handle,
        .event = event,
    };
    if (hid && hid->event_queue && xQueueSend(hid->event_queue, &queued, 0) != pdTRUE) {
        ESP_LOGW(TAG, "Drop HID driver event (queue full, event=%d)", event);
    }
}

static void usb_hid_app_task(void *arg)
{
    factory_usb_hid_t *hid = arg;
    factory_usb_hid_event_t event;
    for (;;) {
        if (xQueueReceive(hid->event_queue, &event, portMAX_DELAY) == pdTRUE) {
            hid_handle_device_event(hid, event.handle, event.event);
        }
    }
}

static void usb_host_lib_task(void *arg)
{
    factory_usb_hid_t *hid = arg;
    const usb_host_config_t host_cfg = {
        .skip_phy_setup = false,
        .intr_flags = ESP_INTR_FLAG_LOWMED,
    };
    if (usb_host_install(&host_cfg) != ESP_OK) {
        hid_set_status(hid, FACTORY_USB_HID_STATE_ERROR, NULL, "USB host install failed");
        vTaskDelete(NULL);
        return;
    }
    ESP_LOGI(TAG, "USB host installed");

    const hid_host_driver_config_t driver_cfg = {
        .create_background_task = true,
        .task_priority = USB_HID_DRIVER_TASK_PRIORITY,
        .stack_size = USB_HID_TASK_STACK,
        .core_id = 0,
        .callback = hid_driver_cb,
        .callback_arg = hid,
    };
    if (hid_host_install(&driver_cfg) != ESP_OK) {
        hid_set_status(hid, FACTORY_USB_HID_STATE_ERROR, NULL, "HID driver install failed");
        ESP_ERROR_CHECK_WITHOUT_ABORT(usb_host_uninstall());
        vTaskDelete(NULL);
        return;
    }
    ESP_LOGI(TAG, "USB HID host initialized");
    hid_set_status(hid, FACTORY_USB_HID_STATE_WAITING, "None", "Waiting for HID device");

    /* Class requests run in their own task so the host can keep processing events. */
    if (xTaskCreate(usb_hid_app_task, "factory_usb_hid", USB_HID_TASK_STACK,
                    hid, USB_HID_APP_TASK_PRIORITY, NULL) != pdPASS) {
        hid_set_status(hid, FACTORY_USB_HID_STATE_ERROR, NULL, "HID task create failed");
        ESP_ERROR_CHECK_WITHOUT_ABORT(hid_host_uninstall());
        ESP_ERROR_CHECK_WITHOUT_ABORT(usb_host_uninstall());
        vTaskDelete(NULL);
        return;
    }
    for (;;) {
        uint32_t event_flags = 0;
        (void)usb_host_lib_handle_events(portMAX_DELAY, &event_flags);
    }
}

esp_err_t factory_usb_hid_init(factory_usb_hid_t *hid)
{
    ESP_RETURN_ON_FALSE(hid, ESP_ERR_INVALID_ARG, TAG, "hid handle is null");
    memset(hid, 0, sizeof(*hid));

    hid->lock = xSemaphoreCreateMutex();
    hid->event_queue = xQueueCreate(USB_HID_EVENT_QUEUE_LEN, sizeof(factory_usb_hid_event_t));
    if (!hid->lock || !hid->event_queue) {
        goto err;
    }

    hid->snapshot.state = FACTORY_USB_HID_STATE_IDLE;
    strlcpy(hid->snapshot.device, "None", sizeof(hid->snapshot.device));
    strlcpy(hid->snapshot.status, "Starting USB HID host", sizeof(hid->snapshot.status));
    strlcpy(hid->snapshot.last_input, "No input", sizeof(hid->snapshot.last_input));

    if (xTaskCreatePinnedToCore(usb_host_lib_task, "usb_events", USB_HID_TASK_STACK,
                                hid, USB_HID_USB_TASK_PRIORITY, NULL, 0) != pdPASS) {
        goto err;
    }

    return ESP_OK;

err:
    if (hid->event_queue) {
        vQueueDelete(hid->event_queue);
        hid->event_queue = NULL;
    }
    if (hid->lock) {
        vSemaphoreDelete(hid->lock);
        hid->lock = NULL;
    }
    ESP_LOGE(TAG, "USB HID service allocation failed");
    return ESP_ERR_NO_MEM;
}

void factory_usb_hid_get_snapshot(factory_usb_hid_t *hid, factory_usb_hid_snapshot_t *snapshot)
{
    if (!hid || !snapshot || !hid->lock) {
        return;
    }

    xSemaphoreTake(hid->lock, portMAX_DELAY);
    *snapshot = hid->snapshot;
    xSemaphoreGive(hid->lock);
}
