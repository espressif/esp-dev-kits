/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 */

#include <stdbool.h>
#include <stdint.h>
#include "bean_view.h"
#include "bsp/esp32_s31_korvo.h"
#include "bundle_gsp.h"
#include "coffee_demo.h"
#include "esp_gsp_esp_lcd.h"
#include "esp_heap_caps.h"
#include "esp_lcd_panel_rgb.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "factory_audio.h"
#include "factory_board.h"
#include "factory_camera.h"
#include "factory_ui.h"
#include "factory_usb_hid.h"

#define UI_REFRESH_PERIOD_MS               (50)
#define UI_CANVAS_PERIOD_MS                (16)
#define UI_LCD_FRAMEBUFFERS                (2)
#define UI_GSP_TASK_PRIORITY               (5)
#define CAMERA_FIRST_FRAME_TIMEOUT_MS      (3000U)

typedef struct {
    factory_audio_t audio;
    factory_board_t board;
    factory_camera_t camera;
    factory_usb_hid_t usb_hid;
    coffee_demo_t coffee;
    bean_view_t bean;
} factory_app_t;

static const char *TAG = "factory_demo";

static uint32_t app_now_ms(void)
{
    return (uint32_t)(esp_timer_get_time() / 1000);
}

static factory_ui_services_t app_ui_services(factory_app_t *app)
{
    return (factory_ui_services_t) {
        .audio = &app->audio,
        .board = &app->board,
        .camera = &app->camera,
        .usb_hid = &app->usb_hid,
    };
}

static void ensure_bean_buffers(bean_view_t *bean)
{
    if (!bean->pixels) {
        const size_t size = BEAN_VIEW_BUFFER_COUNT * BEAN_VIEW_PIXELS * sizeof(uint16_t);
        bean->pixels = heap_caps_aligned_alloc(64, size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (!bean->pixels) {
            ESP_LOGE(TAG, "Unable to allocate 3D canvas frame buffers");
        }
    }
    if (!bean->backdrop) {
        const size_t bg_size = BEAN_VIEW_PIXELS * sizeof(uint16_t);
        bean->backdrop = heap_caps_aligned_alloc(64, bg_size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        if (bean->backdrop) {
            bean->cached_backdrop_rig = 0xFF;
        }
    }
}

static void app_ui_refresh_cb(esp_gsp_handle_t ui, void *user_ctx)
{
    factory_app_t *app = user_ctx;
    if (app->coffee.scene == GSP_BUNDLE_SCENE_FACTORY) {
        const factory_ui_services_t svc = app_ui_services(app);
        factory_ui_update_status(ui, &svc);
    } else {
        coffee_demo_refresh(ui, &app->coffee, app_now_ms());
    }
}

static void app_ui_canvas_cb(esp_gsp_handle_t ui, void *user_ctx)
{
    factory_app_t *app = user_ctx;
    if (app->coffee.scene == GSP_BUNDLE_SCENE_FACTORY) {
        factory_ui_submit_camera_frame(ui, &app->camera);
    } else {
        ESP_ERROR_CHECK_WITHOUT_ABORT(bean_view_refresh(ui, &app->bean));
    }
}

static void app_ui_event_cb(esp_gsp_handle_t ui, const esp_gsp_event_t *event, void *user_ctx)
{
    factory_app_t *app = user_ctx;
    const factory_ui_services_t svc = app_ui_services(app);

    if (event->type == ESP_GSP_EVENT_SCENE_CHANGED) {
        const bool is_factory = (event->scene_id == GSP_BUNDLE_SCENE_FACTORY);
        if (event->scene_id == GSP_BUNDLE_SCENE_SHOWCASE) {
            ensure_bean_buffers(&app->bean);
        }
        factory_camera_set_preview_enabled(&app->camera, is_factory);
        ESP_ERROR_CHECK_WITHOUT_ABORT(coffee_demo_on_event(ui, &app->coffee, event, app_now_ms()));
        ESP_ERROR_CHECK_WITHOUT_ABORT(bean_view_event(ui, &app->bean, event));
        if (is_factory) {
            factory_ui_update_status(ui, &svc);
        }
        ESP_LOGI(TAG, "Scene ready: %u", (unsigned int)event->scene_id);
        return;
    }

    if (gsp_factory_event_is_open_coffee(event)) {
        ESP_ERROR_CHECK_WITHOUT_ABORT(esp_gsp_goto_scene(ui, GSP_BUNDLE_SCENE_ATELIER, ESP_GSP_FADE_THROUGH_BLACK));
    } else if (gsp_factory_event_is_audio_toggle(event)) {
        factory_audio_toggle(&app->audio);
        factory_ui_update_status(ui, &svc);
    } else if (gsp_factory_event_is_storage_probe(event)) {
        factory_board_trigger_sd_probe(&app->board);
    } else if (gsp_factory_event_is_led_press(event)) {
        factory_board_select_led_button(&app->board, (int)event->arg, "UI");
        factory_ui_update_status(ui, &svc);
    } else {
        ESP_ERROR_CHECK_WITHOUT_ABORT(bean_view_event(ui, &app->bean, event));
        ESP_ERROR_CHECK_WITHOUT_ABORT(coffee_demo_on_event(ui, &app->coffee, event, app_now_ms()));
    }
}

static void app_start_ui(factory_app_t *app)
{
    esp_lcd_panel_handle_t panel = NULL;
    esp_lcd_touch_handle_t touch = NULL;

    ESP_ERROR_CHECK(bsp_display_new(UI_LCD_FRAMEBUFFERS, &panel));
    ESP_ERROR_CHECK_WITHOUT_ABORT(bsp_touch_new(BSP_LCD_ROTATE_0, &touch));

    esp_gsp_config_t ui_cfg = gsp_bundle_config();
    ui_cfg.disable_swipe = false;

    esp_gsp_esp_lcd_config_t display_cfg = ESP_GSP_ESP_LCD_CONFIG_INIT();
    display_cfg.display.hw.panel = panel;
    display_cfg.display.hw.panel_type = ESP_DISPLAY_PRESENT_PANEL_RGB;
    display_cfg.display.hw.input_pixel_format = ESP_DISPLAY_PRESENT_PIXEL_FORMAT_RGB565;
    /* Keep dirty-region updates and reserve PSRAM for full-screen swipe snapshots. */
    display_cfg.display.fb.mode = ESP_DISPLAY_PRESENT_MODE_DOUBLE_DIRECT;
    display_cfg.display.fb.frame_buffer_count = UI_LCD_FRAMEBUFFERS;
    void **buffers = display_cfg.display.fb.frame_buffers;
    ESP_ERROR_CHECK(esp_lcd_rgb_panel_get_frame_buffer(panel, UI_LCD_FRAMEBUFFERS, &buffers[0], &buffers[1]));
    display_cfg.touch = touch;
    display_cfg.task_priority = UI_GSP_TASK_PRIORITY;

    esp_gsp_handle_t ui = NULL;
    ESP_ERROR_CHECK(esp_gsp_esp_lcd_start(&ui_cfg, &display_cfg, &ui));
    ESP_ERROR_CHECK(esp_gsp_on_event(ui, app_ui_event_cb, app));
    ESP_ERROR_CHECK(esp_gsp_set_input_interceptor(ui, bean_view_intercept, &app->bean));
    ESP_ERROR_CHECK(esp_gsp_timer_create(ui, UI_REFRESH_PERIOD_MS, app_ui_refresh_cb, app) ? ESP_OK : ESP_ERR_NO_MEM);
    ESP_ERROR_CHECK(esp_gsp_timer_create(ui, UI_CANVAS_PERIOD_MS, app_ui_canvas_cb, app) ? ESP_OK : ESP_ERR_NO_MEM);
}

void app_main(void)
{
    static factory_app_t app;
    app.bean.auto_spin = true;

    ESP_LOGI(TAG, "Starting ESP32-S31-Korvo factory demo");

    /* Start DVP camera first so it brings up the shared I2C bus before touch,
     * and overlaps sensor warm-up with ADC button calibration. */
    ESP_ERROR_CHECK(factory_camera_init(&app.camera));
    esp_err_t camera_ret = factory_camera_start_preview(&app.camera);
    const TickType_t camera_started_at = xTaskGetTickCount();
    if (camera_ret != ESP_OK) {
        ESP_LOGW(TAG, "Camera start failed (%s)", esp_err_to_name(camera_ret));
    }

    ESP_ERROR_CHECK(factory_board_init(&app.board));
    if (camera_ret == ESP_OK) {
        (void)factory_camera_wait_first_frame(&app.camera, camera_started_at, CAMERA_FIRST_FRAME_TIMEOUT_MS);
    }

    ESP_ERROR_CHECK(factory_audio_init(&app.audio));
    ESP_ERROR_CHECK(factory_usb_hid_init(&app.usb_hid));
    ESP_ERROR_CHECK(factory_board_start_sd_task(&app.board));

    app_start_ui(&app);
    factory_camera_set_preview_enabled(&app.camera, true);
    ESP_LOGI(TAG, "Factory demo is ready");
}
