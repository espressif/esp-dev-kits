idf_component_register(
    SRCS
        "src/bsp_audio.c"
        "src/bsp_ethernet.c"
        "src/bsp_led.c"
    INCLUDE_DIRS "include"
    REQUIRES esp_driver_gpio esp_driver_i2c esp_driver_i2s esp_codec_dev esp_eth espressif__led_strip
)
