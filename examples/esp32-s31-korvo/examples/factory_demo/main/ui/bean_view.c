/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 */

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bean_view.h"
#include "bundle_gsp.h"
#ifdef ESP_PLATFORM
#include "esp_cache.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#endif

#define VIEW_LAT_STEPS 24
#define VIEW_LON_STEPS 36
#define VIEW_MAX_VERTS ((VIEW_LAT_STEPS + 1) * VIEW_LON_STEPS + 180)
#define VIEW_MAX_FACES (2 * VIEW_LAT_STEPS * VIEW_LON_STEPS + 360)
#define VIEW_TAU 6.28318531f
#define VIEW_HALF (BEAN_VIEW_SIZE / 2)

/* Central 3D stage hit box in screen coordinates (matches showcase.json). */
#define STAGE_MIN_X           (240)
#define STAGE_MAX_X           (560)
#define STAGE_MIN_Y           (72)
#define STAGE_MAX_Y           (410)

#define BEAN_MODEL_COUNT      (3U)
#define BEAN_LIGHT_RIG_COUNT  (3U)
#define BEAN_COLOR_ACTIVE     (0xB86E42U)
#define BEAN_COLOR_IDLE       (0x241C1AU)

typedef struct {
    float x, y, z;
    float nx, ny, nz;
    int sx, sy;
    int r, g, b;
} v3_t;

typedef struct {
    int i0, i1, i2;
    float depth;
} tri_t;

typedef struct {
    /* Realistic espresso-roast studio lighting palette */
    float bean_r, bean_g, bean_b;
    float metal_r, metal_g, metal_b;
    float key_r, key_g, key_b;
    float rim_r, rim_g, rim_b;
    float bg_r, bg_g, bg_b;
    float glow_r, glow_g, glow_b;
} light_rig_t;

static const light_rig_t RIGS[3] = {
    { // Warm studio
        0.45f, 0.185f, 0.084f,  0.78f, 0.54f, 0.36f,  1.12f, 0.96f, 0.80f,
        0.96f, 0.76f, 0.58f,  36.0f, 31.0f, 26.0f,  13.0f, 11.0f, 9.0f,
    },
    { // Cool daylight
        0.44f, 0.26f, 0.16f,  0.72f, 0.77f, 0.82f,  1.02f, 1.05f, 1.10f,
        0.76f, 0.88f, 1.00f,  34.0f, 31.0f, 28.0f,  12.0f, 13.0f, 14.0f,
    },
    { // Copper and slate
        0.48f, 0.24f, 0.13f,  0.82f, 0.58f, 0.40f,  1.12f, 0.90f, 0.70f,
        0.56f, 0.82f, 0.96f,  35.0f, 30.0f, 26.0f,  13.0f, 11.0f, 11.0f,
    },
};

static const char *const MODEL_NAMES[3] = {
    "Artisan Bean",
    "Espresso Cup",
    "Brass Ring",
};

/* 256-entry L1-resident sine LUT (40.74366543 = 256 / (2*pi)) */
static float s_sin_lut[256];
static uint8_t s_bean_tone[512];
static bool s_lut_ready = false;

static void ensure_sin_lut(void)
{
    if (s_lut_ready) {
        return;
    }
    for (int i = 0; i < 256; i++) {
        s_sin_lut[i] = sinf((float)i * (VIEW_TAU / 256.0f));
    }
    for (size_t i = 0; i < sizeof(s_bean_tone); i++) {
        const float light = (float)i / 256.0f;
        const float mapped = light / (0.82f + light * 0.65f);
        s_bean_tone[i] = (uint8_t)(255.0f * sqrtf(mapped));
    }
    s_lut_ready = true;
}

static inline int bean_tone(float light)
{
    const int index = (int)(light * 256.0f);
    return s_bean_tone[index < 0 ? 0 : index > 511 ? 511 : index];
}

static inline float fast_sin(float x)
{
    int32_t idx = (int32_t)(x * 40.7436654f);
    return s_sin_lut[(uint32_t)idx & 255u];
}

static inline float fast_cos(float x)
{
    int32_t idx = (int32_t)(x * 40.7436654f) + 64;
    return s_sin_lut[(uint32_t)idx & 255u];
}

/* Single Newton-Raphson fast reciprocal square root (~0.15% max error, zero fdiv/sqrtf) */
static inline float fast_rsqrt(float x)
{
    union {
        float f;
        uint32_t u;
    } conv;
    conv.f = x;
    conv.u = 0x5f3759dfu - (conv.u >> 1);
    float y = conv.f;
    return y * (1.5f - 0.5f * x * y * y);
}

static inline uint16_t pack_rgb565(int r, int g, int b)
{
    if ((unsigned)r > 255u) r = r < 0 ? 0 : 255;
    if ((unsigned)g > 255u) g = g < 0 ? 0 : 255;
    if ((unsigned)b > 255u) b = b < 0 ? 0 : 255;
    return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

static inline uint16_t blend_rgb565_alpha8(uint16_t bg, int fr, int fg, int fb, int a256)
{
    if (a256 >= 255) {
        return pack_rgb565(fr, fg, fb);
    }
    int br = (bg >> 8) & 0xF8;
    int bg_g = (bg >> 3) & 0xFC;
    int bb = (bg << 3) & 0xF8;
    int inv = 256 - a256;
    return pack_rgb565((fr * a256 + br * inv) >> 8,
                       (fg * a256 + bg_g * inv) >> 8,
                       (fb * a256 + bb * inv) >> 8);
}

static inline uint16_t blend_add_rgb565(uint16_t dst, int ar, int ag, int ab)
{
    int r = ((dst >> 8) & 0xF8) + ar;
    int g = ((dst >> 3) & 0xFC) + ag;
    int b = ((dst << 3) & 0xF8) + ab;
    return pack_rgb565(r, g, b);
}

static void build_studio_backdrop(uint16_t *dst, uint8_t light_rig)
{
    const light_rig_t *rig = &RIGS[light_rig % 3];
    float glow_x[BEAN_VIEW_SIZE], shadow_x[BEAN_VIEW_SIZE];
    for (int x = 0; x < BEAN_VIEW_SIZE; x++) {
        const float dx = ((float)x - 144.0f) / 144.0f;
        const float sx = ((float)x - 144.0f) / 68.0f;
        glow_x[x] = expf(-dx * dx * 1.45f);
        shadow_x[x] = expf(-sx * sx * 1.55f);
    }
    for (int y = 0; y < BEAN_VIEW_SIZE; y++) {
        const float dy = ((float)y - 134.0f) / 144.0f;
        const float sy = ((float)y - 263.0f) / 22.0f;
        const float glow_y = expf(-dy * dy * 1.45f);
        const float shadow_y = 0.54f * expf(-sy * sy * 1.55f);
        for (int x = 0; x < BEAN_VIEW_SIZE; x++) {
            const float glow = glow_x[x] * glow_y;
            const float shad = 1.0f - shadow_x[x] * shadow_y;

            /* Fine isotropic film grain (avoids directional moire in RGB565) */
            uint32_t h = (uint32_t)(x * 374761393u + y * 668265263u);
            h = (h ^ (h >> 13)) * 1274126177u;
            int grain = (int)((h >> 29) & 3u) - 1;

            int r = (int)((rig->bg_r + rig->glow_r * glow) * shad) + grain;
            int g = (int)((rig->bg_g + rig->glow_g * glow) * shad) + grain;
            int b = (int)((rig->bg_b + rig->glow_b * glow) * shad) + grain;
            dst[y * BEAN_VIEW_SIZE + x] = pack_rgb565(r, g, b);
        }
    }
}

/* ==========================================================================
 * Analytical Ray-Cast Bean Renderer (Dual-Core Band Split)
 * ========================================================================== */

#define BEAN_RADIUS_X             (81.0f)
#define BEAN_RADIUS_Y             (112.0f)
#define BEAN_RADIUS_Z             (61.0f)
#define BEAN_CAM_Z                (520.0f)
#define BEAN_WORKER_STACK_BYTES   (4096)

typedef struct {
    float m00, m01, m02;
    float m11, m12;
    float m20, m21, m22;
    float inv_rx, inv_ry, inv_rz;
    float inv_rx2, inv_ry2, inv_rz2;
    float ox_l, oy_l, oz_l;
    float os_x, os_y, os_z;
    float c_term;
    float d_ldx, d_ldz, d_sdx, d_sdz;
    float float_y;
    float sample_offset;
    int sample_step;
    int x0, x1, y0, y1;
    bool fast_motion;
    const light_rig_t *rig;
} bean_raycast_ctx_t;

static void bean_raycast_prepare(bean_raycast_ctx_t *ctx, float yaw, float pitch,
                                 float float_y, uint8_t light_rig, bool fast_motion)
{
    const float sx = sinf(pitch), cx = cosf(pitch);
    const float sy = sinf(yaw), cy = cosf(yaw);

    /* Inverse rotation M^T = Ry(-yaw) * Rx(-pitch) maps world -> local. */
    ctx->m00 = cy;
    ctx->m01 = sx * sy;
    ctx->m02 = -cx * sy;
    ctx->m11 = cx;
    ctx->m12 = sx;
    ctx->m20 = sy;
    ctx->m21 = -sx * cy;
    ctx->m22 = cx * cy;

    ctx->inv_rx = 1.0f / BEAN_RADIUS_X;
    ctx->inv_ry = 1.0f / BEAN_RADIUS_Y;
    ctx->inv_rz = 1.0f / BEAN_RADIUS_Z;
    ctx->inv_rx2 = ctx->inv_rx * ctx->inv_rx;
    ctx->inv_ry2 = ctx->inv_ry * ctx->inv_ry;
    ctx->inv_rz2 = ctx->inv_rz * ctx->inv_rz;

    ctx->ox_l = ctx->m02 * BEAN_CAM_Z;
    ctx->oy_l = ctx->m12 * BEAN_CAM_Z;
    ctx->oz_l = ctx->m22 * BEAN_CAM_Z;
    ctx->os_x = ctx->ox_l * ctx->inv_rx;
    ctx->os_y = ctx->oy_l * ctx->inv_ry;
    ctx->os_z = ctx->oz_l * ctx->inv_rz;
    ctx->c_term = ctx->os_x * ctx->os_x + ctx->os_y * ctx->os_y + ctx->os_z * ctx->os_z - 1.0f;

    const float ext_x = sqrtf((ctx->m00 * BEAN_RADIUS_X) * (ctx->m00 * BEAN_RADIUS_X) +
                              (ctx->m20 * BEAN_RADIUS_Z) * (ctx->m20 * BEAN_RADIUS_Z)) * 1.18f + 4.0f;
    const float ext_y = sqrtf((ctx->m01 * BEAN_RADIUS_X) * (ctx->m01 * BEAN_RADIUS_X) +
                              (ctx->m11 * BEAN_RADIUS_Y) * (ctx->m11 * BEAN_RADIUS_Y) +
                              (ctx->m21 * BEAN_RADIUS_Z) * (ctx->m21 * BEAN_RADIUS_Z)) * 1.18f + 4.0f;
    const int cy_px = VIEW_HALF - (int)float_y;
    ctx->y0 = cy_px - (int)ext_y;
    if (ctx->y0 < 0) {
        ctx->y0 = 0;
    }
    ctx->y1 = cy_px + (int)ext_y;
    if (ctx->y1 >= BEAN_VIEW_SIZE) {
        ctx->y1 = BEAN_VIEW_SIZE - 1;
    }
    ctx->x0 = VIEW_HALF - (int)ext_x;
    if (ctx->x0 < 0) {
        ctx->x0 = 0;
    }
    ctx->x1 = VIEW_HALF + (int)ext_x;
    if (ctx->x1 >= BEAN_VIEW_SIZE) {
        ctx->x1 = BEAN_VIEW_SIZE - 1;
    }

    ctx->fast_motion = fast_motion;
    ctx->sample_step = fast_motion ? 2 : 1;
    ctx->sample_offset = fast_motion ? 0.5f : 0.0f;
    ctx->d_ldx = ctx->m00 * (float)ctx->sample_step;
    ctx->d_ldz = ctx->m20 * (float)ctx->sample_step;
    ctx->d_sdx = ctx->d_ldx * ctx->inv_rx;
    ctx->d_sdz = ctx->d_ldz * ctx->inv_rz;
    ctx->float_y = float_y;
    ctx->rig = &RIGS[light_rig % BEAN_LIGHT_RIG_COUNT];
}

static void bean_raycast_render_band(uint16_t *pixels, const bean_raycast_ctx_t *ctx,
                                     int y_start, int y_end)
{
    const light_rig_t *rig = ctx->rig;
    const float key_r = rig->key_r, key_g = rig->key_g, key_b = rig->key_b;
    const float rim_r = rig->rim_r, rim_g = rig->rim_g, rim_b = rig->rim_b;
    const float bean_r = rig->bean_r, bean_g = rig->bean_g, bean_b = rig->bean_b;

    /* World-space studio lighting vectors (normalized). */
    const float l1x = -0.50f, l1y = 0.56f, l1z = 0.66f;
    const float h1x = -0.292f, h1y = 0.327f, h1z = 0.899f;
    const float l2x = 0.58f, l2y = -0.42f, l2z = 0.69f;
    const float rlx = 0.74f, rly = 0.36f, rlz = 0.57f;
    const float inv_pole = 1.0f / (107.0f * 107.0f);

    const float wx0 = (float)(ctx->x0 - VIEW_HALF) + ctx->sample_offset;

    for (int py = y_start; py <= y_end; py++) {
        const float wy = (float)(VIEW_HALF - py) - ctx->float_y;
        const float ldy = ctx->m11 * wy - ctx->m12 * BEAN_CAM_Z;
        const float sdy = ldy * ctx->inv_ry;
        const float sdy2 = sdy * sdy;
        const float os_y_sdy = ctx->os_y * sdy;

        uint16_t *row = pixels + py * BEAN_VIEW_SIZE;
        float ldx = ctx->m00 * wx0 + ctx->m01 * wy - ctx->m02 * BEAN_CAM_Z;
        float ldz = ctx->m20 * wx0 + ctx->m21 * wy - ctx->m22 * BEAN_CAM_Z;
        float sdx = ldx * ctx->inv_rx;
        float sdz = ldz * ctx->inv_rz;

        for (int px = ctx->x0; px <= ctx->x1;
                px += ctx->sample_step, ldx += ctx->d_ldx, ldz += ctx->d_ldz,
                sdx += ctx->d_sdx, sdz += ctx->d_sdz) {
            const float a = sdx * sdx + sdy2 + sdz * sdz;
            const float b = ctx->os_x * sdx + os_y_sdy + ctx->os_z * sdz;
            const float disc = b * b - a * ctx->c_term;
            if (disc <= 0.0f) {
                continue;
            }

            /* Fast sqrt via disc * fast_rsqrt(disc) — exact to <0.15%, zero sqrtf. */
            const float sqrt_d = disc * fast_rsqrt(disc);
            int a256 = (int)(disc * 200.0f);
            if (a256 > 255) {
                a256 = 255;
            }

            const float t = (-b - sqrt_d) / a;
            const float lx = ctx->ox_l + t * ldx;
            const float ly = ctx->oy_l + t * ldy;
            const float lz = ctx->oz_l + t * ldz;

            /* Analytical ellipsoid normal. */
            float lnx = lx * ctx->inv_rx2;
            float lny = ly * ctx->inv_ry2;
            float lnz = lz * ctx->inv_rz2;
            float inv_n = fast_rsqrt(lnx * lnx + lny * lny + lnz * lnz);
            lnx *= inv_n;
            lny *= inv_n;
            lnz *= inv_n;

            /* Anatomical coffee bean center crease (front face lz > -4). */
            float ao = 1.0f;
            float chaff = 0.0f;
            float rough_boost = 0.0f;

            if (lz > -4.0f) {
                float pole_fade = 1.0f - (ly * ly) * inv_pole;
                if (pole_fade > 0.0f) {
                    pole_fade = pole_fade * pole_fade;
                    float face_fade = (lz + 4.0f) * 0.08f;
                    if (face_fade > 1.0f) {
                        face_fade = 1.0f;
                    }
                    const float mask = pole_fade * face_fade;

                    const float seam_x = 8.5f * fast_sin(ly * 0.032f)
                                       + 2.6f * fast_sin(ly * 0.078f + 0.5f)
                                       + ly * 0.045f;
                    const float u = lx - seam_x;
                    const float au = fabsf(u);

                    if (au < 34.0f) {
                        const float s = 1.0f - au * (1.0f / 34.0f);
                        const float sign_u = (u >= 0.0f) ? -1.0f : 1.0f;
                        lnx += sign_u * s * (1.0f - s) * 1.15f * mask;
                        ao *= (1.0f - 0.16f * s * s * mask);

                        if (au < 11.5f) {
                            const float f = 1.0f - au * (1.0f / 11.5f);
                            const float f2 = f * f;
                            lnx += sign_u * f * (1.0f - f2 * 0.65f) * 2.35f * mask;
                            lnz += 0.25f * f2 * mask;
                            ao *= (1.0f - 0.89f * f2 * mask);
                            rough_boost = f2 * mask;

                            if (au < 2.2f) {
                                const float cf = 1.0f - au * (1.0f / 2.2f);
                                float wave = 0.65f + 0.35f * fast_sin(ly * 0.29f + lx * 0.15f);
                                chaff = cf * mask * wave * 0.68f;
                            }
                        }
                    }
                }
            }

            /* Fine organic roasted pore micro-bump (L1 LUT, zero libm calls). */
            const float f1 = fast_sin(lx * 0.19f + lz * 0.23f) * fast_cos(ly * 0.17f - lx * 0.11f);
            const float f2 = fast_sin(lx * 0.47f - ly * 0.41f + lz * 0.37f) * fast_cos(ly * 0.53f + lz * 0.31f);
            lnx += f1 * 0.038f + f2 * 0.026f;
            lny += f2 * 0.031f - f1 * 0.024f;

            /* Local-space grain stays locked to the bean surface during rotation. */
            uint32_t grain = (uint32_t)(int32_t)(lx * 0.72f) * 374761393u
                             ^ (uint32_t)(int32_t)(ly * 0.72f) * 668265263u
                             ^ (uint32_t)(int32_t)(lz * 0.72f) * 2246822519u;
            grain = (grain ^ (grain >> 13)) * 1274126177u;
            const float roast = (float)(grain >> 26) * (1.0f / 63.0f);

            /* Re-normalize perturbed local normal and rotate to world space (m10 == 0). */
            inv_n = fast_rsqrt(lnx * lnx + lny * lny + lnz * lnz);
            lnx *= inv_n;
            lny *= inv_n;
            lnz *= inv_n;

            const float wnx = ctx->m00 * lnx + ctx->m20 * lnz;
            const float wny = ctx->m01 * lnx + ctx->m11 * lny + ctx->m21 * lnz;
            const float wnz = ctx->m02 * lnx + ctx->m12 * lny + ctx->m22 * lnz;

            /* Espresso roast material shading. */
            const float mottle = (0.75f + 0.08f * f1 + 0.04f * f2 + 0.16f * roast)
                                 * (lz > 0.0f ? 0.94f : 1.05f);
            float base_r = bean_r * mottle;
            float base_g = bean_g * mottle;
            float base_b = bean_b * mottle;

            if (chaff > 0.01f) {
                const float inv_c = 1.0f - chaff;
                base_r = base_r * inv_c + 0.68f * chaff;
                base_g = base_g * inv_c + 0.52f * chaff;
                base_b = base_b * inv_c + 0.35f * chaff;
            }

            float ndl1 = (wnx * l1x + wny * l1y + wnz * l1z + 0.18f) * (1.0f / 1.18f);
            if (ndl1 < 0.0f) {
                ndl1 = 0.0f;
            }
            float ndl2 = wnx * l2x + wny * l2y + wnz * l2z;
            ndl2 = ndl2 > 0.0f ? ndl2 * 0.35f : 0.0f;

            float ndh = wnx * h1x + wny * h1y + wnz * h1z;
            float spec = 0.0f;
            if (ndh > 0.0f) {
                float s2 = ndh * ndh;
                float s4 = s2 * s2;
                float s8 = s4 * s4;
                float s16 = s8 * s8;
                float s32 = s16 * s16;
                spec = (s8 * 0.15f + s32 * 0.40f) * (1.0f - rough_boost * 0.82f) * ao;
            }

            float fresnel = wnz > 0.0f ? (1.0f - wnz) : 1.0f;
            fresnel = fresnel * fresnel * fresnel;
            float rim_dir = wnx * rlx + wny * rly + wnz * rlz;
            if (rim_dir < 0.0f) {
                rim_dir = 0.0f;
            }
            float rim = fresnel * (0.24f + 0.55f * rim_dir) * ao;

            const float diff = (ndl1 * 1.32f + ndl2) * ao;
            const float ambient = 0.12f * ao;
            float rr = base_r * (ambient + diff * key_r) + key_r * spec * 0.86f + rim_r * rim * 0.52f;
            float gg = base_g * (ambient + diff * key_g) + key_g * spec * 0.76f + rim_g * rim * 0.46f;
            float bb = base_b * (ambient + diff * key_b) + key_b * spec * 0.66f + rim_b * rim * 0.40f;

            uint16_t col = blend_rgb565_alpha8(row[px], bean_tone(rr), bean_tone(gg), bean_tone(bb), a256);
            row[px] = col;
            if (ctx->fast_motion && px < ctx->x1) {
                row[px + 1] = col;
            }
        }
    }
}

#if defined(ESP_PLATFORM) && (CONFIG_FREERTOS_NUMBER_OF_CORES > 1)
typedef struct {
    uint16_t *pixels;
    const bean_raycast_ctx_t *ctx;
    int y_start;
    int y_end;
} bean_worker_job_t;

static TaskHandle_t s_bean_worker_task;
static SemaphoreHandle_t s_bean_worker_done;
static bean_worker_job_t s_bean_worker_job;

static void bean_worker_task(void *arg)
{
    (void)arg;
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        bean_raycast_render_band(s_bean_worker_job.pixels, s_bean_worker_job.ctx,
                                 s_bean_worker_job.y_start, s_bean_worker_job.y_end);
        xSemaphoreGive(s_bean_worker_done);
    }
}

static bool bean_worker_ensure(void)
{
    if (s_bean_worker_task) {
        return true;
    }
    if (!s_bean_worker_done) {
        s_bean_worker_done = xSemaphoreCreateBinary();
        if (!s_bean_worker_done) {
            return false;
        }
    }
    const BaseType_t peer_core = (xPortGetCoreID() == 0) ? 1 : 0;
    BaseType_t ok = xTaskCreatePinnedToCore(bean_worker_task, "bean_3d",
                                            BEAN_WORKER_STACK_BYTES, NULL,
                                            uxTaskPriorityGet(NULL),
                                            &s_bean_worker_task, peer_core);
    return ok == pdPASS;
}
#endif

static void render_bean_raycast(uint16_t *pixels, float yaw, float pitch,
                                float float_y, uint8_t light_rig, bool fast_motion)
{
    bean_raycast_ctx_t ctx;
    bean_raycast_prepare(&ctx, yaw, pitch, float_y, light_rig, fast_motion);

#if defined(ESP_PLATFORM) && (CONFIG_FREERTOS_NUMBER_OF_CORES > 1)
    if (ctx.y1 - ctx.y0 >= 16 && bean_worker_ensure()) {
        const int y_mid = (ctx.y0 + ctx.y1) / 2;
        s_bean_worker_job = (bean_worker_job_t) {
            .pixels = pixels,
            .ctx = &ctx,
            .y_start = y_mid + 1,
            .y_end = ctx.y1,
        };
        xTaskNotifyGive(s_bean_worker_task);
        bean_raycast_render_band(pixels, &ctx, ctx.y0, y_mid);
        xSemaphoreTake(s_bean_worker_done, portMAX_DELAY);
        return;
    }
#endif

    bean_raycast_render_band(pixels, &ctx, ctx.y0, ctx.y1);
}

static void rotate_and_shade(v3_t *v, float x, float y, float z,
                             float nx, float ny, float nz,
                             float sx, float cx, float sy, float cy,
                             float float_y, float shade_mul,
                             float tint_r, float tint_g, float tint_b,
                             const light_rig_t *rig)
{
    float rx = x * cy + z * sy;
    float rz1 = z * cy - x * sy;
    float ry = y * cx - rz1 * sx;
    float rz = y * sx + rz1 * cx;

    float rnx = nx * cy + nz * sy;
    float rnz1 = nz * cy - nx * sy;
    float rny = ny * cx - rnz1 * sx;
    float rnz = ny * sx + rnz1 * cx;
    float inv = fast_rsqrt(rnx * rnx + rny * rny + rnz * rnz + 1e-6f);
    rnx *= inv;
    rny *= inv;
    rnz *= inv;

    v->x = rx;
    v->y = ry + float_y;
    v->z = rz;
    v->nx = rnx;
    v->ny = rny;
    v->nz = rnz;

    const float persp = 480.0f / (480.0f - rz);
    v->sx = (int)(VIEW_HALF + rx * persp);
    v->sy = (int)(VIEW_HALF - (ry + float_y) * persp);

    float ndl = -rnx * 0.50f + rny * 0.56f + rnz * 0.66f;
    if (ndl < 0.0f) ndl = 0.0f;
    float ndh = -rnx * 0.292f + rny * 0.327f + rnz * 0.899f;
    float spec = 0.0f;
    if (ndh > 0.0f) {
        spec = ndh * ndh;
        spec *= spec;
        spec *= spec;
        spec *= spec;
    }

    float fill = rnx * 0.52f - rny * 0.55f + rnz * 0.45f;
    fill = fill > 0.0f ? fill * 0.24f : 0.0f;
    float fresnel = rnz > 0.0f ? (1.0f - rnz) : 1.0f;
    fresnel = fresnel * fresnel * fresnel * 0.45f;

    float mr = rig->metal_r * tint_r;
    float mg = rig->metal_g * tint_g;
    float mb = rig->metal_b * tint_b;

    float rr = (mr * (0.18f + fill) + mr * rig->key_r * ndl * 0.92f +
                rig->key_r * spec * 0.68f + rig->rim_r * fresnel) * shade_mul;
    float gg = (mg * (0.18f + fill) + mg * rig->key_g * ndl * 0.92f +
                rig->key_g * spec * 0.66f + rig->rim_g * fresnel) * shade_mul;
    float bb = (mb * (0.18f + fill) + mb * rig->key_b * ndl * 0.92f +
                rig->key_b * spec * 0.62f + rig->rim_b * fresnel) * shade_mul;

    v->r = (int)(fminf(1.0f, rr) * 255.0f);
    v->g = (int)(fminf(1.0f, gg) * 255.0f);
    v->b = (int)(fminf(1.0f, bb) * 255.0f);
}

static int compare_tris(const void *left, const void *right)
{
    const tri_t *a = left;
    const tri_t *b = right;
    return (a->depth > b->depth) - (a->depth < b->depth);
}

static void draw_gouraud_tri(uint16_t *pixels, const v3_t *v0, const v3_t *v1, const v3_t *v2)
{
    const v3_t *a = v0, *b = v1, *c = v2;
    if (a->sy > b->sy) { const v3_t *t = a; a = b; b = t; }
    if (b->sy > c->sy) { const v3_t *t = b; b = c; c = t; }
    if (a->sy > b->sy) { const v3_t *t = a; a = b; b = t; }

    int total_h = c->sy - a->sy;
    if (total_h <= 0) {
        return;
    }

    int y_start = a->sy < 0 ? 0 : a->sy;
    int y_end = c->sy >= BEAN_VIEW_SIZE ? BEAN_VIEW_SIZE - 1 : c->sy;

    for (int y = y_start; y <= y_end; y++) {
        bool upper = (y < b->sy) || (b->sy == c->sy);
        int seg_h = upper ? (b->sy - a->sy) : (c->sy - b->sy);
        if (seg_h <= 0) seg_h = 1;

        int num_a = y - a->sy;
        int num_b = upper ? (y - a->sy) : (y - b->sy);

        int xA = a->sx + (c->sx - a->sx) * num_a / total_h;
        int rA = a->r + (c->r - a->r) * num_a / total_h;
        int gA = a->g + (c->g - a->g) * num_a / total_h;
        int bA = a->b + (c->b - a->b) * num_a / total_h;

        int xB, rB, gB, bB;
        if (upper) {
            xB = a->sx + (b->sx - a->sx) * num_b / seg_h;
            rB = a->r + (b->r - a->r) * num_b / seg_h;
            gB = a->g + (b->g - a->g) * num_b / seg_h;
            bB = a->b + (b->b - a->b) * num_b / seg_h;
        } else {
            xB = b->sx + (c->sx - b->sx) * num_b / seg_h;
            rB = b->r + (c->r - b->r) * num_b / seg_h;
            gB = b->g + (c->g - b->g) * num_b / seg_h;
            bB = b->b + (c->b - b->b) * num_b / seg_h;
        }

        if (xA > xB) {
            int t;
            t = xA; xA = xB; xB = t;
            t = rA; rA = rB; rB = t;
            t = gA; gA = gB; gB = t;
            t = bA; bA = bB; bB = t;
        }

        int span = xB - xA;
        if (span <= 0) {
            if (xA >= 0 && xA < BEAN_VIEW_SIZE) {
                pixels[y * BEAN_VIEW_SIZE + xA] = pack_rgb565(rA, gA, bA);
            }
            continue;
        }

        int dr = (rB - rA) * 4096 / span;
        int dg = (gB - gA) * 4096 / span;
        int db = (bB - bA) * 4096 / span;
        int r_cur = rA << 12;
        int g_cur = gA << 12;
        int b_cur = bA << 12;

        int x0 = xA;
        if (x0 < 0) {
            r_cur += dr * (-x0);
            g_cur += dg * (-x0);
            b_cur += db * (-x0);
            x0 = 0;
        }
        int x1 = xB >= BEAN_VIEW_SIZE ? BEAN_VIEW_SIZE - 1 : xB;
        uint16_t *row = pixels + y * BEAN_VIEW_SIZE;
        for (int x = x0; x <= x1; x++) {
            int r = r_cur >> 12;
            int g = g_cur >> 12;
            int b = b_cur >> 12;
            row[x] = (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
            r_cur += dr;
            g_cur += dg;
            b_cur += db;
        }
    }
}

static void draw_line_additive(uint16_t *pixels, int x0, int y0, int x1, int y1, int r, int g, int b)
{
    int dx = abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        if ((unsigned)x0 < BEAN_VIEW_SIZE && (unsigned)y0 < BEAN_VIEW_SIZE) {
            uint16_t *p = &pixels[y0 * BEAN_VIEW_SIZE + x0];
            *p = blend_add_rgb565(*p, r, g, b);
        }
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * err;
        if (e2 >= dy) { err += dy; x0 += sx; }
        if (e2 <= dx) { err += dx; y0 += sy; }
    }
}

static void build_model_bean_wire(v3_t *verts, tri_t *tris, size_t *out_tris,
                                  float sx, float cx, float sy, float cy,
                                  float float_y, const light_rig_t *rig)
{
    const int lat = 16, lon = 28;
    for (int r = 0; r <= lat; r++) {
        float v = (float)r * (VIEW_TAU * 0.5f) / (float)lat;
        float sv = fast_sin(v), cv = fast_cos(v);
        float y = 102.0f * cv;
        float seam_x = 8.5f * fast_sin(y * 0.032f) + y * 0.045f;
        for (int s = 0; s < lon; s++) {
            float u = (float)s * VIEW_TAU / (float)lon;
            float x = 72.0f * sv * fast_cos(u);
            float z = 54.0f * sv * fast_sin(u);
            if (z > 0.0f && fabsf(x - seam_x) < 16.0f) {
                float t = 1.0f - fabsf(x - seam_x) * (1.0f / 16.0f);
                z -= 18.0f * t * t * sv;
            }
            rotate_and_shade(&verts[r * lon + s], x, y, z, x * (1.0f / 72.0f), y * (1.0f / 102.0f), z * (1.0f / 54.0f),
                             sx, cx, sy, cy, float_y, 1.0f, 1.0f, 1.0f, 1.0f, rig);
        }
    }
    size_t tc = 0;
    for (int r = 0; r < lat; r++) {
        for (int s = 0; s < lon; s++) {
            int n = (s + 1) % lon;
            int a = r * lon + s, b = (r + 1) * lon + s, c = (r + 1) * lon + n, d = r * lon + n;
            tris[tc++] = (tri_t){ a, c, b, verts[a].z + verts[b].z + verts[c].z };
            tris[tc++] = (tri_t){ a, d, c, verts[a].z + verts[c].z + verts[d].z };
        }
    }
    *out_tris = tc;
}

static void build_model_cup(v3_t *verts, tri_t *tris, size_t *out_tris,
                            float sx, float cx, float sy, float cy,
                            float float_y, const light_rig_t *rig)
{
    static const float prof_r[17] = {
        0.0f, 34.0f, 40.0f, 47.0f, 55.0f, 63.0f, 69.0f, 74.0f, 77.0f,
        78.0f, 73.0f, 70.0f, 66.0f, 52.0f, 36.0f, 18.0f, 0.0f
    };
    static const float prof_y[17] = {
        -64.0f, -64.0f, -60.0f, -49.0f, -32.0f, -11.0f, 12.0f, 34.0f, 52.0f,
        58.0f, 60.0f, 52.0f, 44.0f, 46.0f, 47.0f, 48.0f, 48.5f
    };
    const int rings = 16;
    const int lon = VIEW_LON_STEPS;

    for (int r = 0; r <= rings; r++) {
        float rad = prof_r[r];
        float y = prof_y[r];
        int rp = r > 0 ? r - 1 : 0;
        int rn = r < rings ? r + 1 : rings;
        float dr = prof_r[rn] - prof_r[rp];
        float dy = prof_y[rn] - prof_y[rp];
        bool is_crema = (r >= 12);

        for (int s = 0; s < lon; s++) {
            float u = (float)s * VIEW_TAU / (float)lon;
            float cu = fast_cos(u), su = fast_sin(u);
            if (is_crema) {
                float swirl = 0.85f + 0.16f * fast_sin(u * 4.0f + rad * 0.11f);
                rotate_and_shade(&verts[r * lon + s], rad * cu, y, rad * su,
                                 dy * cu, -dr, dy * su,
                                 sx, cx, sy, cy, float_y, 0.96f,
                                 0.88f * swirl, 0.62f * swirl, 0.34f * swirl, rig);
            } else {
                rotate_and_shade(&verts[r * lon + s], rad * cu, y, rad * su,
                                 dy * cu, -dr, dy * su,
                                 sx, cx, sy, cy, float_y, 1.05f,
                                 1.15f, 1.24f, 1.32f, rig);
            }
        }
    }

    size_t tc = 0;
    for (int r = 0; r < rings; r++) {
        for (int s = 0; s < lon; s++) {
            int next = (s + 1) % lon;
            int a = r * lon + s;
            int b = (r + 1) * lon + s;
            int c = (r + 1) * lon + next;
            int d = r * lon + next;
            tris[tc++] = (tri_t){ a, b, c, verts[a].z + verts[b].z + verts[c].z };
            tris[tc++] = (tri_t){ a, c, d, verts[a].z + verts[c].z + verts[d].z };
        }
    }

    const int base_v = (rings + 1) * lon;
    const int h_seg = 14, h_tube = 8;
    for (int i = 0; i <= h_seg; i++) {
        float t = (float)i / (float)h_seg;
        float ang = -1.72f + t * 3.44f;
        float ca = fast_cos(ang), sa = fast_sin(ang);
        float cx_h = 58.0f + 38.0f * ca;
        float cy_h = -2.0f + 34.0f * sa;
        float tx = -38.0f * sa, ty = 34.0f * ca;
        float invt = fast_rsqrt(tx * tx + ty * ty);
        float outx = ty * invt, outy = -tx * invt;

        for (int j = 0; j < h_tube; j++) {
            float phi = (float)j * VIEW_TAU / (float)h_tube;
            float cp = fast_cos(phi), sp = fast_sin(phi);
            float nx = outx * cp, ny = outy * cp, nz = sp;
            rotate_and_shade(&verts[base_v + i * h_tube + j],
                             cx_h + nx * 7.5f, cy_h + ny * 7.5f, nz * 7.5f,
                             nx, ny, nz, sx, cx, sy, cy, float_y, 1.04f,
                             1.15f, 1.24f, 1.32f, rig);
        }
    }
    for (int i = 0; i < h_seg; i++) {
        for (int j = 0; j < h_tube; j++) {
            int jn = (j + 1) % h_tube;
            int a = base_v + i * h_tube + j;
            int b = base_v + (i + 1) * h_tube + j;
            int c = base_v + (i + 1) * h_tube + jn;
            int d = base_v + i * h_tube + jn;
            tris[tc++] = (tri_t){ a, c, b, verts[a].z + verts[b].z + verts[c].z };
            tris[tc++] = (tri_t){ a, d, c, verts[a].z + verts[c].z + verts[d].z };
        }
    }
    *out_tris = tc;
}

static void build_model_ring(v3_t *verts, tri_t *tris, size_t *out_tris,
                             float sx, float cx, float sy, float cy,
                             float float_y, const light_rig_t *rig)
{
    const int major = VIEW_LON_STEPS;
    const int minor = VIEW_LAT_STEPS;
    const float R = 72.0f;
    const float r_base = 24.0f;

    for (int i = 0; i <= minor; i++) {
        float v = (float)i * VIEW_TAU / (float)minor;
        float cv = fast_cos(v), sv = fast_sin(v);
        float rr = r_base * (0.94f + 0.08f * fast_cos(v * 2.0f));
        for (int j = 0; j < major; j++) {
            float u = (float)j * VIEW_TAU / (float)major;
            float cu = fast_cos(u), su = fast_sin(u);
            float ring = R + rr * cv;
            float brushed = 0.94f + 0.08f * fast_sin(u * 12.0f);
            rotate_and_shade(&verts[i * major + j],
                             ring * cu, rr * sv * 1.18f, ring * su,
                             cv * cu, sv * 0.85f, cv * su,
                             sx, cx, sy, cy, float_y, brushed,
                             1.10f, 0.98f, 0.82f, rig);
        }
    }

    size_t tc = 0;
    for (int i = 0; i < minor; i++) {
        for (int j = 0; j < major; j++) {
            int jn = (j + 1) % major;
            int a = i * major + j;
            int b = (i + 1) * major + j;
            int c = (i + 1) * major + jn;
            int d = i * major + jn;
            tris[tc++] = (tri_t){ a, b, c, verts[a].z + verts[b].z + verts[c].z };
            tris[tc++] = (tri_t){ a, c, d, verts[a].z + verts[c].z + verts[d].z };
        }
    }
    *out_tris = tc;
}

static void bean_view_render(uint16_t *pixels, const uint16_t *backdrop,
                             float yaw, float pitch, float phase,
                             uint8_t model, uint8_t light_rig, bool wireframe,
                             bool fast_motion)
{
    static v3_t verts[VIEW_MAX_VERTS];
    static tri_t tris[VIEW_MAX_FACES];
    size_t tri_count = 0;

    ensure_sin_lut();

    const light_rig_t *rig = &RIGS[light_rig % 3];
    const float float_y = fast_sin(phase * 1.2f) * 3.0f;

    if (backdrop) {
        memcpy(pixels, backdrop, BEAN_VIEW_PIXELS * sizeof(uint16_t));
    } else {
        build_studio_backdrop(pixels, light_rig);
    }

    /* Model 0 solid uses our high-speed per-pixel analytical ray-caster */
    if ((model % 3) == 0 && !wireframe) {
        render_bean_raycast(pixels, yaw, pitch, float_y, light_rig, fast_motion);
        return;
    }

    const float sx = sinf(pitch), cx = cosf(pitch);
    const float sy = sinf(yaw), cy = cosf(yaw);
    switch (model % 3) {
    case 1:
        build_model_cup(verts, tris, &tri_count, sx, cx, sy, cy, float_y, rig);
        break;
    case 2:
        build_model_ring(verts, tris, &tri_count, sx, cx, sy, cy, float_y, rig);
        break;
    default:
        build_model_bean_wire(verts, tris, &tri_count, sx, cx, sy, cy, float_y, rig);
        break;
    }

    size_t vis_count = 0;
    for (size_t i = 0; i < tri_count; i++) {
        const v3_t *a = &verts[tris[i].i0];
        const v3_t *b = &verts[tris[i].i1];
        const v3_t *c = &verts[tris[i].i2];
        int cross = (b->sx - a->sx) * (c->sy - a->sy) - (b->sy - a->sy) * (c->sx - a->sx);
        if (!wireframe && cross >= 0) {
            continue;
        }
        tris[vis_count++] = tris[i];
    }

    if (wireframe) {
        int wr = (int)(rig->rim_r * 95.0f + 40.0f);
        int wg = (int)(rig->rim_g * 95.0f + 35.0f);
        int wb = (int)(rig->rim_b * 95.0f + 30.0f);
        for (size_t i = 0; i < vis_count; i += 2) {
            const v3_t *a = &verts[tris[i].i0];
            const v3_t *b = &verts[tris[i].i1];
            const v3_t *c = &verts[tris[i].i2];
            float depth_f = (tris[i].depth + 300.0f) * (1.0f / 600.0f);
            if (depth_f < 0.25f) depth_f = 0.25f;
            if (depth_f > 1.0f) depth_f = 1.0f;
            draw_line_additive(pixels, a->sx, a->sy, b->sx, b->sy,
                               (int)(wr * depth_f), (int)(wg * depth_f), (int)(wb * depth_f));
            draw_line_additive(pixels, b->sx, b->sy, c->sx, c->sy,
                               (int)(wr * depth_f), (int)(wg * depth_f), (int)(wb * depth_f));
        }
    } else {
        qsort(tris, vis_count, sizeof(tris[0]), compare_tris);
        for (size_t i = 0; i < vis_count; i++) {
            draw_gouraud_tri(pixels, &verts[tris[i].i0], &verts[tris[i].i1], &verts[tris[i].i2]);
        }
    }
}

static void release_pixels(void *ctx)
{
    bool *busy = ctx;
    *busy = false;
}

/* ==========================================================================
 * GSP View Controller & Touch Interaction
 * ========================================================================== */

static void sync_showcase_ui(esp_gsp_handle_t ui, const bean_view_t *view)
{
    gsp_showcase_model_title_set_text(ui, MODEL_NAMES[view->model % BEAN_MODEL_COUNT]);
    gsp_showcase_wire_btn_set_text(ui, view->wireframe ? "Solid View" : "Wireframe");

    gsp_showcase_btn_model_0_set_color_rgb888(ui, view->model == 0 ? BEAN_COLOR_ACTIVE : BEAN_COLOR_IDLE);
    gsp_showcase_btn_model_1_set_color_rgb888(ui, view->model == 1 ? BEAN_COLOR_ACTIVE : BEAN_COLOR_IDLE);
    gsp_showcase_btn_model_2_set_color_rgb888(ui, view->model == 2 ? BEAN_COLOR_ACTIVE : BEAN_COLOR_IDLE);
}

static void update_pose_telemetry(esp_gsp_handle_t ui, const bean_view_t *view)
{
    int yaw_deg = (int)(view->yaw * 57.29578f) % 360;
    if (yaw_deg < 0) yaw_deg += 360;
    int pitch_deg = (int)(view->pitch * 57.29578f);
    char text[32];
    snprintf(text, sizeof(text), "%03d°  ·  %+03d°", yaw_deg, pitch_deg);
    gsp_showcase_pose_telemetry_set_text(ui, text);
}

static bool has_inertia(const bean_view_t *view)
{
    return fabsf(view->vel_yaw) > 0.0008f || fabsf(view->vel_pitch) > 0.0008f;
}

esp_gsp_err_t bean_view_refresh(esp_gsp_handle_t ui, bean_view_t *view)
{
    if (!view->active || !view->pixels) {
        return ESP_GSP_OK;
    }

    view->phase += 0.04f;
    if (view->phase > VIEW_TAU * 100.0f) {
        view->phase -= VIEW_TAU * 100.0f;
    }

    if (!view->tracking) {
        if (has_inertia(view)) {
            view->yaw = remainderf(view->yaw + view->vel_yaw, VIEW_TAU);
            view->pitch = fminf(1.42f, fmaxf(-1.42f, view->pitch + view->vel_pitch));
            view->vel_yaw *= 0.92f;
            view->vel_pitch *= 0.89f;
            view->dirty = true;
        } else if (view->auto_spin) {
            view->yaw = remainderf(view->yaw + 0.015f, VIEW_TAU);
            view->dirty = true;
        }
    }

    if (!view->dirty) {
        return ESP_GSP_OK;
    }

    if (view->backdrop && view->cached_backdrop_rig != view->light_rig) {
        build_studio_backdrop(view->backdrop, view->light_rig);
        view->cached_backdrop_rig = view->light_rig;
    }

    for (size_t i = 0; i < BEAN_VIEW_BUFFER_COUNT; i++) {
        if (view->busy[i]) {
            continue;
        }

        uint16_t *pixels = view->pixels + i * BEAN_VIEW_PIXELS;
        bean_view_render(pixels, view->backdrop, view->yaw, view->pitch,
                         view->phase, view->model, view->light_rig, view->wireframe,
                         view->tracking || has_inertia(view));
#ifdef ESP_PLATFORM
        esp_err_t cache_ret = esp_cache_msync(pixels, BEAN_VIEW_PIXELS * sizeof(*pixels),
                                              ESP_CACHE_MSYNC_FLAG_DIR_C2M);
        if (cache_ret != ESP_OK) {
            view->dirty = false;
            return cache_ret;
        }
#endif
        esp_gsp_canvas_frame_t frame = ESP_GSP_CANVAS_FRAME_INIT();
        frame.pixels = pixels;
        frame.size_bytes = BEAN_VIEW_PIXELS * sizeof(*pixels);
        frame.stride_bytes = BEAN_VIEW_SIZE * sizeof(*pixels);
        frame.on_release = release_pixels;
        frame.release_ctx = &view->busy[i];
        view->busy[i] = true;
        esp_gsp_err_t ret = gsp_showcase_bean_canvas_canvas_try_submit_frame(ui, &frame);
        if (ret != ESP_GSP_OK) {
            view->busy[i] = false;
            if (ret == ESP_GSP_ERR_TIMEOUT) {
                return ESP_GSP_OK;
            }
            view->dirty = false;
            return ret;
        }
        view->dirty = false;
        if (!view->tracking && (++view->telemetry_div & 15u) == 0u) {
            update_pose_telemetry(ui, view);
        }
        break;
    }
    return ESP_GSP_OK;
}

static void reset_pose(bean_view_t *view)
{
    view->yaw = 0.28f;
    view->pitch = -0.18f;
    view->vel_yaw = 0.0f;
    view->vel_pitch = 0.0f;
    view->dirty = true;
}

esp_gsp_err_t bean_view_event(esp_gsp_handle_t ui, bean_view_t *view, const esp_gsp_event_t *event)
{
    if (event->type == ESP_GSP_EVENT_SCENE_CHANGED) {
        view->active = event->scene_id == GSP_BUNDLE_SCENE_SHOWCASE;
        view->tracking = false;
        view->pointer_down = false;
        if (view->active) {
            reset_pose(view);
            sync_showcase_ui(ui, view);
            update_pose_telemetry(ui, view);
        }
        return ESP_GSP_OK;
    }

    if (gsp_atelier_event_is_showcase(event)) {
        return esp_gsp_goto_scene(ui, GSP_BUNDLE_SCENE_SHOWCASE, ESP_GSP_SLIDE_LEFT);
    }
    if (gsp_showcase_event_is_factory(event)) {
        return esp_gsp_goto_scene(ui, GSP_BUNDLE_SCENE_FACTORY, ESP_GSP_FADE_THROUGH_BLACK);
    }
    if (gsp_showcase_event_is_reset_pose(event)) {
        reset_pose(view);
        update_pose_telemetry(ui, view);
    } else if (gsp_showcase_event_is_select_light(event)) {
        view->light_rig = (uint8_t)(event->arg % BEAN_LIGHT_RIG_COUNT);
        view->dirty = true;
    } else if (gsp_showcase_event_is_select_model(event)) {
        view->model = (uint8_t)(event->arg % BEAN_MODEL_COUNT);
        view->pitch = view->model == 1 ? 0.36f : (view->model == 2 ? 0.50f : -0.18f);
        view->vel_yaw = 0.08f;
        view->dirty = true;
        sync_showcase_ui(ui, view);
    } else if (gsp_showcase_event_is_toggle_wireframe(event)) {
        view->wireframe = !view->wireframe;
        view->dirty = true;
        sync_showcase_ui(ui, view);
    } else if (gsp_showcase_event_is_toggle_spin(event)) {
        view->auto_spin = !view->auto_spin;
        view->dirty = true;
    }
    return ESP_GSP_OK;
}

bool bean_view_intercept(esp_gsp_handle_t ui, int32_t x, int32_t y, bool pressed, void *user_ctx)
{
    bean_view_t *view = user_ctx;
    if (!view->active) {
        return false;
    }

    if (!pressed) {
        const bool was_tracking = view->tracking;
        view->pointer_down = false;
        view->tracking = false;
        if (was_tracking) {
            view->dirty = true;
            update_pose_telemetry(ui, view);
        }
        return was_tracking;
    }

    if (!view->pointer_down) {
        view->pointer_down = true;
        const bool in_stage = (x >= STAGE_MIN_X && x <= STAGE_MAX_X &&
                               y >= STAGE_MIN_Y && y <= STAGE_MAX_Y);
        esp_gsp_component_motion_t drawer = {0};
        const bool drawer_closed =
            esp_gsp_component_get_motion(ui, GSP_SHOWCASE_OBJ_KEY_CONTROLS, &drawer) == ESP_GSP_OK &&
            drawer.value == 0 && !drawer.dragging && !drawer.settling;
        view->tracking = in_stage && drawer_closed;
        view->last_x = x;
        view->last_y = y;
        if (view->tracking) {
            view->vel_yaw = 0.0f;
            view->vel_pitch = 0.0f;
        }
        return view->tracking;
    }

    if (view->tracking) {
        const int32_t dx = x - view->last_x;
        const int32_t dy = y - view->last_y;
        if (dx != 0 || dy != 0) {
            const float dyaw = (float)dx * 0.015f;
            const float dpitch = (float)dy * 0.015f;
            view->yaw = remainderf(view->yaw + dyaw, VIEW_TAU);
            view->pitch = fminf(1.42f, fmaxf(-1.42f, view->pitch + dpitch));
            view->vel_yaw = view->vel_yaw * 0.45f + dyaw * 0.55f;
            view->vel_pitch = view->vel_pitch * 0.45f + dpitch * 0.55f;
            view->last_x = x;
            view->last_y = y;
            view->dirty = true;
        }
        return true;
    }
    return false;
}
