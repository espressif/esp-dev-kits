/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "factory_audio.h"

#include <stdlib.h>
#include <string.h>
#include <sys/param.h>
#include "bsp/esp32_s31_korvo.h"
#include "esp_check.h"
#include "esp_heap_caps.h"
#include "esp_log.h"

#define FACTORY_AUDIO_BUFFER_SECONDS      (3)
#define FACTORY_AUDIO_CHUNK_BYTES         (4 * 1024)
#define FACTORY_AUDIO_SAMPLE_RATE         BSP_AUDIO_DEFAULT_SAMPLE_RATE
#define FACTORY_AUDIO_BITS_PER_SAMPLE     BSP_AUDIO_DEFAULT_BITS_PER_SAMPLE
#define FACTORY_AUDIO_CHANNELS            BSP_AUDIO_DEFAULT_CHANNELS
#define FACTORY_AUDIO_BYTES_PER_SECOND    (FACTORY_AUDIO_SAMPLE_RATE * FACTORY_AUDIO_CHANNELS * \
                                           (FACTORY_AUDIO_BITS_PER_SAMPLE / 8))
#define FACTORY_AUDIO_BUFFER_BYTES        (FACTORY_AUDIO_BYTES_PER_SECOND * FACTORY_AUDIO_BUFFER_SECONDS)
#define FACTORY_AUDIO_TASK_STACK          (6144)
#define FACTORY_AUDIO_TASK_PRIORITY       (5)
#define FACTORY_AUDIO_MIC_GAIN_DB         (30.0f)
#define FACTORY_AUDIO_SPK_VOLUME          (55)

static const char *TAG = "factory_audio";

static esp_err_t codec_ret_to_err(int ret, const char *operation)
{
    if (ret == ESP_CODEC_DEV_OK) {
        return ESP_OK;
    }
    ESP_LOGE(TAG, "%s failed (%d)", operation, ret);
    return ESP_FAIL;
}

static esp_err_t record_clip(factory_audio_t *audio)
{
    ESP_LOGI(TAG, "Audio recording started");
    size_t offset = 0;

    while (offset < FACTORY_AUDIO_BUFFER_BYTES) {
        const size_t size = MIN(FACTORY_AUDIO_CHUNK_BYTES, FACTORY_AUDIO_BUFFER_BYTES - offset);
        int ret = esp_codec_dev_read(audio->mic, audio->chunk, size);
        ESP_RETURN_ON_ERROR(codec_ret_to_err(ret, "read microphone"), TAG, "capture failed");

        memcpy(audio->buffer + offset, audio->chunk, size);
        offset += size;

        xSemaphoreTake(audio->lock, portMAX_DELAY);
        audio->progress = (unsigned)(offset * 100 / FACTORY_AUDIO_BUFFER_BYTES);
        xSemaphoreGive(audio->lock);
    }
    return ESP_OK;
}

static esp_err_t replay_clip(factory_audio_t *audio)
{
    ESP_LOGI(TAG, "Audio playback started (%u bytes)", (unsigned)FACTORY_AUDIO_BUFFER_BYTES);
    size_t offset = 0;

    while (offset < FACTORY_AUDIO_BUFFER_BYTES) {
        const size_t size = MIN(FACTORY_AUDIO_CHUNK_BYTES, FACTORY_AUDIO_BUFFER_BYTES - offset);
        int ret = esp_codec_dev_write(audio->speaker, audio->buffer + offset, size);
        ESP_RETURN_ON_ERROR(codec_ret_to_err(ret, "write speaker"), TAG, "playback failed");
        offset += size;

        xSemaphoreTake(audio->lock, portMAX_DELAY);
        const bool stop = audio->stop_requested;
        xSemaphoreGive(audio->lock);
        if (stop) {
            break;
        }
    }
    return ESP_OK;
}

static void factory_audio_task(void *arg)
{
    factory_audio_t *audio = arg;

    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

        if (record_clip(audio) != ESP_OK) {
            goto error;
        }

        xSemaphoreTake(audio->lock, portMAX_DELAY);
        audio->state = FACTORY_AUDIO_STATE_PLAYING;
        audio->progress = 0;
        xSemaphoreGive(audio->lock);

        if (replay_clip(audio) != ESP_OK) {
            goto error;
        }

        xSemaphoreTake(audio->lock, portMAX_DELAY);
        audio->stop_requested = false;
        audio->state = FACTORY_AUDIO_STATE_IDLE;
        xSemaphoreGive(audio->lock);
        ESP_LOGI(TAG, "Playback finished");
        continue;

error:
        xSemaphoreTake(audio->lock, portMAX_DELAY);
        audio->stop_requested = false;
        audio->progress = 0;
        audio->state = FACTORY_AUDIO_STATE_ERROR;
        xSemaphoreGive(audio->lock);
    }
}

esp_err_t factory_audio_init(factory_audio_t *audio)
{
    ESP_RETURN_ON_FALSE(audio, ESP_ERR_INVALID_ARG, TAG, "audio handle is null");
    memset(audio, 0, sizeof(*audio));

    audio->mic = bsp_audio_codec_microphone_init();
    ESP_RETURN_ON_FALSE(audio->mic, ESP_FAIL, TAG, "microphone init failed");
    audio->speaker = bsp_audio_codec_speaker_init();
    ESP_RETURN_ON_FALSE(audio->speaker, ESP_FAIL, TAG, "speaker init failed");

    esp_codec_dev_sample_info_t sample_info = {
        .sample_rate = FACTORY_AUDIO_SAMPLE_RATE,
        .bits_per_sample = FACTORY_AUDIO_BITS_PER_SAMPLE,
        .channel = FACTORY_AUDIO_CHANNELS,
        .channel_mask = 0,
    };

    ESP_RETURN_ON_ERROR(codec_ret_to_err(esp_codec_dev_open(audio->mic, &sample_info), "open microphone"),
                        TAG, "open microphone failed");
    ESP_RETURN_ON_ERROR(codec_ret_to_err(esp_codec_dev_open(audio->speaker, &sample_info), "open speaker"),
                        TAG, "open speaker failed");
    ESP_RETURN_ON_ERROR(codec_ret_to_err(esp_codec_dev_set_in_gain(audio->mic, FACTORY_AUDIO_MIC_GAIN_DB),
                                         "set microphone gain"),
                        TAG, "set microphone gain failed");
    ESP_RETURN_ON_ERROR(codec_ret_to_err(esp_codec_dev_set_out_vol(audio->speaker, FACTORY_AUDIO_SPK_VOLUME),
                                         "set speaker volume"),
                        TAG, "set speaker volume failed");

    audio->lock = xSemaphoreCreateMutex();
    audio->buffer = heap_caps_malloc(FACTORY_AUDIO_BUFFER_BYTES, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    audio->chunk = heap_caps_malloc(FACTORY_AUDIO_CHUNK_BYTES, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if (!audio->lock || !audio->buffer || !audio->chunk ||
            xTaskCreate(factory_audio_task, "factory_audio", FACTORY_AUDIO_TASK_STACK, audio,
                        FACTORY_AUDIO_TASK_PRIORITY, &audio->task) != pdPASS) {
        if (audio->lock) {
            vSemaphoreDelete(audio->lock);
            audio->lock = NULL;
        }
        free(audio->chunk);
        free(audio->buffer);
        audio->chunk = NULL;
        audio->buffer = NULL;
        ESP_LOGE(TAG, "Audio task allocation failed");
        return ESP_ERR_NO_MEM;
    }

    audio->initialized = true;
    ESP_LOGI(TAG, "Audio service initialized (%u bytes buffer in PSRAM)", (unsigned)FACTORY_AUDIO_BUFFER_BYTES);
    return ESP_OK;
}

void factory_audio_toggle(factory_audio_t *audio)
{
    if (!audio || !audio->initialized) {
        return;
    }

    xSemaphoreTake(audio->lock, portMAX_DELAY);
    switch (audio->state) {
    case FACTORY_AUDIO_STATE_IDLE:
        audio->progress = 0;
        audio->state = FACTORY_AUDIO_STATE_RECORDING;
        xTaskNotifyGive(audio->task);
        break;
    case FACTORY_AUDIO_STATE_RECORDING:
        /* Ignore extra taps while recording so a quick touch bounce cannot truncate the clip. */
        break;
    case FACTORY_AUDIO_STATE_PLAYING:
        audio->stop_requested = true;
        break;
    case FACTORY_AUDIO_STATE_ERROR:
        audio->state = FACTORY_AUDIO_STATE_IDLE;
        break;
    }
    xSemaphoreGive(audio->lock);
}

void factory_audio_get_snapshot(factory_audio_t *audio, factory_audio_snapshot_t *snapshot)
{
    if (!audio || !snapshot) {
        return;
    }
    if (!audio->initialized) {
        *snapshot = (factory_audio_snapshot_t){0};
        return;
    }

    xSemaphoreTake(audio->lock, portMAX_DELAY);
    snapshot->state = audio->state;
    snapshot->progress = audio->progress;
    xSemaphoreGive(audio->lock);
}
