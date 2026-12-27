/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "factory_camera.h"

#include <inttypes.h>
#include <string.h>
#include "bsp/esp32_s31_korvo.h"
#include "esp_cache.h"
#include "esp_check.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "linux/videodev2.h"

#define CAMERA_TASK_STACK                 (8192)
#define CAMERA_TASK_PRIORITY              (3)
#define CAMERA_PPA_ALIGNMENT              (64)
#define CAMERA_PPA_SCALE_STEPS            (1024U)
#define CAMERA_FIRST_FRAME_POLL_MS        (20)
#define CAMERA_PREVIEW_TIMEOUT_US         (1000 * 1000)

typedef enum {
    CAMERA_PIPELINE_UNKNOWN = 0,
    CAMERA_PIPELINE_RGB565_DIRECT,
    CAMERA_PIPELINE_RGB565_SCALED,
    CAMERA_PIPELINE_YUV422_UYVY,
} camera_pipeline_t;

static const char *TAG = "factory_camera";

/* ==========================================================================
 * Helpers & Format Selection
 * ========================================================================== */

static size_t camera_row_bytes(uint32_t width)
{
    return (size_t)width * sizeof(uint16_t);
}

static size_t camera_frame_bytes(uint32_t width, uint32_t height)
{
    return camera_row_bytes(width) * height;
}

static uint32_t camera_stride(const bsp_camera_format_t *format)
{
    return format->bytesperline ? format->bytesperline : (uint32_t)camera_row_bytes(format->width);
}

static bool camera_is_rgb565(uint32_t pixelformat)
{
    return pixelformat == V4L2_PIX_FMT_RGB565X || pixelformat == V4L2_PIX_FMT_RGB565;
}

static bool camera_needs_byte_swap(uint32_t pixelformat)
{
    return pixelformat == V4L2_PIX_FMT_RGB565X;
}

static camera_pipeline_t camera_select_pipeline(const bsp_camera_format_t *format)
{
    if (!format) {
        return CAMERA_PIPELINE_UNKNOWN;
    }
    if (camera_is_rgb565(format->pixelformat)) {
        if (format->width == FACTORY_CAMERA_PREVIEW_WIDTH && format->height == FACTORY_CAMERA_PREVIEW_HEIGHT) {
            return CAMERA_PIPELINE_RGB565_DIRECT;
        }
        return CAMERA_PIPELINE_RGB565_SCALED;
    }
    if (format->pixelformat == V4L2_PIX_FMT_UYVY) {
        return CAMERA_PIPELINE_YUV422_UYVY;
    }
    return CAMERA_PIPELINE_UNKNOWN;
}

static const char *camera_pipeline_name(camera_pipeline_t pipeline)
{
    switch (pipeline) {
    case CAMERA_PIPELINE_RGB565_DIRECT:
        return "RGB565 direct";
    case CAMERA_PIPELINE_RGB565_SCALED:
        return "RGB565 PPA";
    case CAMERA_PIPELINE_YUV422_UYVY:
        return "UYVY PPA";
    default:
        return "unsupported";
    }
}

/* ==========================================================================
 * Buffer & PPA Preview Rendering
 * ========================================================================== */

static esp_err_t camera_register_ppa(factory_camera_t *camera)
{
    if (camera->ppa_srm) {
        return ESP_OK;
    }

    const ppa_client_config_t ppa_cfg = {
        .oper_type = PPA_OPERATION_SRM,
        .max_pending_trans_num = 1,
        .data_burst_length = PPA_DATA_BURST_LENGTH_16,
    };
    ESP_RETURN_ON_ERROR(ppa_register_client(&ppa_cfg, &camera->ppa_srm), TAG, "register PPA SRM client failed");
    ESP_LOGI(TAG, "PPA SRM client registered");
    return ESP_OK;
}

static esp_err_t camera_alloc_staging_buffer(factory_camera_t *camera,
                                             camera_pipeline_t pipeline,
                                             const bsp_camera_format_t *format)
{
    const uint32_t packed_stride = (uint32_t)camera_row_bytes(format->width);
    const bool stride_mismatch = camera_stride(format) != packed_stride;
    const bool needs_staging = (pipeline == CAMERA_PIPELINE_RGB565_SCALED &&
                                (stride_mismatch || camera_needs_byte_swap(format->pixelformat))) ||
                               (pipeline == CAMERA_PIPELINE_YUV422_UYVY && stride_mismatch);

    if (needs_staging && !camera->source_buf) {
        const size_t size = camera_frame_bytes(format->width, format->height);
        camera->source_buf = heap_caps_aligned_calloc(CAMERA_PPA_ALIGNMENT, 1, size,
                                                      MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        ESP_RETURN_ON_FALSE(camera->source_buf, ESP_ERR_NO_MEM, TAG, "alloc camera staging buffer failed");
    }
    return ESP_OK;
}

static void camera_free_staging_buffer(factory_camera_t *camera)
{
    if (camera->source_buf) {
        heap_caps_free(camera->source_buf);
        camera->source_buf = NULL;
    }
}

static esp_err_t camera_sync_cache_for_dma(void *buffer, size_t size)
{
    ESP_RETURN_ON_FALSE(buffer && size, ESP_ERR_INVALID_ARG, TAG, "invalid DMA buffer");
    return esp_cache_msync(buffer, size,
                           ESP_CACHE_MSYNC_FLAG_DIR_C2M | ESP_CACHE_MSYNC_FLAG_UNALIGNED);
}

static void pack_rgb565_to_native(uint8_t *dst, const uint8_t *src,
                                  uint32_t src_stride, uint32_t width,
                                  uint32_t height, bool swap_bytes)
{
    const size_t row_bytes = camera_row_bytes(width);
    for (uint32_t y = 0; y < height; y++) {
        uint8_t *dst_row = dst + y * row_bytes;
        const uint8_t *src_row = src + y * src_stride;
        if (!swap_bytes) {
            memcpy(dst_row, src_row, row_bytes);
            continue;
        }
        for (uint32_t x = 0; x < width; x++) {
            dst_row[x * 2] = src_row[x * 2 + 1];
            dst_row[x * 2 + 1] = src_row[x * 2];
        }
    }
}

static void pack_rows(uint8_t *dst, uint32_t dst_stride,
                      const uint8_t *src, uint32_t src_stride,
                      uint32_t row_bytes, uint32_t height)
{
    for (uint32_t y = 0; y < height; y++) {
        memcpy(dst + (size_t)y * dst_stride, src + (size_t)y * src_stride, row_bytes);
    }
}

static float quantized_ppa_scale(uint32_t src_size, uint32_t dst_size)
{
    const uint32_t steps = (uint32_t)(((uint64_t)dst_size * CAMERA_PPA_SCALE_STEPS + src_size - 1U) / src_size);
    return (float)steps / (float)CAMERA_PPA_SCALE_STEPS;
}

static esp_err_t camera_prepare_ppa_source(factory_camera_t *camera,
                                           camera_pipeline_t pipeline,
                                           const bsp_camera_format_t *format,
                                           const bsp_camera_frame_t *frame,
                                           const uint8_t **out_src)
{
    const uint32_t packed_stride = (uint32_t)camera_row_bytes(format->width);
    const uint32_t src_stride = camera_stride(format);
    const size_t packed_size = camera_frame_bytes(format->width, format->height);

    if (pipeline == CAMERA_PIPELINE_YUV422_UYVY) {
        if (src_stride == packed_stride) {
            *out_src = frame->data;
            return ESP_OK;
        }
        ESP_RETURN_ON_FALSE(camera->source_buf, ESP_ERR_NO_MEM, TAG, "packed UYVY buffer unavailable");
        pack_rows(camera->source_buf, packed_stride, frame->data, src_stride, packed_stride, format->height);
    } else {
        const bool swap_bytes = camera_needs_byte_swap(format->pixelformat);
        if (src_stride == packed_stride && !swap_bytes) {
            *out_src = frame->data;
            return ESP_OK;
        }
        ESP_RETURN_ON_FALSE(camera->source_buf, ESP_ERR_NO_MEM, TAG, "native RGB565 buffer unavailable");
        pack_rgb565_to_native(camera->source_buf, frame->data, src_stride,
                              format->width, format->height, swap_bytes);
    }

    ESP_RETURN_ON_ERROR(camera_sync_cache_for_dma(camera->source_buf, packed_size),
                        TAG, "sync camera source buffer failed");
    *out_src = camera->source_buf;
    return ESP_OK;
}

static esp_err_t camera_render_preview(factory_camera_t *camera,
                                       camera_pipeline_t pipeline,
                                       const bsp_camera_format_t *format,
                                       const bsp_camera_frame_t *frame,
                                       void *pixels)
{
    if (pipeline == CAMERA_PIPELINE_RGB565_DIRECT) {
        pack_rgb565_to_native(pixels, frame->data, camera_stride(format),
                              FACTORY_CAMERA_PREVIEW_WIDTH, FACTORY_CAMERA_PREVIEW_HEIGHT,
                              camera_needs_byte_swap(format->pixelformat));
        /* GSP presenter reads Canvas buffers via DMA. */
        return camera_sync_cache_for_dma(pixels, FACTORY_CAMERA_PREVIEW_BYTES);
    }

    const uint32_t crop_size = format->width < format->height ? format->width : format->height;
    const uint8_t *src = NULL;
    ESP_RETURN_ON_ERROR(camera_prepare_ppa_source(camera, pipeline, format, frame, &src),
                        TAG, "prepare PPA camera source failed");

    ppa_srm_oper_config_t srm_cfg = {
        .in = {
            .buffer = src,
            .pic_w = format->width,
            .pic_h = format->height,
            .block_w = crop_size,
            .block_h = crop_size,
            .block_offset_x = (format->width - crop_size) / 2,
            .block_offset_y = (format->height - crop_size) / 2,
            .srm_cm = pipeline == CAMERA_PIPELINE_YUV422_UYVY
                      ? PPA_SRM_COLOR_MODE_YUV422_UYVY
                      : PPA_SRM_COLOR_MODE_RGB565,
            .yuv_range = PPA_COLOR_RANGE_FULL,
            .yuv_std = PPA_COLOR_CONV_STD_RGB_YUV_BT601,
        },
        .out = {
            .buffer = pixels,
            .buffer_size = FACTORY_CAMERA_PREVIEW_BYTES,
            .pic_w = FACTORY_CAMERA_PREVIEW_WIDTH,
            .pic_h = FACTORY_CAMERA_PREVIEW_HEIGHT,
            .block_offset_x = 0,
            .block_offset_y = 0,
            .srm_cm = PPA_SRM_COLOR_MODE_RGB565,
        },
        .rotation_angle = PPA_SRM_ROTATION_ANGLE_0,
        .scale_x = quantized_ppa_scale(crop_size, FACTORY_CAMERA_PREVIEW_WIDTH),
        .scale_y = quantized_ppa_scale(crop_size, FACTORY_CAMERA_PREVIEW_HEIGHT),
        .byte_swap = false,
        .mode = PPA_TRANS_MODE_BLOCKING,
    };
    return ppa_do_scale_rotate_mirror(camera->ppa_srm, &srm_cfg);
}

static void camera_publish_preview(factory_camera_t *camera, factory_camera_preview_t *preview,
                                   int64_t preview_started_us)
{
    xSemaphoreTake(camera->lock, portMAX_DELAY);
    factory_camera_preview_t *recycle = preview;
    /* Discard work still in flight when the user leaves the factory scene. */
    if (camera->preview_started_us == preview_started_us) {
        recycle = camera->ready_preview;
        camera->ready_preview = preview;
    }
    xSemaphoreGive(camera->lock);

    if (recycle) {
        factory_camera_release_preview(recycle);
    }
}

/* ==========================================================================
 * Capture Task & Stream Control
 * ========================================================================== */

static esp_err_t camera_open_stream(factory_camera_t *camera,
                                    bsp_camera_t **out_bsp,
                                    bsp_camera_format_t *out_format,
                                    camera_pipeline_t *out_pipeline)
{
    const bsp_camera_config_t config = {
        .width = 0,
        .height = 0,
        .pixel_format = BSP_CAMERA_PIXEL_FORMAT_RGB565_BE,
        .xclk_freq_hz = BSP_CAMERA_DEFAULT_XCLK_FREQ_HZ,
    };

    ESP_RETURN_ON_ERROR(bsp_camera_open(&config, out_bsp), TAG, "open BSP camera failed");
    bsp_camera_t *bsp = *out_bsp;
    ESP_RETURN_ON_ERROR(bsp_camera_get_format(bsp, out_format), TAG, "get camera format failed");
    *out_pipeline = camera_select_pipeline(out_format);
    if (*out_pipeline == CAMERA_PIPELINE_UNKNOWN) {
        ESP_LOGE(TAG, "Unsupported camera format: fourcc=%c%c%c%c, %" PRIu32 "x%" PRIu32,
                 (char)(out_format->pixelformat & 0xff),
                 (char)((out_format->pixelformat >> 8) & 0xff),
                 (char)((out_format->pixelformat >> 16) & 0xff),
                 (char)((out_format->pixelformat >> 24) & 0xff),
                 out_format->width, out_format->height);
        return ESP_ERR_NOT_SUPPORTED;
    }

    ESP_LOGI(TAG, "Camera format: %" PRIu32 "x%" PRIu32 " (%s)",
             out_format->width, out_format->height, camera_pipeline_name(*out_pipeline));

    if (*out_pipeline != CAMERA_PIPELINE_RGB565_DIRECT) {
        ESP_RETURN_ON_ERROR(camera_register_ppa(camera), TAG, "register PPA failed");
        ESP_RETURN_ON_ERROR(camera_alloc_staging_buffer(camera, *out_pipeline, out_format),
                            TAG, "alloc staging buffer failed");
    }

    ESP_RETURN_ON_ERROR(bsp_camera_start(bsp), TAG, "start BSP camera failed");

    const bool rotate_180 = (*out_pipeline != CAMERA_PIPELINE_YUV422_UYVY);
    esp_err_t orient_ret = bsp_camera_set_orientation(bsp, rotate_180, rotate_180);
    if (orient_ret != ESP_OK) {
        ESP_LOGW(TAG, "Sensor orientation unsupported (%s); using sensor default",
                 esp_err_to_name(orient_ret));
    }

    xSemaphoreTake(camera->lock, portMAX_DELAY);
    camera->snapshot.frame_width = out_format->width;
    camera->snapshot.frame_height = out_format->height;
    xSemaphoreGive(camera->lock);

    return ESP_OK;
}

static void camera_process_frame(factory_camera_t *camera,
                                 camera_pipeline_t pipeline,
                                 const bsp_camera_format_t *format,
                                 const bsp_camera_frame_t *frame,
                                 int64_t preview_started_us)
{
    const size_t expected_size = (size_t)camera_stride(format) * format->height;
    if (!preview_started_us || !frame->data || (frame->size != 0 && frame->size < expected_size)) {
        return;
    }

    factory_camera_preview_t *preview = NULL;
    if (xQueueReceive(camera->free_previews, &preview, 0) != pdTRUE) {
        return;
    }

    esp_err_t ret = camera_render_preview(camera, pipeline, format, frame, preview->pixels);
    if (ret == ESP_OK) {
        camera_publish_preview(camera, preview, preview_started_us);
    } else {
        factory_camera_release_preview(preview);
        ESP_LOGW(TAG, "Camera preview render failed (%s)", esp_err_to_name(ret));
    }
}

static void factory_camera_task(void *arg)
{
    factory_camera_t *camera = arg;
    bsp_camera_t *bsp = NULL;
    bsp_camera_format_t format = {0};
    camera_pipeline_t pipeline = CAMERA_PIPELINE_UNKNOWN;
    bool stream_started = false;
    bool first_frame_logged = false;

    esp_err_t ret = camera_open_stream(camera, &bsp, &format, &pipeline);
    if (ret != ESP_OK) {
        goto cleanup;
    }
    stream_started = true;

    for (;;) {
        xSemaphoreTake(camera->lock, portMAX_DELAY);
        const bool capture_enabled = camera->capture_enabled;
        const int64_t preview_started_us = camera->preview_started_us;
        xSemaphoreGive(camera->lock);

        if (!capture_enabled) {
            if (stream_started) {
                ret = bsp_camera_release_capture_buffers(bsp);
                if (ret != ESP_OK) {
                    goto cleanup;
                }
                stream_started = false;
                camera_free_staging_buffer(camera);
                ESP_LOGI(TAG, "Capture buffers released");
            }
            ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
            continue;
        }

        if (!stream_started) {
            ret = camera_alloc_staging_buffer(camera, pipeline, &format);
            if (ret != ESP_OK) {
                goto cleanup;
            }
            ret = bsp_camera_start(bsp);
            if (ret != ESP_OK) {
                goto cleanup;
            }
            stream_started = true;
            ESP_LOGI(TAG, "Capture resumed");
        }

        bsp_camera_frame_t frame = {0};
        ret = bsp_camera_get_frame(bsp, &frame);
        if (ret != ESP_OK) {
            ESP_LOGW(TAG, "Get camera frame failed (%s)", esp_err_to_name(ret));
            vTaskDelay(pdMS_TO_TICKS(20));
            continue;
        }

        if (!first_frame_logged) {
            ESP_LOGI(TAG, "First frame received (size=%zu)", frame.size);
            first_frame_logged = true;
        }

        camera_process_frame(camera, pipeline, &format, &frame, preview_started_us);

        ret = bsp_camera_return_frame(bsp, &frame);
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "Return camera frame failed (%s)", esp_err_to_name(ret));
            goto cleanup;
        }

        xSemaphoreTake(camera->lock, portMAX_DELAY);
        camera->snapshot.frame_count++;
        xSemaphoreGive(camera->lock);
    }

cleanup:
    ESP_LOGE(TAG, "Camera stopped (%s)", esp_err_to_name(ret));
    (void)bsp_camera_close(bsp);
    if (camera->ppa_srm) {
        (void)ppa_unregister_client(camera->ppa_srm);
        camera->ppa_srm = NULL;
    }
    camera_free_staging_buffer(camera);

    xSemaphoreTake(camera->lock, portMAX_DELAY);
    camera->snapshot.state = FACTORY_CAMERA_STATE_ERROR;
    camera->task = NULL;
    xSemaphoreGive(camera->lock);
    vTaskDelete(NULL);
}

/* ==========================================================================
 * Public API
 * ========================================================================== */

esp_err_t factory_camera_init(factory_camera_t *camera)
{
    ESP_RETURN_ON_FALSE(camera, ESP_ERR_INVALID_ARG, TAG, "camera handle is null");
    memset(camera, 0, sizeof(*camera));

    camera->lock = xSemaphoreCreateMutex();
    ESP_RETURN_ON_FALSE(camera->lock, ESP_ERR_NO_MEM, TAG, "camera mutex alloc failed");

    camera->free_previews = xQueueCreate(FACTORY_CAMERA_PREVIEW_BUFFERS, sizeof(factory_camera_preview_t *));
    if (!camera->free_previews) {
        vSemaphoreDelete(camera->lock);
        camera->lock = NULL;
        return ESP_ERR_NO_MEM;
    }

    for (size_t i = 0; i < FACTORY_CAMERA_PREVIEW_BUFFERS; i++) {
        factory_camera_preview_t *preview = &camera->previews[i];
        preview->free_queue = camera->free_previews;
        preview->pixels = heap_caps_aligned_calloc(CAMERA_PPA_ALIGNMENT, 1, FACTORY_CAMERA_PREVIEW_BYTES,
                                                   MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (!preview->pixels) {
            for (size_t j = 0; j < i; j++) {
                heap_caps_free(camera->previews[j].pixels);
                camera->previews[j].pixels = NULL;
            }
            vQueueDelete(camera->free_previews);
            vSemaphoreDelete(camera->lock);
            camera->free_previews = NULL;
            camera->lock = NULL;
            return ESP_ERR_NO_MEM;
        }
        factory_camera_release_preview(preview);
    }

    ESP_LOGI(TAG, "Camera preview service initialized");
    return ESP_OK;
}

factory_camera_preview_t *factory_camera_take_preview(factory_camera_t *camera)
{
    xSemaphoreTake(camera->lock, portMAX_DELAY);
    factory_camera_preview_t *preview = camera->ready_preview;
    camera->ready_preview = NULL;
    xSemaphoreGive(camera->lock);
    return preview;
}

/* Each buffer is exclusively free, being written, queued for UI, or borrowed by GSP. */
void factory_camera_release_preview(void *ctx)
{
    factory_camera_preview_t *preview = ctx;
    xQueueSend(preview->free_queue, &preview, 0);
}

esp_err_t factory_camera_start_preview(factory_camera_t *camera)
{
    ESP_RETURN_ON_FALSE(camera, ESP_ERR_INVALID_ARG, TAG, "camera handle is null");

    xSemaphoreTake(camera->lock, portMAX_DELAY);
    if (camera->task || camera->snapshot.state != FACTORY_CAMERA_STATE_IDLE) {
        xSemaphoreGive(camera->lock);
        return ESP_ERR_INVALID_STATE;
    }

    /* Warm up the sensor before the display is ready to accept frames. */
    camera->capture_enabled = true;
    camera->snapshot.state = FACTORY_CAMERA_STATE_STARTING;
    xSemaphoreGive(camera->lock);

    BaseType_t ok = xTaskCreate(factory_camera_task, "factory_camera", CAMERA_TASK_STACK,
                                camera, CAMERA_TASK_PRIORITY, &camera->task);
    if (ok != pdPASS) {
        xSemaphoreTake(camera->lock, portMAX_DELAY);
        camera->snapshot.state = FACTORY_CAMERA_STATE_ERROR;
        camera->task = NULL;
        xSemaphoreGive(camera->lock);
        ESP_LOGE(TAG, "Camera task create failed");
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}

esp_err_t factory_camera_wait_first_frame(factory_camera_t *camera, TickType_t started_at, uint32_t timeout_ms)
{
    const TickType_t timeout = pdMS_TO_TICKS(timeout_ms);
    const TickType_t poll = pdMS_TO_TICKS(CAMERA_FIRST_FRAME_POLL_MS);

    for (;;) {
        factory_camera_snapshot_t snap = {0};
        factory_camera_get_snapshot(camera, &snap);
        if (snap.frame_count > 0) {
            ESP_LOGI(TAG, "Camera first frame ready before UI init");
            return ESP_OK;
        }
        if (snap.state == FACTORY_CAMERA_STATE_ERROR) {
            ESP_LOGE(TAG, "Camera entered error state before first frame");
            return ESP_FAIL;
        }
        const TickType_t elapsed = xTaskGetTickCount() - started_at;
        if (elapsed >= timeout) {
            break;
        }
        const TickType_t remaining = timeout - elapsed;
        vTaskDelay(remaining < poll ? remaining : poll);
    }

    ESP_LOGW(TAG, "Camera first frame not ready after %" PRIu32 " ms", timeout_ms);
    return ESP_ERR_TIMEOUT;
}

void factory_camera_set_preview_enabled(factory_camera_t *camera, bool enabled)
{
    xSemaphoreTake(camera->lock, portMAX_DELAY);
    factory_camera_preview_t *pending = camera->ready_preview;
    camera->ready_preview = NULL;
    camera->preview_started_us = enabled ? esp_timer_get_time() : 0;
    camera->preview_deadline_us = camera->preview_started_us + CAMERA_PREVIEW_TIMEOUT_US;
    if (camera->snapshot.state != FACTORY_CAMERA_STATE_ERROR) {
        camera->snapshot.state = enabled ? FACTORY_CAMERA_STATE_STARTING : FACTORY_CAMERA_STATE_IDLE;
    }
    if (camera->capture_enabled != enabled) {
        camera->capture_enabled = enabled;
        if (camera->task) {
            xTaskNotifyGive(camera->task);
        }
    }
    xSemaphoreGive(camera->lock);

    if (pending) {
        factory_camera_release_preview(pending);
    }
}

void factory_camera_preview_submitted(factory_camera_t *camera)
{
    xSemaphoreTake(camera->lock, portMAX_DELAY);
    if (camera->preview_started_us && camera->snapshot.state != FACTORY_CAMERA_STATE_ERROR) {
        camera->snapshot.state = FACTORY_CAMERA_STATE_PREVIEW;
        camera->preview_deadline_us = esp_timer_get_time() + CAMERA_PREVIEW_TIMEOUT_US;
    }
    xSemaphoreGive(camera->lock);
}

void factory_camera_get_snapshot(factory_camera_t *camera, factory_camera_snapshot_t *snapshot)
{
    xSemaphoreTake(camera->lock, portMAX_DELAY);
    *snapshot = camera->snapshot;
    /* A stalled preview is recoverable. Leave the stream running for the next frame. */
    if (camera->preview_started_us && esp_timer_get_time() >= camera->preview_deadline_us) {
        snapshot->state = FACTORY_CAMERA_STATE_ERROR;
    }
    xSemaphoreGive(camera->lock);
}
