/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 */

#include "factory_board.h"

#include <fcntl.h>
#include <inttypes.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "esp_check.h"
#include "esp_log.h"
#include "esp_timer.h"

#define SD_TASK_STACK                 (4096)
#define SD_TASK_PRIORITY              (4)
#define SD_MOUNT_MAX_RETRY            (2)
#define SD_MOUNT_RETRY_DELAY_MS       (100)

typedef struct {
    bsp_button_t button;
    const char *button_name;
    const char *led_name;
    uint8_t red;
    uint8_t green;
    uint8_t blue;
    uint32_t ui_color;
} factory_button_led_map_t;

static const char *TAG = "factory_board";

static const factory_button_led_map_t s_button_led_map[FACTORY_BOARD_BUTTON_COUNT] = {
    { BSP_BUTTON_SET,     "set",  "Amber", 28, 18,  4, 0xFFB047 },
    { BSP_BUTTON_MODE,    "mode", "Blue",   6, 14, 28, 0x61A8FF },
    { BSP_BUTTON_VOLDOWN, "vol-", "Green",  4, 28, 10, 0x63D5B4 },
    { BSP_BUTTON_VOLUP,   "vol+", "Red",   28,  4,  4, 0xFF6B5C },
};

static const char *button_event_name(button_event_t event)
{
    switch (event) {
    case BUTTON_PRESS_UP:
        return "UP";
    case BUTTON_SINGLE_CLICK:
        return "CLICK";
    case BUTTON_DOUBLE_CLICK:
        return "DBL";
    case BUTTON_PRESS_END:
        return "END";
    default:
        return "EVENT";
    }
}

static void board_set_sd_status(factory_board_t *board, const char *text)
{
    xSemaphoreTake(board->lock, portMAX_DELAY);
    strlcpy(board->snapshot.sd_status, text, sizeof(board->snapshot.sd_status));
    xSemaphoreGive(board->lock);
}

static void board_button_event_cb(void *button_handle, void *user_data)
{
    const factory_board_btn_ctx_t *ctx = user_data;
    factory_board_t *board = ctx->board;
    const int index = ctx->index;
    const button_event_t event = iot_button_get_event(button_handle);
    if (event == BUTTON_PRESS_DOWN) {
        xSemaphoreTake(board->lock, portMAX_DELAY);
        board->snapshot.hw_pressed[index] = true;
        xSemaphoreGive(board->lock);
        factory_board_select_led_button(board, index, "HW");
        return;
    }

    const char *name = s_button_led_map[index].button_name;
    xSemaphoreTake(board->lock, portMAX_DELAY);
    if (event == BUTTON_PRESS_UP || event == BUTTON_PRESS_END) {
        board->snapshot.hw_pressed[index] = false;
    }
    snprintf(board->snapshot.button_status, sizeof(board->snapshot.button_status),
             "%s: %s", name, button_event_name(event));
    xSemaphoreGive(board->lock);
    ESP_LOGI(TAG, "%s: %s", name, button_event_name(event));
}

static esp_err_t sd_ensure_mounted(void)
{
    if (bsp_sdcard_get_card()) {
        return ESP_OK;
    }

    esp_err_t ret = ESP_FAIL;
    for (int attempt = 1; attempt <= SD_MOUNT_MAX_RETRY; attempt++) {
        sdmmc_card_t *card = NULL;
        ret = bsp_sdcard_mount(NULL, &card);
        if (ret == ESP_OK) {
            ESP_LOGI(TAG, "SD card mounted");
            return ESP_OK;
        }
        ESP_LOGW(TAG, "SD card mount attempt %d/%d failed (%s)",
                 attempt, SD_MOUNT_MAX_RETRY, esp_err_to_name(ret));
        vTaskDelay(pdMS_TO_TICKS(SD_MOUNT_RETRY_DELAY_MS));
    }
    return ret;
}

static esp_err_t sd_check_file(void)
{
    char path[96];
    const uint32_t stamp = (uint32_t)esp_timer_get_time();
    snprintf(path, sizeof(path), "%s/%08" PRIx32 ".tmp", bsp_sdcard_get_mount_point(), stamp);

    /* Only remove a file created by this probe, even if a name already exists. */
    int fd = open(path, O_CREAT | O_EXCL | O_WRONLY, 0600);
    ESP_RETURN_ON_FALSE(fd >= 0, ESP_FAIL, TAG, "Create SD card test file failed");

    const bool written = write(fd, &stamp, sizeof(stamp)) == sizeof(stamp) && fsync(fd) == 0;
    bool verified = false;
    if (close(fd) == 0 && written) {
        fd = open(path, O_RDONLY);
        if (fd >= 0) {
            uint32_t actual = 0;
            const ssize_t bytes = read(fd, &actual, sizeof(actual));
            verified = close(fd) == 0 && bytes == sizeof(actual) && actual == stamp;
        }
    }

    const int removed = unlink(path);
    ESP_RETURN_ON_FALSE(verified && removed == 0, ESP_FAIL, TAG, "SD card check failed: %s", path);
    return ESP_OK;
}

static void board_probe_sdcard(factory_board_t *board)
{
    esp_err_t ret = sd_ensure_mounted();
    if (ret != ESP_OK) {
        board_set_sd_status(board, "Mount failed");
        ESP_LOGW(TAG, "SD card probe failed during mount (%s)", esp_err_to_name(ret));
        return;
    }

    ret = sd_check_file();
    if (ret != ESP_OK) {
        board_set_sd_status(board, "R/W failed");
        (void)bsp_sdcard_unmount();
        ESP_LOGW(TAG, "SD card probe failed during file check (%s)", esp_err_to_name(ret));
        return;
    }

    board_set_sd_status(board, "OK");
    ESP_LOGI(TAG, "SD card probe finished");
}

static void factory_sd_task(void *ctx)
{
    factory_board_t *board = ctx;
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        board_probe_sdcard(board);
    }
}

esp_err_t factory_board_init(factory_board_t *board)
{
    ESP_RETURN_ON_FALSE(board, ESP_ERR_INVALID_ARG, TAG, "board handle is null");
    memset(board, 0, sizeof(*board));

    board->lock = xSemaphoreCreateMutex();
    ESP_RETURN_ON_FALSE(board->lock, ESP_ERR_NO_MEM, TAG, "board mutex alloc failed");
    board->snapshot.active_led_button = -1;
    strlcpy(board->snapshot.button_status, "Idle", sizeof(board->snapshot.button_status));
    strlcpy(board->snapshot.sd_status, "Not checked", sizeof(board->snapshot.sd_status));
    strlcpy(board->snapshot.led_name, "Off", sizeof(board->snapshot.led_name));

    ESP_RETURN_ON_ERROR(bsp_led_init(), TAG, "LED init failed");

    ESP_RETURN_ON_ERROR(bsp_iot_button_create(board->buttons, &board->button_count, BSP_BUTTON_NUM),
                        TAG, "create board buttons failed");
    static const button_event_t s_events[] = {
        BUTTON_PRESS_DOWN,
        BUTTON_PRESS_UP,
        BUTTON_SINGLE_CLICK,
        BUTTON_DOUBLE_CLICK,
        BUTTON_PRESS_END,
    };
    for (int i = 0; i < FACTORY_BOARD_BUTTON_COUNT; i++) {
        const bsp_button_t button = s_button_led_map[i].button;
        factory_board_btn_ctx_t *ctx = &board->btn_ctx[i];
        ctx->board = board;
        ctx->index = i;
        for (size_t e = 0; e < sizeof(s_events) / sizeof(s_events[0]); e++) {
            ESP_RETURN_ON_ERROR(iot_button_register_cb(board->buttons[button], s_events[e], NULL,
                                                       board_button_event_cb, ctx),
                                TAG, "register button callback failed");
        }
    }
    ESP_LOGI(TAG, "Registered %d board buttons", board->button_count);
    return ESP_OK;
}

esp_err_t factory_board_start_sd_task(factory_board_t *board)
{
    ESP_RETURN_ON_FALSE(board && board->lock, ESP_ERR_INVALID_STATE, TAG, "board not initialized");
    BaseType_t ok = xTaskCreate(factory_sd_task, "factory_sd", SD_TASK_STACK,
                                board, SD_TASK_PRIORITY, &board->sd_task);
    ESP_RETURN_ON_FALSE(ok == pdPASS, ESP_ERR_NO_MEM, TAG, "SD probe task create failed");
    return ESP_OK;
}

void factory_board_select_led_button(factory_board_t *board, int index, const char *source)
{
    if (!board || index < 0 || index >= FACTORY_BOARD_BUTTON_COUNT) {
        return;
    }

    const factory_button_led_map_t *map = &s_button_led_map[index];
    /* Serialize the shared LED strip and publish the selection only after refresh. */
    xSemaphoreTake(board->lock, portMAX_DELAY);
    esp_err_t ret = bsp_led_set_rgb(BSP_LED_STATUS, map->red, map->green, map->blue);
    if (ret == ESP_OK) {
        board->snapshot.active_led_button = index;
        strlcpy(board->snapshot.led_name, map->led_name, sizeof(board->snapshot.led_name));
        snprintf(board->snapshot.button_status, sizeof(board->snapshot.button_status),
                 "%s: %s -> %s LED", source, map->button_name, map->led_name);
    }
    xSemaphoreGive(board->lock);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "LED update failed (%s)", esp_err_to_name(ret));
    } else {
        ESP_LOGI(TAG, "%s: %s -> %s LED", source, map->button_name, map->led_name);
    }
}

void factory_board_trigger_sd_probe(factory_board_t *board)
{
    if (board && board->sd_task) {
        xTaskNotifyGive(board->sd_task);
    }
}

void factory_board_get_snapshot(factory_board_t *board, factory_board_snapshot_t *snapshot)
{
    if (!board || !snapshot || !board->lock) {
        return;
    }

    xSemaphoreTake(board->lock, portMAX_DELAY);
    *snapshot = board->snapshot;
    xSemaphoreGive(board->lock);
}

uint32_t factory_board_button_ui_color(int index)
{
    if (index < 0 || index >= FACTORY_BOARD_BUTTON_COUNT) {
        return 0x1A2D43;
    }
    return s_button_led_map[index].ui_color;
}
