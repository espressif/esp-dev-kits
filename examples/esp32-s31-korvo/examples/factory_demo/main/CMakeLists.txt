idf_component_register(
    SRCS
        "main.c"
        "services/factory_audio.c"
        "services/factory_board.c"
        "services/factory_camera.c"
        "services/factory_usb_hid.c"
        "ui/bean_view.c"
        "ui/coffee_demo.c"
        "ui/factory_ui.c"
    INCLUDE_DIRS
        "."
        "services"
        "ui"
    PRIV_REQUIRES
        esp32_s31_korvo
        esp_driver_ppa
        esp_mm
        esp_timer
        heap
)

gsp_add_bundle(${COMPONENT_LIB}
    SCENES "../scenes/factory.json"
           "../scenes/atelier.json"
           "../scenes/coffee.json"
           "../scenes/dial.json"
           "../scenes/brew.json"
           "../scenes/tasting.json"
           "../scenes/showcase.json"
    PIXEL_FORMAT rgb565
    FONT_CODEC a8_rle
    IMAGE_PNG)
