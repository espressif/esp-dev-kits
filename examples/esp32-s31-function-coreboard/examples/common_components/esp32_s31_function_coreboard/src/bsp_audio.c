/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "bsp/esp32_s31_function_coreboard.h"
#include "driver/i2c_master.h"
#include "driver/i2s_std.h"
#include "esp_check.h"
#include "esp_codec_dev_defaults.h"
#include "esp_log.h"

static const char *TAG = "bsp_audio";

static i2c_master_bus_handle_t s_audio_i2c_bus;
static i2s_chan_handle_t s_audio_tx_chan;
static i2s_chan_handle_t s_audio_rx_chan;
static const audio_codec_data_if_t *s_audio_data_if;

static esp_err_t bsp_audio_i2c_init(void)
{
    if (s_audio_i2c_bus) {
        return ESP_OK;
    }

    const i2c_master_bus_config_t bus_cfg = {
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .sda_io_num = BSP_AUDIO_I2C_SDA,
        .scl_io_num = BSP_AUDIO_I2C_SCL,
        .i2c_port = BSP_AUDIO_I2C_PORT,
        .flags = {
            .enable_internal_pullup = true,
        },
    };

    ESP_RETURN_ON_ERROR(i2c_new_master_bus(&bus_cfg, &s_audio_i2c_bus),
                        TAG, "create audio I2C bus failed");
    ESP_LOGI(TAG, "Audio I2C bus initialized (SDA=%d, SCL=%d)",
             BSP_AUDIO_I2C_SDA, BSP_AUDIO_I2C_SCL);
    return ESP_OK;
}

static i2s_std_config_t bsp_audio_default_i2s_config(void)
{
    const i2s_std_config_t config = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(BSP_AUDIO_DEFAULT_SAMPLE_RATE),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(BSP_AUDIO_DEFAULT_BITS_PER_SAMPLE, I2S_SLOT_MODE_STEREO),
        .gpio_cfg = {
            .mclk = BSP_AUDIO_I2S_MCLK,
            .bclk = BSP_AUDIO_I2S_SCLK,
            .ws = BSP_AUDIO_I2S_LRCLK,
            .dout = BSP_AUDIO_I2S_SDOUT,
            .din = BSP_AUDIO_I2S_DSIN,
        },
    };
    return config;
}

esp_err_t bsp_audio_init(const i2s_std_config_t *i2s_config)
{
    if (s_audio_data_if) {
        return ESP_OK;
    }

    i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(BSP_AUDIO_I2S_PORT, I2S_ROLE_MASTER);
    chan_cfg.auto_clear = true;
    ESP_RETURN_ON_ERROR(i2s_new_channel(&chan_cfg, &s_audio_tx_chan, &s_audio_rx_chan),
                        TAG, "create I2S channels failed");

    const i2s_std_config_t default_cfg = bsp_audio_default_i2s_config();
    const i2s_std_config_t *active_cfg = i2s_config ? i2s_config : &default_cfg;

    esp_err_t ret = i2s_channel_init_std_mode(s_audio_tx_chan, active_cfg);
    ESP_GOTO_ON_ERROR(ret, err_del_chan, TAG, "init I2S TX std mode failed");
    ret = i2s_channel_init_std_mode(s_audio_rx_chan, active_cfg);
    ESP_GOTO_ON_ERROR(ret, err_del_chan, TAG, "init I2S RX std mode failed");
    ret = i2s_channel_enable(s_audio_tx_chan);
    ESP_GOTO_ON_ERROR(ret, err_del_chan, TAG, "enable I2S TX failed");
    ret = i2s_channel_enable(s_audio_rx_chan);
    ESP_GOTO_ON_ERROR(ret, err_disable_tx, TAG, "enable I2S RX failed");

    audio_codec_i2s_cfg_t i2s_data_cfg = {
        .port = BSP_AUDIO_I2S_PORT,
        .tx_handle = s_audio_tx_chan,
        .rx_handle = s_audio_rx_chan,
    };
    s_audio_data_if = audio_codec_new_i2s_data(&i2s_data_cfg);
    ESP_GOTO_ON_FALSE(s_audio_data_if, ESP_FAIL, err_disable_rx, TAG,
                      "create audio I2S data interface failed");

    ESP_LOGI(TAG, "Audio I2S initialized");
    return ESP_OK;

err_disable_rx:
    (void)i2s_channel_disable(s_audio_rx_chan);
err_disable_tx:
    (void)i2s_channel_disable(s_audio_tx_chan);
err_del_chan:
    (void)i2s_del_channel(s_audio_rx_chan);
    (void)i2s_del_channel(s_audio_tx_chan);
    s_audio_rx_chan = NULL;
    s_audio_tx_chan = NULL;
    return ret;
}

esp_codec_dev_handle_t bsp_audio_codec_init(void)
{
    static esp_codec_dev_handle_t codec;
    if (codec) {
        return codec;
    }

    ESP_RETURN_ON_FALSE(bsp_audio_i2c_init() == ESP_OK, NULL, TAG, "audio I2C init failed");
    ESP_RETURN_ON_FALSE(bsp_audio_init(NULL) == ESP_OK, NULL, TAG, "audio I2S init failed");

    const audio_codec_gpio_if_t *gpio_if = audio_codec_new_gpio();
    ESP_RETURN_ON_FALSE(gpio_if, NULL, TAG, "create codec GPIO interface failed");

    audio_codec_i2c_cfg_t i2c_cfg = {
        .port = BSP_AUDIO_I2C_PORT,
        .addr = ES8311_CODEC_DEFAULT_ADDR,
        .bus_handle = s_audio_i2c_bus,
    };
    const audio_codec_ctrl_if_t *ctrl_if = audio_codec_new_i2c_ctrl(&i2c_cfg);
    if (!ctrl_if) {
        ESP_LOGE(TAG, "create codec I2C control interface failed");
        goto err_gpio;
    }

    es8311_codec_cfg_t es8311_cfg = {
        .ctrl_if = ctrl_if,
        .gpio_if = gpio_if,
        .codec_mode = ESP_CODEC_DEV_WORK_MODE_BOTH,
        .pa_pin = BSP_AUDIO_PA_CTRL,
        .pa_reverted = false,
        .master_mode = false,
        .use_mclk = true,
        .hw_gain = {
            .pa_voltage = 5.0f,
            .codec_dac_voltage = 3.3f,
        },
        .mclk_div = I2S_MCLK_MULTIPLE_256,
    };
    const audio_codec_if_t *codec_if = es8311_codec_new(&es8311_cfg);
    if (!codec_if) {
        ESP_LOGE(TAG, "create ES8311 codec interface failed");
        goto err_ctrl;
    }

    esp_codec_dev_cfg_t dev_cfg = {
        .dev_type = ESP_CODEC_DEV_TYPE_IN_OUT,
        .codec_if = codec_if,
        .data_if = s_audio_data_if,
    };
    codec = esp_codec_dev_new(&dev_cfg);
    if (codec) {
        return codec;
    }

    ESP_LOGE(TAG, "create ES8311 device failed");
    audio_codec_delete_codec_if(codec_if);
err_ctrl:
    audio_codec_delete_ctrl_if(ctrl_if);
err_gpio:
    audio_codec_delete_gpio_if(gpio_if);
    return NULL;
}
