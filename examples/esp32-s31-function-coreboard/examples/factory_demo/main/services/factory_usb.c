/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 */

#include "factory_usb.h"

#include "esp_check.h"
#include "esp_intr_alloc.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "usb/usb_host.h"

#define USB_LIB_TASK_STACK          (4096)
#define USB_LIB_TASK_PRIORITY       (2)

static const char *TAG = "factory_usb";
static factory_usb_presence_cb_t s_presence_cb;

static void usb_lib_task(void *arg)
{
    (void)arg;
    bool present = false;

    for (;;) {
        ESP_ERROR_CHECK(usb_host_lib_handle_events(portMAX_DELAY, NULL));

        /* The indicator only needs the first enumerated device, not an open handle. */
        uint8_t address;
        int count;
        ESP_ERROR_CHECK(usb_host_device_addr_list_fill(1, &address, &count));
        if (present == (count > 0)) {
            continue;
        }
        present = count > 0;
        if (present) {
            ESP_LOGI(TAG, "USB device connected (addr=%u)", address);
        } else {
            ESP_LOGI(TAG, "USB device disconnected");
        }
        if (s_presence_cb) {
            s_presence_cb(present);
        }
    }
}

esp_err_t factory_usb_start(factory_usb_presence_cb_t on_presence_change)
{
    const usb_host_config_t host_cfg = {
        .intr_flags = ESP_INTR_FLAG_LOWMED,
    };
    ESP_RETURN_ON_ERROR(usb_host_install(&host_cfg), TAG, "USB host install failed");
    s_presence_cb = on_presence_change;
    BaseType_t ok = xTaskCreatePinnedToCore(usb_lib_task, "usb_lib", USB_LIB_TASK_STACK,
                                            NULL, USB_LIB_TASK_PRIORITY, NULL, 0);
    if (ok != pdPASS) {
        usb_host_uninstall();
        ESP_LOGE(TAG, "USB lib task create failed");
        return ESP_ERR_NO_MEM;
    }

    ESP_LOGI(TAG, "USB presence monitor ready");
    return ESP_OK;
}
