/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 */

#include "coffee_demo.h"

#include <stdio.h>
#include "bundle_gsp.h"

#define COFFEE_SWIPE_FX_COUNT       (3U)
#define COFFEE_COLOR_ACCENT         (0xB86E42U)
#define COFFEE_COLOR_ATELIER_IDLE   (0x32221DU)
#define COFFEE_COLOR_DIAL_IDLE      (0x2A1E19U)
#define COFFEE_FADE_BLACK_POINT     (48)
#define COFFEE_NEEDLE_ANIM_MS       (380)
#define COFFEE_TELEMETRY_STEP_MS    (80U)
#define COFFEE_STEAM_START_PCT      (45)
#define COFFEE_STEAM_LINGER_MS      (3200U)

enum {
    COFFEE_EXTRACTION_START = 20,
    COFFEE_RAMP_END = 36,
    COFFEE_CREMA_START = 74,
    COFFEE_WAVE_STEP_MS = 140,
};

typedef struct {
    const char *name;
    const char *description;
    int32_t default_ml;
    int32_t default_temp;
    int32_t default_bar;
    int32_t body;
    int32_t sweetness;
    int32_t crema;
    uint32_t duration_ms;
} coffee_recipe_t;

/* Order matches the 5-cup perspective carousel in scenes/coffee.json. */
static const coffee_recipe_t s_recipes[] = {
    { "Espresso",     "Dark cacao, velvety crema and roasted hazelnut.",    32,  93, 9, 88, 64, 95,  9500 },
    { "Velvet Latte", "Silky steamed microfoam over a sweet double shot.",  210, 91, 8, 72, 86, 76, 11000 },
    { "Ristretto",    "Short, syrupy nectar with bergamot and dark berry.", 22,  94, 9, 96, 74, 98,  8200 },
    { "Cappuccino",   "Dense cinnamon-kissed foam and toasted almond.",     165, 92, 9, 80, 82, 88, 10200 },
    { "Cold Brew",    "Slow-steeped mahogany brew over clear ice.",         240, 85, 6, 62, 84, 38,  8800 },
};

#define COFFEE_RECIPE_COUNT         (sizeof(s_recipes) / sizeof(s_recipes[0]))

/* ==========================================================================
 * State & Scene Synchronization
 * ========================================================================== */

static void select_recipe(coffee_demo_t *demo, uint32_t index)
{
    const coffee_recipe_t *recipe = &s_recipes[index];
    demo->drink = index;
    demo->peak_bar = recipe->default_bar;
    demo->brew_temp = recipe->default_temp;
    demo->cup_ml = recipe->default_ml;
}

static int32_t target_volume_ml(const coffee_demo_t *demo)
{
    return demo->double_shot ? (demo->cup_ml * 3 / 2) : demo->cup_ml;
}

static esp_gsp_transition_t coffee_demo_transition(const coffee_demo_t *demo)
{
    switch (demo->swipe_fx % COFFEE_SWIPE_FX_COUNT) {
    case 1:
        return ESP_GSP_CROSS_FADE;
    case 2:
        return ESP_GSP_FADE_THROUGH_BLACK;
    default:
        return ESP_GSP_SLIDE_LEFT;
    }
}

static void apply_swipe_fx(esp_gsp_handle_t ui, const coffee_demo_t *demo)
{
    static const esp_gsp_swipe_transition_t s_fx_map[COFFEE_SWIPE_FX_COUNT] = {
        ESP_GSP_SWIPE_SLIDE,
        ESP_GSP_SWIPE_CROSS_FADE,
        ESP_GSP_SWIPE_SLIDE_FADE_THROUGH_BLACK,
    };
    const uint8_t fx = demo->swipe_fx % COFFEE_SWIPE_FX_COUNT;
    esp_gsp_set_swipe_transition(ui, s_fx_map[fx]);
    if (fx == 2) {
        esp_gsp_set_swipe_fade_black_point(ui, COFFEE_FADE_BLACK_POINT);
    }
}

static void sync_atelier_scene(esp_gsp_handle_t ui, const coffee_demo_t *demo)
{
    char text[40];
    snprintf(text, sizeof(text), "Ready  ·  %d°C  ·  %d bar", (int)demo->brew_temp, (int)demo->peak_bar);
    gsp_atelier_hero_status_set_text(ui, text);

    gsp_atelier_fx_slide_set_color_rgb888(ui, demo->swipe_fx == 0 ? COFFEE_COLOR_ACCENT : COFFEE_COLOR_ATELIER_IDLE);
    gsp_atelier_fx_fade_set_color_rgb888(ui, demo->swipe_fx == 1 ? COFFEE_COLOR_ACCENT : COFFEE_COLOR_ATELIER_IDLE);
    gsp_atelier_fx_cinema_set_color_rgb888(ui, demo->swipe_fx == 2 ? COFFEE_COLOR_ACCENT : COFFEE_COLOR_ATELIER_IDLE);
}

static void sync_recipe_sliders(esp_gsp_handle_t ui, const coffee_demo_t *demo)
{
    gsp_coffee_pressure_slider_set_value(ui, demo->peak_bar);
    gsp_coffee_temp_slider_set_value(ui, demo->brew_temp);
    gsp_coffee_volume_slider_set_value(ui, demo->cup_ml);
}

static void sync_coffee_scene(esp_gsp_handle_t ui, const coffee_demo_t *demo)
{
    const coffee_recipe_t *recipe = &s_recipes[demo->drink];
    char text[48];

    snprintf(text, sizeof(text), "0%u / 0%u",
             (unsigned int)(demo->drink + 1), (unsigned int)COFFEE_RECIPE_COUNT);
    gsp_coffee_drink_index_set_text(ui, text);
    gsp_coffee_drink_name_set_text(ui, recipe->name);

    snprintf(text, sizeof(text), "%d ml  ·  %d°C  ·  %d bar",
             (int)target_volume_ml(demo), (int)demo->brew_temp, (int)demo->peak_bar);
    gsp_coffee_drink_recipe_set_text(ui, text);
    gsp_coffee_drink_description_set_text(ui, recipe->description);

    gsp_coffee_bar_body_set_value(ui, recipe->body);
    gsp_coffee_bar_sweet_set_value(ui, recipe->sweetness);
    gsp_coffee_bar_crema_set_value(ui, recipe->crema);

    snprintf(text, sizeof(text), "%d bar", (int)demo->peak_bar);
    gsp_coffee_drawer_pressure_set_text(ui, text);
    snprintf(text, sizeof(text), "%d°C", (int)demo->brew_temp);
    gsp_coffee_drawer_temp_set_text(ui, text);
    snprintf(text, sizeof(text), "%d ml", (int)demo->cup_ml);
    gsp_coffee_drawer_volume_set_text(ui, text);
}

static int32_t bar_tenths_to_needle_angle(int32_t bar_tenths)
{
    return (225 + (bar_tenths * 270) / 120) % 360;
}

static void sync_dial_scene(esp_gsp_handle_t ui, const coffee_demo_t *demo, bool animate_needle)
{
    char text[24];
    gsp_dial_temp_arc_set_value(ui, demo->brew_temp);
    snprintf(text, sizeof(text), "%d°C", (int)demo->brew_temp);
    gsp_dial_cockpit_temp_set_text(ui, text);

    const int32_t bar_tenths = demo->peak_bar * 10;
    gsp_dial_bar_arc_set_value(ui, bar_tenths);
    const int32_t angle = bar_tenths_to_needle_angle(bar_tenths);
    if (animate_needle) {
        gsp_dial_bar_needle_animate_angle_to(ui, angle, COFFEE_NEEDLE_ANIM_MS, ESP_GSP_EASE_OUT);
    } else {
        gsp_dial_bar_needle_set_angle(ui, angle);
    }
    snprintf(text, sizeof(text), "%d.0 bar", (int)demo->peak_bar);
    gsp_dial_cockpit_bar_set_text(ui, text);

    gsp_dial_preset_6_set_color_rgb888(ui, demo->peak_bar == 6 ? COFFEE_COLOR_ACCENT : COFFEE_COLOR_DIAL_IDLE);
    gsp_dial_preset_9_set_color_rgb888(ui, demo->peak_bar == 9 ? COFFEE_COLOR_ACCENT : COFFEE_COLOR_DIAL_IDLE);
    gsp_dial_preset_10_set_color_rgb888(ui, demo->peak_bar == 10 ? COFFEE_COLOR_ACCENT : COFFEE_COLOR_DIAL_IDLE);
}

/* ==========================================================================
 * Brew Telemetry Simulation
 * ========================================================================== */

static int32_t brew_pressure_tenths(int32_t progress, int32_t peak_bar, bool preinfusion)
{
    const int32_t preinf = preinfusion ? 24 : 45;
    const int32_t peak = peak_bar * 10;

    if (progress < COFFEE_EXTRACTION_START) {
        return progress * preinf / COFFEE_EXTRACTION_START;
    }
    if (progress < COFFEE_RAMP_END) {
        return preinf + (progress - COFFEE_EXTRACTION_START) * (peak - preinf) /
               (COFFEE_RAMP_END - COFFEE_EXTRACTION_START);
    }
    if (progress < COFFEE_CREMA_START) {
        return peak;
    }
    return (100 - progress) * peak / (100 - COFFEE_CREMA_START);
}

static int32_t brew_flow_tenths(int32_t progress, int32_t peak_bar)
{
    if (progress < 12) {
        return 3;
    }
    if (progress < COFFEE_EXTRACTION_START) {
        return 8;
    }
    if (progress < COFFEE_CREMA_START) {
        return 14 + (peak_bar - 6) * 3 + (progress - COFFEE_EXTRACTION_START) / 6;
    }
    const int32_t tail = (100 - progress) * 24 / (100 - COFFEE_CREMA_START);
    return tail > 0 ? tail : 0;
}

static void update_brew_telemetry(esp_gsp_handle_t ui, coffee_demo_t *demo,
                                  uint32_t elapsed, uint32_t duration, int32_t progress)
{
    /* Completion owns a separate sample even if it falls in the last 80 ms interval. */
    const uint32_t sample = elapsed < duration ? elapsed / COFFEE_TELEMETRY_STEP_MS
                                              : duration / COFFEE_TELEMETRY_STEP_MS + 1;
    if (sample == demo->last_sample) {
        return;
    }

    const int32_t pressure = brew_pressure_tenths(progress, demo->peak_bar, demo->preinfusion);
    const int32_t flow = brew_flow_tenths(progress, demo->peak_bar);
    const int32_t yield_ml = (target_volume_ml(demo) * progress) / 100;

    char text[48];
    snprintf(text, sizeof(text), "%d.%d bar  ·  %d ml",
             (int)(pressure / 10), (int)(pressure % 10), (int)yield_ml);
    gsp_brew_live_telemetry_set_text(ui, text);

    snprintf(text, sizeof(text), "%d.%d ml/s", (int)(flow / 10), (int)(flow % 10));
    gsp_brew_live_flow_set_text(ui, text);

    demo->last_sample = sample;
}

static void begin_brew(esp_gsp_handle_t ui, coffee_demo_t *demo, uint32_t now_ms)
{
    char text[32];

    demo->brew_started_ms = now_ms;
    demo->last_progress = -1;
    demo->last_sample = UINT32_MAX;
    demo->steam_visible = false;

    snprintf(text, sizeof(text), "%d°C  ·  Peak %d bar", (int)demo->brew_temp, (int)demo->peak_bar);
    gsp_brew_peak_pressure_set_text(ui, text);
    snprintf(text, sizeof(text), "LIVE  ·  %d BAR", (int)demo->peak_bar);
    gsp_brew_live_badge_set_text(ui, text);
    gsp_brew_brew_drink_set_text(ui, s_recipes[demo->drink].name);
    gsp_brew_brew_stage_set_text(ui, "Pre-infusion");
    gsp_brew_brew_restart_set_text(ui, "Restart Shot");
    gsp_brew_brew_orb_set_value(ui, 0);
    gsp_brew_brew_orb_set_playing(ui, true);
    gsp_brew_brew_morph_set_morph(ui, 0);
    gsp_brew_steam_set_visible(ui, false);
    gsp_brew_brew_ring_set_playing(ui, true);
    gsp_brew_brew_shimmer_set_playing(ui, true);
    coffee_demo_refresh(ui, demo, now_ms);
}

/* ==========================================================================
 * Periodic Refresh & Per-Scene Event Dispatch
 * ========================================================================== */

void coffee_demo_refresh(esp_gsp_handle_t ui, coffee_demo_t *demo, uint32_t now_ms)
{
    if (demo->scene == GSP_BUNDLE_SCENE_TASTING && demo->wave_step > 0) {
        if ((int32_t)(now_ms - demo->wave_next_ms) >= 0) {
            if (demo->wave_step == 1) {
                gsp_tasting_card_roast_set_flipped(ui, demo->cards_flipped);
                demo->wave_step = 2;
                demo->wave_next_ms = now_ms + COFFEE_WAVE_STEP_MS;
            } else if (demo->wave_step == 2) {
                gsp_tasting_card_latte_set_flipped(ui, demo->cards_flipped);
                demo->wave_step = 0;
            }
        }
        return;
    }

    if (demo->scene != GSP_BUNDLE_SCENE_BREW) {
        return;
    }

    const uint32_t elapsed = now_ms - demo->brew_started_ms;
    const uint32_t duration = s_recipes[demo->drink].duration_ms;
    const int32_t progress = elapsed >= duration ? 100 : (int32_t)(elapsed * 100 / duration);
    update_brew_telemetry(ui, demo, elapsed, duration, progress);

    const bool steam = progress >= COFFEE_STEAM_START_PCT && elapsed < duration + COFFEE_STEAM_LINGER_MS;
    if (steam != demo->steam_visible) {
        gsp_brew_steam_set_visible(ui, steam);
        demo->steam_visible = steam;
    }
    if (progress == demo->last_progress) {
        return;
    }

    char text[8];
    snprintf(text, sizeof(text), "%u%%", (unsigned int)progress);
    gsp_brew_brew_percent_set_text(ui, text);
    gsp_brew_brew_arc_set_value(ui, progress);
    gsp_brew_brew_ring_set_value(ui, progress);
    gsp_brew_brew_orb_set_value(ui, progress);
    gsp_brew_brew_morph_set_morph(ui, progress);

    if (progress == 100) {
        gsp_brew_brew_stage_set_text(ui, "Ready to Enjoy");
        gsp_brew_brew_restart_set_text(ui, "Brew Again");
        gsp_brew_brew_ring_set_playing(ui, false);
        gsp_brew_brew_shimmer_set_playing(ui, false);
    } else if (progress >= COFFEE_CREMA_START && demo->last_progress < COFFEE_CREMA_START) {
        gsp_brew_brew_stage_set_text(ui, "Crema Finish");
    } else if (progress >= COFFEE_EXTRACTION_START && demo->last_progress < COFFEE_EXTRACTION_START) {
        gsp_brew_brew_stage_set_text(ui, "Golden Extraction");
    }
    demo->last_progress = progress;
}

static void handle_scene_changed(esp_gsp_handle_t ui, coffee_demo_t *demo, uint16_t scene_id, uint32_t now_ms)
{
    demo->scene = scene_id;
    demo->wave_step = 0;

    switch (scene_id) {
    case GSP_BUNDLE_SCENE_ATELIER:
        apply_swipe_fx(ui, demo);
        sync_atelier_scene(ui, demo);
        break;
    case GSP_BUNDLE_SCENE_COFFEE:
        gsp_coffee_drinks_set_value(ui, (int32_t)demo->drink);
        sync_recipe_sliders(ui, demo);
        gsp_coffee_preinfuse_toggle_set_checked(ui, demo->preinfusion);
        gsp_coffee_double_toggle_set_checked(ui, demo->double_shot);
        sync_coffee_scene(ui, demo);
        break;
    case GSP_BUNDLE_SCENE_DIAL:
        sync_dial_scene(ui, demo, false);
        break;
    case GSP_BUNDLE_SCENE_BREW:
        begin_brew(ui, demo, now_ms);
        break;
    default:
        break;
    }
}

static bool handle_menu_event(esp_gsp_handle_t ui, coffee_demo_t *demo, const esp_gsp_event_t *event)
{
    if (gsp_coffee_event_is_select_drink(event)) {
        int32_t selected = 0;
        if (gsp_coffee_drinks_get_value(ui, &selected) == ESP_GSP_OK &&
                selected >= 0 && selected < (int32_t)COFFEE_RECIPE_COUNT &&
                (uint32_t)selected != demo->drink) {
            select_recipe(demo, (uint32_t)selected);
            sync_recipe_sliders(ui, demo);
            sync_coffee_scene(ui, demo);
        }
        return true;
    }
    if (gsp_coffee_event_is_set_pressure(event)) {
        int32_t val = 0;
        if (gsp_coffee_pressure_slider_get_value(ui, &val) == ESP_GSP_OK && val != demo->peak_bar) {
            demo->peak_bar = val;
            sync_coffee_scene(ui, demo);
        }
        return true;
    }
    if (gsp_coffee_event_is_set_temp(event)) {
        int32_t val = 0;
        if (gsp_coffee_temp_slider_get_value(ui, &val) == ESP_GSP_OK && val != demo->brew_temp) {
            demo->brew_temp = val;
            sync_coffee_scene(ui, demo);
        }
        return true;
    }
    if (gsp_coffee_event_is_set_volume(event)) {
        int32_t val = 0;
        if (gsp_coffee_volume_slider_get_value(ui, &val) == ESP_GSP_OK && val != demo->cup_ml) {
            demo->cup_ml = val;
            sync_coffee_scene(ui, demo);
        }
        return true;
    }
    if (gsp_coffee_event_is_toggle_preinfuse(event)) {
        bool checked = demo->preinfusion;
        if (gsp_coffee_preinfuse_toggle_get_checked(ui, &checked) == ESP_GSP_OK) {
            demo->preinfusion = checked;
            sync_coffee_scene(ui, demo);
        }
        return true;
    }
    if (gsp_coffee_event_is_toggle_double(event)) {
        bool checked = demo->double_shot;
        if (gsp_coffee_double_toggle_get_checked(ui, &checked) == ESP_GSP_OK) {
            demo->double_shot = checked;
            sync_coffee_scene(ui, demo);
        }
        return true;
    }
    return false;
}

static bool handle_dial_event(esp_gsp_handle_t ui, coffee_demo_t *demo, const esp_gsp_event_t *event)
{
    if (gsp_dial_event_is_set_temp_arc(event)) {
        int32_t val = 0;
        if (gsp_dial_temp_arc_get_value(ui, &val) == ESP_GSP_OK && val != demo->brew_temp) {
            demo->brew_temp = val;
            char text[16];
            snprintf(text, sizeof(text), "%d°C", (int)demo->brew_temp);
            gsp_dial_cockpit_temp_set_text(ui, text);
        }
        return true;
    }
    if (gsp_dial_event_is_preset_bar(event)) {
        const int32_t bar = (int32_t)event->arg;
        if (bar >= 6 && bar <= 10) {
            demo->peak_bar = bar;
            sync_dial_scene(ui, demo, true);
        }
        return true;
    }
    return false;
}

esp_gsp_err_t coffee_demo_on_event(esp_gsp_handle_t ui, coffee_demo_t *demo,
                                   const esp_gsp_event_t *event, uint32_t now_ms)
{
    if (!demo->peak_bar) {
        select_recipe(demo, 0);
        demo->preinfusion = true;
    }

    if (event->type == ESP_GSP_EVENT_SCENE_CHANGED) {
        handle_scene_changed(ui, demo, event->scene_id, now_ms);
        return ESP_GSP_OK;
    }

    /* Atelier cover */
    if (gsp_atelier_event_is_choose_coffee(event)) {
        return esp_gsp_goto_scene(ui, GSP_BUNDLE_SCENE_COFFEE, coffee_demo_transition(demo));
    }
    if (gsp_atelier_event_is_set_swipe_fx(event)) {
        demo->swipe_fx = (uint8_t)(event->arg % COFFEE_SWIPE_FX_COUNT);
        apply_swipe_fx(ui, demo);
        sync_atelier_scene(ui, demo);
        return ESP_GSP_OK;
    }
    if (gsp_atelier_event_is_jump_scene(event)) {
        if (event->arg >= GSP_BUNDLE_SCENE_ATELIER && event->arg <= GSP_BUNDLE_SCENE_SHOWCASE) {
            return esp_gsp_goto_scene(ui, (uint16_t)event->arg, coffee_demo_transition(demo));
        }
        return ESP_GSP_OK;
    }

    /* Menu & dial scenes */
    if (handle_menu_event(ui, demo, event) || handle_dial_event(ui, demo, event)) {
        return ESP_GSP_OK;
    }
    if (gsp_coffee_event_is_brew(event) || gsp_dial_event_is_brew(event)) {
        return esp_gsp_goto_scene(ui, GSP_BUNDLE_SCENE_BREW, coffee_demo_transition(demo));
    }

    /* Brew, tasting & showcase controls */
    if (gsp_brew_event_is_restart_brew(event)) {
        begin_brew(ui, demo, now_ms);
        return ESP_GSP_OK;
    }
    if (gsp_brew_event_is_back_to_coffee(event)) {
        return esp_gsp_goto_scene(ui, GSP_BUNDLE_SCENE_COFFEE, ESP_GSP_SLIDE_RIGHT);
    }
    if (gsp_tasting_event_is_flip_all(event)) {
        demo->cards_flipped = !demo->cards_flipped;
        gsp_tasting_card_origin_set_flipped(ui, demo->cards_flipped);
        demo->wave_step = 1;
        demo->wave_next_ms = now_ms + COFFEE_WAVE_STEP_MS;
        return ESP_GSP_OK;
    }
    if (gsp_showcase_event_is_cycle_swipe_fx(event)) {
        demo->swipe_fx = (uint8_t)((demo->swipe_fx + 1U) % COFFEE_SWIPE_FX_COUNT);
        apply_swipe_fx(ui, demo);
        return ESP_GSP_OK;
    }

    /* Return to factory screen */
    if (gsp_atelier_event_is_factory(event) || gsp_coffee_event_is_factory(event) ||
            gsp_dial_event_is_factory(event) || gsp_brew_event_is_factory(event) ||
            gsp_tasting_event_is_factory(event)) {
        return esp_gsp_goto_scene(ui, GSP_BUNDLE_SCENE_FACTORY, ESP_GSP_FADE_THROUGH_BLACK);
    }

    return ESP_GSP_OK;
}
