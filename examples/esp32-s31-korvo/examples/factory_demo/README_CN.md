# ESP32-S31-Korvo-1 Factory Demo

[English](./README.md)

## 快速入门

在 ES8389 版开发板上接好 4.3 英寸 LCD、DVP 摄像头和扬声器，通过 USB Type-C 转 UART 接口连接电脑。

编译视频资源需要 FFmpeg，请确保 `ffmpeg` 和 `ffprobe` 均在 `PATH` 中。

在 [ESP-IDF](https://docs.espressif.com/projects/esp-idf/zh_CN/latest/esp32s31/get-started/index.html) `release/v6.1` 终端中执行以下命令，将 `PORT` 换成实际串口号。首次构建需联网。

```sh
git clone --recursive https://github.com/espressif/esp-dev-kits.git
cd esp-dev-kits/examples/esp32-s31-korvo/examples/factory_demo
python -m pip install -U esp-gsp-tools
idf.py set-target esp32s31
idf.py build
idf.py -p PORT flash monitor
```

## 功能测试

| 操作 | 预期现象 |
|---|---|
| 上电 | 首页显示相机预览，状态由 **WAIT** 变为 **OK**。预览中断 1 秒后显示 **ERR**。 |
| 点击 **Record** 并说话 | 录音 3 秒后自动回放。 |
| 插入可写的 FAT 格式 microSD 卡，点击 **Probe** | 读写校验成功后显示 **OK**。 |
| 依次按 **set**、**mode**、**vol-**、**vol+** | LED 依次亮琥珀色、蓝色、绿色、红色。 |
| 在 Type-A 接口接入 USB 键鼠 | 打字或移动鼠标时，输入计数增加。 |

点击 **Coffee Demo** 体验六个 ESP-GSP 场景。在轮盘和 3D 模型外横滑切页，点击 **Factory** 返回相机预览。

从 BSP 0.1.0 升级到 0.2.0 时，请参照 [`app_start_ui()`](./main/main.c) 用 `bsp_display_new()` 和 `bsp_touch_new()` 替代旧的 LVGL 接口。
