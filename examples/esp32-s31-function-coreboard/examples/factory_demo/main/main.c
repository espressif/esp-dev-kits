/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 */

#include "esp_app_desc.h"
#include "esp_err.h"
#include "esp_log.h"
#include "factory_audio.h"
#include "factory_eth.h"
#include "factory_led.h"
#include "factory_usb.h"

static const char *TAG = "factory_demo";

void app_main(void)
{
    const esp_app_desc_t *app_desc = esp_app_get_description();
    ESP_LOGI(TAG, "Starting ESP32-S31-Function-CoreBoard factory demo (v%s)", app_desc->version);

    ESP_ERROR_CHECK(factory_led_start());
    ESP_ERROR_CHECK(factory_usb_start(factory_led_set_usb_present));

    /*
     * Initialize Ethernet before I2S/audio. Concurrent EMAC MPLL
     * reconfiguration and I2S clock setup can trip the interrupt WDT.
     */
    esp_err_t eth_ret = factory_eth_start(factory_led_set_eth_connected);
    if (eth_ret != ESP_OK) {
        ESP_LOGW(TAG, "Ethernet unavailable (%s), continue without link monitor",
                 esp_err_to_name(eth_ret));
    }

    ESP_ERROR_CHECK(factory_audio_loopback_start());
    ESP_LOGI(TAG, "Factory demo is ready");
}
