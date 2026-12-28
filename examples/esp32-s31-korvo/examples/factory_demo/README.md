# ESP32-S31-Korvo-1 Factory Demo

[中文](./README_CN.md)

## Quick Start

On the ES8389 board, attach the 4.3-inch LCD, DVP camera, and speaker. Connect the USB Type-C to UART port to your computer.

Install FFmpeg with `ffmpeg` and `ffprobe` on your `PATH` to build the video assets.

Run these commands in an [ESP-IDF](https://docs.espressif.com/projects/esp-idf/en/latest/esp32s31/get-started/index.html) `release/v6.1` terminal. Replace `PORT` with your serial port. The first build needs internet access.

```sh
git clone --recursive https://github.com/espressif/esp-dev-kits.git
cd esp-dev-kits/examples/esp32-s31-korvo/examples/factory_demo
python -m pip install -U esp-gsp-tools
idf.py set-target esp32s31
idf.py build
idf.py -p PORT flash monitor
```

## Feature Checks

| Action | Expected behavior |
|---|---|
| Power on | The camera status changes from **WAIT** to **OK** when the preview starts. A one-second stall triggers **ERR**. |
| Tap **Record** and speak | Playback starts after three seconds. |
| Insert a writable FAT microSD card and tap **Probe** | **OK** confirms the read/write check passed. |
| Press **set**, **mode**, **vol-**, and **vol+** in order | The LED turns amber, blue, green, then red. |
| Plug a USB keyboard or mouse into Type-A | Typing or moving the mouse increments the input counter. |

Tap **Coffee Demo** to explore six ESP-GSP scenes. Swipe horizontally outside the carousel and 3D model to change pages. Tap **Factory** to resume the camera preview.

When upgrading from BSP 0.1.0 to 0.2.0, replace the LVGL helpers with `bsp_display_new()` and `bsp_touch_new()` as shown in [`app_start_ui()`](./main/main.c).
