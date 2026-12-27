/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 */

#include "factory_audio.h"

#include <stdint.h>
#include "bsp/esp32_s31_function_coreboard.h"
#include "esp_check.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define AUDIO_TASK_STACK            (4096)
#define AUDIO_TASK_PRIORITY         (5)
#define LOOPBACK_CHUNK_BYTES        (4 * 1024)
#define LOOPBACK_MIC_GAIN_DB        (30.0f)
#define LOOPBACK_SPK_VOLUME         (70)
#define LOOPBACK_RETRY_DELAY_MS     (10)

static const char *TAG = "factory_audio";

static void factory_audio_task(void *arg)
{
    esp_codec_dev_handle_t codec = arg;
    static uint8_t samples[LOOPBACK_CHUNK_BYTES];
    enum { STARTING, RUNNING, FAILED } state = STARTING;

    for (;;) {
        int err = esp_codec_dev_read(codec, samples, sizeof(samples));
        if (err == ESP_CODEC_DEV_OK) {
            err = esp_codec_dev_write(codec, samples, sizeof(samples));
        }
        if (err != ESP_CODEC_DEV_OK) {
            if (state != FAILED) {
                ESP_LOGE(TAG, "Audio loopback transfer failed (%d)", err);
            }
            state = FAILED;
            vTaskDelay(pdMS_TO_TICKS(LOOPBACK_RETRY_DELAY_MS));
            continue;
        }
        if (state != RUNNING) {
            ESP_LOGI(TAG, "Audio loopback running (%d Hz, %d-bit, %d-ch)",
                     BSP_AUDIO_DEFAULT_SAMPLE_RATE, BSP_AUDIO_DEFAULT_BITS_PER_SAMPLE,
                     BSP_AUDIO_DEFAULT_CHANNELS);
            state = RUNNING;
        }
    }
}

esp_err_t factory_audio_loopback_start(void)
{
    esp_codec_dev_handle_t codec = bsp_audio_codec_init();
    ESP_RETURN_ON_FALSE(codec, ESP_FAIL, TAG, "ES8311 init failed");

    esp_codec_dev_sample_info_t sample_info = {
        .sample_rate = BSP_AUDIO_DEFAULT_SAMPLE_RATE,
        .bits_per_sample = BSP_AUDIO_DEFAULT_BITS_PER_SAMPLE,
        .channel = BSP_AUDIO_DEFAULT_CHANNELS,
        .channel_mask = 0,
    };

    esp_err_t ret;
    ESP_GOTO_ON_FALSE(esp_codec_dev_open(codec, &sample_info) == ESP_CODEC_DEV_OK,
                      ESP_FAIL, err, TAG, "open ES8311 failed");
    ESP_GOTO_ON_FALSE(esp_codec_dev_set_in_gain(codec, LOOPBACK_MIC_GAIN_DB) == ESP_CODEC_DEV_OK,
                      ESP_FAIL, err, TAG, "set microphone gain failed");
    ESP_GOTO_ON_FALSE(esp_codec_dev_set_out_vol(codec, LOOPBACK_SPK_VOLUME) == ESP_CODEC_DEV_OK,
                      ESP_FAIL, err, TAG, "set speaker volume failed");

    BaseType_t ok = xTaskCreate(factory_audio_task, "audio_loop",
                                AUDIO_TASK_STACK, codec, AUDIO_TASK_PRIORITY, NULL);
    ESP_GOTO_ON_FALSE(ok == pdPASS, ESP_ERR_NO_MEM, err, TAG, "audio loopback task create failed");
    return ESP_OK;

err:
    esp_codec_dev_close(codec);
    return ret;
}
