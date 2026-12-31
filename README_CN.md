# esp-dev-kits

[![Documentation Status](https://dl.espressif.com/AE/docs/docs_latest.svg)](https://docs.espressif.com/projects/esp-dev-kits/zh_CN/latest)

<a href="https://espressif.github.io/esp-launchpad/?flashConfigURL=https://dl.espressif.com/AE/esp-dev-kits/config.toml">
    <img alt="Try it with ESP Launchpad" src="https://espressif.github.io/esp-launchpad/assets/try_with_launchpad.png" width="200" height="56">
</a>

* [English Version](./README.md)

## 概述

esp-dev-kits 深入介绍了部分内嵌 ESP32、ESP32-S2、ESP32-S3、ESP32-C3、ESP32-C5、ESP32-P4 或 ESP32-S31 等 SoC 芯片的乐鑫开发板。如果您想获取乐鑫开发板的完整列表，请参阅乐鑫官网 [产品 > 开发板](https://www.espressif.com/zh-hans/products/devkits) 页面。您可以使用 esp-dev-kits 快速入门乐鑫开发板，构建您的物联网应用。

esp-dev-kits 主要包含以下与乐鑫开发板相关的信息：

- 用户指南
- 硬件参考
- 固件
- 示例代码


## 使用 esp-dev-kits 进行开发

### 快速入门

由于 esp-dev-kits 依赖 ESP-IDF 的基础功能和编译工具，因此您首先需要完成 ESP-IDF 开发环境的搭建。如果这是您首次使用 ESP-IDF，请参考 [ESP32](https://docs.espressif.com/projects/esp-idf/zh_CN/latest/esp32/get-started/index.html)、[ESP32-S2](https://docs.espressif.com/projects/esp-idf/zh_CN/latest/esp32s2/get-started/index.html)、[ESP32-S3](https://docs.espressif.com/projects/esp-idf/zh_CN/latest/esp32s3/index.html)、[ESP32-C3](https://docs.espressif.com/projects/esp-idf/zh_CN/latest/esp32c3/get-started/index.html)、[ESP32-C5](https://docs.espressif.com/projects/esp-idf/zh_CN/latest/esp32c5/get-started/index.html)、[ESP32-P4](https://docs.espressif.com/projects/esp-idf/zh_CN/latest/esp32p4/get-started/index.html) 或 [ESP32-S31](https://docs.espressif.com/projects/esp-idf/zh_CN/latest/esp32s31/get-started/index.html) SoC 的 **快速入门** 文档。

您可以点击以下任意开发板，开始搭建环境并使用 esp-dev-kits。


### 支持开发板

**ESP32-S31 系列开发板**

|<div style="width: 150pt">开发板</div> |图片|描述|
|:----:|:----:|:----|
| [ESP32-S31-Function-CoreBoard-1](https://docs.espressif.com/projects/esp-dev-kits/zh_CN/latest/esp32s31/esp32-s31-function-coreboard-1/index.html)| [<img src="docs/_static/esp32-s31-function-coreboard-1/esp32-s31-function-coreboard-1-isometric.png" alt ="ESP32-S31-Function-CoreBoard-1" align="center" width=200/>](https://docs.espressif.com/projects/esp-dev-kits/zh_CN/latest/esp32s31/esp32-s31-function-coreboard-1/index.html) | ESP32-S31-Function-CoreBoard-1 是一款面向联网 AIoT 原型验证的开发板，搭载 ESP32-S31-WROOM-3 模组，支持 Wi-Fi 6、IEEE 802.15.4、Bluetooth 5.4 (LE + BR/EDR) 与千兆以太网；板载麦克风和扬声器输出接口，关键 IO 全部引出，并支持开箱即用的 AI 语音交互评估。|
| [ESP32-S31-Korvo-1](https://docs.espressif.com/projects/esp-dev-kits/zh_CN/latest/esp32s31/esp32-s31-korvo-1/index.html)| [<img src="docs/_static/esp32-s31-korvo-1/esp32-s31-korvo-1-isometric.png" alt ="ESP32-S31-Korvo-1" align="center" width=200/>](https://docs.espressif.com/projects/esp-dev-kits/zh_CN/latest/esp32s31/esp32-s31-korvo-1/index.html) | ESP32-S31-Korvo-1 是一款面向智能音频与人机交互 (HMI) 应用的多媒体开发板，搭载 ESP32-S31-WROOM-3 模组，配备双麦克风阵列、扬声器输出和 microSD 卡槽，支持语音识别与语音唤醒，并可连接 4.3 英寸 LCD 子板和 DVP 摄像头。|
| [ESP-Mosaico](https://docs.espressif.com/projects/esp-dev-kits/zh_CN/latest/esp32s31/esp-mosaico/index.html)| [<img src="docs/_static/esp-mosaico/esp-mosaico-isometric.png" alt ="ESP-Mosaico" align="center" width=200/>](https://docs.espressif.com/projects/esp-dev-kits/zh_CN/latest/esp32s31/esp-mosaico/index.html) | ESP-Mosaico 是乐鑫基于 ESP32-S31 打造的可扩展智能交互开发套件，集成 480 × 480 QSPI 方形触摸屏、音频编解码与功放、六轴 IMU、双磁力计、SPI NAND flash，并提供左右模块接口，适用于磁吸扩展、运动感知与端侧多媒体等场景。|

**ESP32-P4 系列开发板**

|<div style="width: 150pt">开发板</div> |图片|描述|
|:----:|:----:|:----|
| [ESP32-P4X-Function-EV-Board](https://docs.espressif.com/projects/esp-dev-kits/zh_CN/latest/esp32p4/esp32-p4x-function-ev-board/index.html)| [<img src="docs/_static/esp32-p4x-function-ev-board/esp32-p4x-function-ev-board-isometric_v1.6.png" alt ="ESP32-P4X-Function-EV-BOARD" align="center" width=200/>](https://docs.espressif.com/projects/esp-dev-kits/zh_CN/latest/esp32p4/esp32-p4x-function-ev-board/index.html) | ESP32-P4X-Function-EV-Board 是一款基于 ESP32-P4 芯片的多媒体开发板，搭载 ESP32-C6-MINI-1 模组。ESP32-P4 搭载双核 RISC-V 处理器，支持最大 32 MB PSRAM。此外，ESP32-P4 支持 USB 2.0 标准, MIPI CSI/DSI, H264 Encoder 等多种外设，可满足客户对低成本、高性能、低功耗的多媒体产品的开发需求。|
| [ESP32-P4X-C5-Function-EV-Board](https://docs.espressif.com/projects/esp-dev-kits/zh_CN/latest/esp32p4/esp32-p4x-c5-function-ev-board/index.html)| [<img src="docs/_static/esp32-p4x-c5-function-ev-board/esp32-p4x-c5-function-ev-board/esp32-p4x-c5-function-ev-board-isometric.png" alt ="ESP32-P4X-C5-Function-EV-BOARD" align="center" width=200/>](https://docs.espressif.com/projects/esp-dev-kits/zh_CN/latest/esp32p4/esp32-p4x-c5-function-ev-board/index.html) | ESP32-P4X-Function-EV-Board 是一款基于 ESP32-P4 芯片的多媒体开发板，搭载 ESP32-C5-MINI-1 模组。ESP32-P4 搭载双核 RISC-V 处理器，支持最大 32 MB PSRAM。此外，ESP32-P4 支持 USB 2.0 标准, MIPI CSI/DSI, H264 Encoder 等多种外设，可满足客户对低成本、高性能、低功耗的多媒体产品的开发需求。|
| [ESP32-P4X-C5-Core-Board](https://docs.espressif.com/projects/esp-dev-kits/zh_CN/latest/esp32p4/esp32-p4x-c5-core-board/index.html)| [<img src="docs/_static/esp32-p4x-c5-core-board/esp32-p4x-c5-core-board-isometric.png" alt ="ESP32-P4X-C5-Core-Board" align="center" width=200/>](https://docs.espressif.com/projects/esp-dev-kits/zh_CN/latest/esp32p4/esp32-p4x-c5-core-board/index.html) | ESP32-P4X-C5-Core-Board 是一款基于 ESP32-P4 芯片的多媒体开发板，搭载 ESP32-C5-MINI-1 模组。ESP32-P4 搭载双核 RISC-V 处理器，支持最大 32 MB PSRAM。此外，ESP32-P4 支持 USB 2.0 标准，MIPI CSI/DSI，H264 Encoder 等多种外设，可满足客户对低成本、高性能、低功耗的多媒体产品的开发需求。|
| [ESP32-P4-EYE](https://docs.espressif.com/projects/esp-dev-kits/zh_CN/latest/esp32p4/esp32-p4-eye/index.html)| [<img src="docs/_static/esp32-p4-eye/esp32-p4-eye-isometric.png" alt ="ESP32-P4-EYE" align="center" width=200/>](https://docs.espressif.com/projects/esp-dev-kits/zh_CN/latest/esp32p4/esp32-p4-eye/index.html) | ESP32-P4-EYE 是乐鑫信息科技推出的一款面向摄像头应用的视觉开发板。该设备搭载 ESP32-P4 微控制器和 ESP32-C6 无线模组，支持 MIPI CSI 摄像头接口和 USB 2.0 High-Speed 从机模式。板载功能丰富，包括摄像头、显示屏、麦克风和 MicroSD 卡扩展，使得设备能够实时监测周围环境并采集图像、音频数据。适用于智能安防摄像头、视觉模型检测、物联网边缘计算等需要实时图像处理与无线通信的应用场景。|

**ESP32-C5 系列开发板**

|<div style="width: 150pt">开发板</div> |图片|描述|
|:----:|:----:|:----|
| [ESP-SensairShuttle](https://docs.espressif.com/projects/esp-dev-kits/zh_CN/latest/esp32c5/esp-sensairshuttle/index.html)| [<img src="docs/_static/esp-sensairshuttle/esp-sensairshuttle-board-isometric-v1_0.png" alt ="ESP-SensairShuttle" align="center" width=300/>](https://docs.espressif.com/projects/esp-dev-kits/zh_CN/latest/esp32c5/esp-sensairshuttle/index.html) | ESP-SensairShuttle 是乐鑫携手 Bosch Sensortec 面向动作感知与大模型人机交互场景联合推出的开发板。主控采用 ESP32-C5-WROOM-1-N16R8 模组，支持双频 Wi-Fi 6、Bluetooth 5 (LE)、Zigbee 及 Thread。支持更换传感器子板（BME690、BMI270 & BMM350）实现多维度感知，同时支持外接麦克风与扬声器，可对接大语言模型实现 AI 语音交互。|

**ESP32-C3 系列开发板**

|<div style="width: 150pt">开发板</div> |图片|描述|
|:----:|:----:|:----|
| [ESP32-C3-LCDkit](https://docs.espressif.com/projects/esp-dev-kits/zh_CN/latest/esp32c3/esp32-c3-lcdkit/index.html)| [<img src="docs/_static/esp32-c3-lcdkit/esp32-c3-lcdkit-isometric-raw.png" alt ="ESP32-S3-LCD-EV-BOARD" align="center" width=200/>](https://docs.espressif.com/projects/esp-dev-kits/zh_CN/latest/esp32c3/esp32-c3-lcdkit/index.html) | ESP32-C3-LCDkit 是用于评估和验证 ESP32-C3 和 SPI 接口显示屏的开发板。ESP32-C3-LCDkit 主板集成了 ESP32-C3-MINI-1 模块，通过旋转编码器开关实现屏幕交互，还具有音频播放和红外无线控制功能。|

**ESP32-S3 系列开发板**

|<div style="width: 150pt">开发板</div> |图片|描述|
|:----:|:----:|:----|
| [ESP32-S3-USB-OTG](https://docs.espressif.com/projects/esp-dev-kits/zh_CN/latest/esp32s3/esp32-s3-usb-otg/index.html)| [<img src="docs/_static/esp32-s3-usb-otg/ESP32-S3-USB-OTG.png" alt ="ESP32-S3-USB-OTG" align="center" />](https://docs.espressif.com/projects/esp-dev-kits/zh_CN/latest/esp32s3/esp32-s3-usb-otg/index.html) |ESP32-S3-USB-OTG 是一款着重 USB 外设应用的开发板，搭载 ESP32-S3-MINI-1-N8 模组。结合芯片的 Wi-Fi 功能，此开发板可利用 USB 实现摄像头 Wi-Fi 图传、4G 热点上网、无线 U 盘等应用。|
| [ESP32-S3-LCD-EV-BOARD](https://docs.espressif.com/projects/esp-dev-kits/zh_CN/latest/esp32s3/esp32-s3-lcd-ev-board/index.html)| [<img src="docs/_static/esp32-s3-lcd-ev-board/ESP32-S3-LCD-EV-Board_480x480.png" alt ="ESP32-S3-LCD-EV-BOARD" align="center" width=140/>](https://docs.espressif.com/projects/esp-dev-kits/zh_CN/latest/esp32s3/esp32-s3-lcd-ev-board/index.html) | ESP32-S3-LCD-EV-BOARD 是用于评估和验证 ESP32-S3 屏幕交互应用的开发板。ESP32-S3-LCD-EV-BOARD 主板集成了 ESP32-S3-WROOM-1 模块，具有触摸屏交互和语音交互功能。|
| [ESP-VoCat](https://docs.espressif.com/projects/esp-dev-kits/zh_CN/latest/esp32s3/esp-vocat/index.html)| [<img src="docs/_static/esp-vocat/esp-vocat-black-front_v1.0.png" alt ="ESP-VoCat" align="center" width=140/>](https://docs.espressif.com/projects/esp-dev-kits/zh_CN/latest/esp32s3/esp-vocat/index.html) | ESP-VoCat（喵伴）是一款智能 AI 开发套件，适用于需要大模型能力的语音交互类产品，例如玩具、智能音箱和智能中控系统。设备搭载 ESP32-S3-WROOM-1 模组、1.85 英寸 QSPI 圆形触控屏、双麦克风阵列，并支持离线语音唤醒与声源定位算法。结合火山引擎扣子、Amazon Nova、OpenAI、小智 AI、Gemini 等提供的大模型能力，ESP-VoCat 可实现全双工语音交互、多模态识别以及智能体控制，为开发者打造完整的端侧 AI 应用体验提供坚实基础。|
| [ESP-DualKey](https://docs.espressif.com/projects/esp-dev-kits/zh_CN/latest/esp32s3/esp-dualkey/index.html)| [<img src="docs/_static/esp-dualkey/esp-dualkey-front.jpg" alt ="ESP-VoCat" align="center" width=140/>](https://docs.espressif.com/projects/esp-dev-kits/zh_CN/latest/esp32s3/esp-dualkey/index.html) | ESP-DualKey 是乐鑫与 M5-Stack 联合基于 ESP32-S3 芯片开发的智能双键控制器开发板，集成了智能家居控制、蓝牙键盘、USB 键盘等多种功能，可通过物理开关在不同工作模式间切换。该开发板配备双按键、RGB 灯效、电池管理、电源监控等功能，为开发者提供完整的智能按键解决方案。|

**ESP32-S2 系列开发板**

|<div style="width: 150pt">开发板</div>|图片|描述|
|:----:|:----:|:----|
| [ESP32-S2-Kaluga-1](https://docs.espressif.com/projects/esp-dev-kits/zh_CN/latest/esp32s2/esp32-s2-kaluga-1/index.html) |[<img src="docs/_static/esp32-s2-kaluga-1/ESP32-S2-Kaluga-1.png" alt ="ESP32-S2-Kaluga-1" align="center" />](https://docs.espressif.com/projects/esp-dev-kits/zh_CN/latest/esp32s2/esp32-s2-kaluga-1/index.html) |基于 ESP32-S2 的新型多媒体开发板 ESP32-S2-Kaluga-1 包含 LCD 屏显示、Touch 面板控制、Camera 图像采集、Audio 音频播放等多样的功能。可灵活拆装，满足各种定制需求。 |

**ESP32 系列开发板**

|<div style="width: 150pt">开发板</div>|图片|描述|
|:----:|:----:|:----|
| [ESP32-LCDKit](https://docs.espressif.com/projects/esp-dev-kits/zh_CN/latest/esp32/esp32-lcdkit/index.html)  | [<img src="docs/_static/esp32-lcdkit/esp32-lcdkit-board.png" alt ="ESP32-LCDKit.png" align="center" />](https://docs.espressif.com/projects/esp-dev-kits/zh_CN/latest/esp32/esp32-lcdkit/index.html) | ESP32-LCDKit 是一款以乐鑫 ESP32-DevKitC（需另采购）为核心的 HMI（人机交互）开发板，可外接屏幕，并且集成了 SD-Card、DAC-Audio 等外设，主要用于 HMI 相关开发与评估。开发板预留屏幕接口类型：SPI 串行接口、8 位并行接口、16 位并行接口。|

**其他开发板**

|<div style="width: 150pt">开发板</div>|图片|描述|
|:----:|:----:|:---- |
| [ESP-Prog](https://docs.espressif.com/projects/esp-dev-kits/zh_CN/latest/other/esp-prog/index.html) | [<img src="docs/_static/esp-prog/ESP-Prog.png" alt ="ESP-Prog" align="center" />](https://docs.espressif.com/projects/esp-dev-kits/zh_CN/latest/other/esp-prog/index.html) | ESP-Prog 是一款乐鑫推出的开发调试工具，具有自动下载固件、串口通信、JTAG 在线调试等功能。自动下载固件和串口通信功能适用于 ESP8266 和 ESP32 平台，JTAG 在线调试功能适用于 ESP32 平台。ESP-Prog 采用 FT2232HL 作为 USB Bridge Controller 芯片。 |


**寿命终止开发板**

|<div style="width: 150pt">开发板</div>|图片|描述|
|:----:|:----:|:---- |
| [ESP32-S2-HMI-DevKit-1](https://docs.espressif.com/projects/esp-dev-kits/zh_CN/latest/esp32s2/esp32-s2-hmi-devkit-1/index.html) | [<img src="docs/_static/esp32-s2-hmi-devkit-1/ESP32-S2-HMI-DevKit-1.png" alt ="ESP32-S2-HMI-DevKit-1" align="center" />](https://docs.espressif.com/projects/esp-dev-kits/zh_CN/latest/esp32s2/esp32-s2-hmi-devkit-1/index.html) | ESP32-S2-HMI-DevKit-1 面向 GUI 应用场景设计，可实现智能家居交互面板，带显示屏的音箱、闹钟等人机交互界面的智能控制。ESP32-S2-HMI-DevKit-1 搭载 ESP32-S2-WROVER 模组，支持 4.3 寸 TFT-LCD 触摸显示屏，配备一块 1950 mAh 的单芯锂离子电池，并提供了多个扩展接口，例如程序下载/UART、SPI、TWAI（兼容 CAN 2.0）、I2C 和 SD 卡。|
| [ESP32-Sense-Kit](https://docs.espressif.com/projects/esp-dev-kits/zh_CN/latest/esp32/esp32-sense-kit/index.html) | [<img src="docs/_static/esp32-sense-kit/ESP32-Sense-Kit.png" alt ="ESP32-Sense-Kit" align="center" />](https://docs.espressif.com/projects/esp-dev-kits/zh_CN/latest/esp32/esp32-sense-kit/index.html) | ESP32-Sense 开发套件用于评估和开发 ESP32 触摸传感器功能。评估套件包含一个主板和若干子板。主板包含显示单元，主控单元，调试单元；子板的触摸电极的形状和排列方式多样，包括线性滑条、矩阵按键、弹簧按键、轮式滑条等，可以满足不同的使用场景。 |
| [ESP32-MeshKit-Sense](https://docs.espressif.com/projects/esp-dev-kits/zh_CN/latest/esp32/esp32-meshkit-sensor/index.html) | [<img src="docs/_static/esp32-meshkit-sensor/esp32-meshkit-sensor.png" alt ="ESP32-MeshKit-Sense" align="center" />](https://docs.espressif.com/projects/esp-dev-kits/zh_CN/latest/esp32/esp32-meshkit-sensor/index.html) | ESP32-MeshKit-Sense 是一款以乐鑫 ESP32 模组为核心的开发板，集成了温湿度传感器、环境亮度传感器等外设，并且可外接屏幕，主要用于检测模组在正常工作或睡眠状态下，连接各个外设时的电流情况。  |
| [ESP32-S2-Touch-DevKit-1](https://docs.espressif.com/projects/esp-dev-kits/zh_CN/latest/esp32s2/esp32-s2-touch-devkit-1/index.html) |[<img src="docs/_static/esp32-s2-touch-devkit-1/ESP32-S2-Touch-DevKit-1.png" alt ="ESP32-S2-Touch-DevKit-1" align="center" />](https://docs.espressif.com/projects/esp-dev-kits/zh_CN/latest/esp32s2/esp32-s2-touch-devkit-1/index.html) |ESP32-S2-Touch-Devkit-1 开发板由主板和⼦板两部分组成，可用于帮助评估和开发 ESP32-S2 上的电容式触摸传感器应用。ESP32-S2-Touch-Devkit-1 的主板集成了 ESP32-S2-MINI-1 控制器模块及其他设备，例如蜂鸣器、数码管、RGB 灯等。|


## 相关资源

* 文档
    - 您可以在 [文档](https://docs.espressif.com/projects/esp-dev-kits/zh_CN/latest/index.html) 找到 esp-dev-kits 的最新文档。此文档由本仓库的 [docs 目录](docs) 编译而成。

* 开发环境
    - 想要了解更多快速入门乐鑫开发板的信息，请参考 [ESP-IDF 编程指南](https://docs.espressif.com/projects/esp-idf/zh_CN/latest/esp32/get-started/index.html)。

* ESP-IoT-Solution
    - [ESP-IoT-Solution](https://github.com/espressif/esp-iot-solution/tree/release/v1.1) 基于 ESP-IDF 开发，包含多种应用解决方案。

* 相关网站
    - 欢迎访问 [esp32.com 论坛](https://esp32.com/)，发表您的疑问或在社区内获取更多资源。
    - 欢迎访问 [乐鑫官网](https://espressif.com)，了解更多乐鑫相关信息。

* 技术支持与反馈
    - 如果您发现了任何技术上的 bug 或有任何功能上的建议，请在 Github 中的 [Issues](https://github.com/espressif/esp-dev-kits/issues) 页面提交您的反馈。提交新 issue 前请先检查是否有已提交的重复 issue。

* 购买方式
    - 了解更多购买信息，请访问公司官方公众号 **乐鑫信息科技**。
    - 您可以借助 [ESP 产品选型工具](https://products.espressif.com/#/product-selector?names=) 选择合适的开发板。
    - 如果您有任何与销售相关的问题需要咨询，请在 [商务问题](https://www.espressif.com/zh-hans/contact-us/sales-questions) 页面留言。


## 开源许可说明

本仓库采用多种开源许可协议，具体适用于不同类型的内容：

- **代码部分**：所有代码文件（除非另有说明）均采用 [Apache License 2.0](./LICENSE-APACHE) 许可协议，允许用于商业用途、修改和再发布，同时需保留原始版权声明并提供修改说明。
- **文档部分**：所有文档内容（包括文本、图表和图片）均采用 [知识共享署名-相同方式共享 4.0 国际许可协议 (CC BY-SA 4.0)](./LICENSE-CC-BY-SA) 授权。

根据 CC BY-SA 4.0 协议，您可以自由复制、修改和共享文档内容，但需遵守以下条件：

- 署名原始来源（例如链接至本仓库或具体页面）
- 提供该许可协议的链接
- 标明是否对内容进行了修改
- 以相同协议方式分发衍生内容
