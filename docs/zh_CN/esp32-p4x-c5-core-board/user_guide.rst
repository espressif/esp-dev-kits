=======================
ESP32-P4X-C5-Core-Board
=======================

:link_to_translation:`en: [English]`

.. note::

    要识别所使用的芯片版本，请查看 `ESP32-P4 系列芯片勘误表`_ > `芯片版本标识`_。

本指南将帮助您快速上手 ESP32-P4X-C5-Core-Board，并提供该款开发板的详细信息。

本指南包括如下内容：

- `开发板概述`_：简要介绍了开发板的软件和硬件。
- `开始开发应用`_：介绍了应用程序开发过程中的软硬件设置。
- `硬件参考`_：详细介绍了开发板的硬件。
- `硬件版本`_：列出了硬件历史版本和已知问题，并链接至历史版本开发板的入门指南（如有）。
- `相关文档`_：列出了相关文档的链接。
- `免责声明和版权公告`_：链接到免责声明和版权公告。

开发板概述
==========

ESP32-P4X-C5-Core-Board 是一款基于 ESP32-P4 芯片的多媒体开发板。ESP32-P4 搭载双核 RISC-V 处理器，支持最大 32 MB PSRAM。此外，ESP32-P4 支持 USB 2.0 标准，MIPI CSI/DSI，H264 Encoder 等多种外设，可满足客户对低成本、高性能、低功耗的多媒体产品的开发需求。

此开发板搭载 ESP32-C5-MINI-1 模组，支持 2.4 GHz & 5 GHz 双频 Wi-Fi 6 及 Bluetooth 5 (LE)，用于 Wi-Fi 和蓝牙通信。大部分 I/O 管脚均已引出至排针（J1 和 J6），便于外接开发；同时板载 MIPI CSI 和 MIPI DSI 连接器，支持外接摄像头和显示屏。

.. figure:: ../../_static/esp32-p4x-c5-core-board/esp32-p4x-c5-core-board-isometric.png
    :align: center
    :alt: ESP32-P4X-C5-Core-Board（板载 ESP32-C5-MINI-1 模组）

    ESP32-P4X-C5-Core-Board（板载 ESP32-C5-MINI-1 模组）


特性列表
--------

该开发板具有以下特性：

- **主控芯片**：ESP32-P4，双核 RISC-V 处理器，板载 16 MB SPI flash、32 MB PSRAM
- **内置模组**：ESP32-C5-MINI-1，支持 2.4 GHz & 5 GHz 双频 Wi-Fi 6、Bluetooth 5 (LE) 及 IEEE 802.15.4
- **显示**：MIPI DSI 接口，用于外接显示屏
- **摄像头**：MIPI CSI 接口，用于外接摄像头
- **USB**：USB Type-C 转 UART 接口、USB Type-C 高速接口 (USB 2.0 OTG)
- **LED**：可寻址 RGB LED（由 GPIO44 驱动）
- **扩展**：J1 和 J6 排针引出可用 GPIO 管脚
- **按键**：BOOT 键和 Reset 键

功能框图
--------

ESP32-P4X-C5-Core-Board 的主要组件和连接方式如下图所示。

.. figure:: ../../_static/esp32-p4x-c5-core-board/esp32-p4x-c5-core-board-block-diagram.png
    :align: center
    :width: 100%
    :alt: ESP32-P4X-C5-Core-Board 功能框图
    :figclass: align-center

    ESP32-P4X-C5-Core-Board 功能框图

组件介绍
--------

.. _esp32-p4x-c5-core-board-front:

.. figure:: ../../_static/esp32-p4x-c5-core-board/esp32-p4x-c5-core-board-front.png
    :align: center
    :width: 100%
    :alt: ESP32-P4X-C5-Core-Board - 正面
    :figclass: align-center

    ESP32-P4X-C5-Core-Board - 正面

.. _esp32-p4x-c5-core-board-back:

.. figure:: ../../_static/esp32-p4x-c5-core-board/esp32-p4x-c5-core-board-back.png
    :align: center
    :width: 90%
    :alt: ESP32-P4X-C5-Core-Board - 背面
    :figclass: align-center

    ESP32-P4X-C5-Core-Board - 背面

下文从 J1 开始按顺时针方向依次介绍开发板正面和背面的主要组件。

.. list-table::
   :widths: 10 20 70
   :header-rows: 1

   * - 组件编号
     - 主要组件
     - 介绍
   * - 1
     - J1
     - 可用 GPIO 管脚已引出至排针 J1，便于外接。详细信息请见 :ref:`header-block_p4x_c5_core`。
   * - 2
     - ESP32-C5-MINI-1 Module（ESP32-C5-MINI-1 模组）
     - ESP32-C5-MINI-1 模组用于该开发板的 Wi-Fi 和蓝牙通信。
   * - 3
     - Reset Button（Reset 键）
     - 复位按键。
   * - 4
     - RGB LED
     - 可寻址 RGB 发光二极管，由 GPIO44 驱动。
   * - 5
     - BOOT Button（BOOT 键）
     - 启动模式控制按键，保持按住 **BOOT 键** 的同时按一下 **Reset 键**，ESP32-P4 将重新启动并进入“固件下载”模式，这时可以通过 USB Type-C 转 UART 接口下载固件到板载 SPI flash 中。
   * - 6
     - USB Type-C to UART Port（USB Type-C 转 UART 接口）
     - 用于向开发板供电、向芯片烧录应用程序，以及通过板载 USB 转 UART 桥接器与 ESP32-P4 芯片通信。
   * - 7
     - Buck Converter（降压转换器）
     - 用于 3.3 V 电源的降压型 DC-DC 转换器。
   * - 8
     - USB Type-C High-Speed Port（USB Type-C 高速接口）
     - 与 ESP32-P4 芯片的 USB 2.0 High-Speed OTG 接口连接，支持 USB 2.0 标准，可用于高速 USB 通信以及为开发板供电。
   * - 9
     - J6
     - 可用 GPIO 管脚已引出至排针 J6，便于外接。详细信息请见 :ref:`header-block_p4x_c5_core`。
   * - 10
     - Buck Converter（降压转换器）
     - 用于 ESP32-P4 VDD_HP 电源的降压型 DC-DC 转换器。
   * - 11
     - MIPI CSI Connector（MIPI CSI 连接器）
     - 抽屉式下接 FPC 连接器 AFA07-S15FCA-00，用以连接外接摄像头模组，实现图像传输。详情请见相关文档中的 `AFA07-S15FCA-00 规格书`_。适配的 FPC 规格：间距 1.0 mm，管脚宽度 0.7 mm，厚度 0.3 mm，管脚数量 15。
   * - 12
     - ESP32-P4
     - ESP32-P4 是一款高性能 MCU，支持大容量片上内存，具有强大的图像和语音处理能力。
   * - 13
     - 40 MHz XTAL
     - 40 MHz 晶振，用于提供系统时钟。
   * - 14
     - SPI flash [1]_
     - 通过 SPI 接口与 ESP32-P4 芯片连接，大小为 16 MB。
   * - 15
     - MIPI DSI Connector（MIPI DSI 连接器）
     - 抽屉式下接 FPC 连接器 AFA07-S15FCA-00，位于开发板背面，丝印标识为 **DISPLAY** (J7)，用以连接外接显示屏。详情请见相关文档中的 `AFA07-S15FCA-00 规格书`_。适配的 FPC 规格：间距 1.0 mm，管脚宽度 0.7 mm，厚度 0.3 mm，管脚数量 15。

.. [1] 默认情况下，与芯片连接的板载 SPI flash 支持的最大时钟频率为 80 MHz，且不支持自动暂停功能。如需使用 120 MHz 的 flash 时钟频率或需要 flash 自动暂停功能，请 `联系我们 <https://www.espressif.com/zh-hans/contact-us/sales-questions>`_。

.. note::

    关于 LDO_VO3 / LDO_VO4 的使用说明：

    在 ESP32-P4X-C5-Core-Board 上，LDO_VO3 用于为 ESP32-P4 部分 VDD 电源域供电。如果将 R107 电阻移动到 R106，LDO_VO4 也会用于为 ESP32-P4 部分 VDD 电源域供电。必须在软件中配置正确的输出电压及使能状态。

    在 Light-sleep 或 Deep-sleep 模式下，若 LDO_VO3 或修改电阻后的 LDO_VO4 保持使能，系统功耗将相对偏高；即使关闭，由于板级供电结构的影响，整体功耗仍可能高于芯片规格书中的典型低功耗指标。

    如应用对功耗有严格要求，建议在自定义硬件设计中优化电源架构。

开始开发应用
============

本节介绍硬件和软件的设置方法，以及烧录固件至开发板以开发应用程序的说明。


必备硬件
--------

- ESP32-P4X-C5-Core-Board
- USB 数据线
- 电脑（Windows、Linux 或 macOS）

.. note::

    请确保使用支持数据传输的 USB 数据线。部分数据线仅可用于充电，无法用于数据传输和编程。


电源选项
--------

开发板有以下 2 种供电方式，您可以任选其一。

- 通过 **USB Type-C 转 UART 接口** 供电
- 通过 **USB Type-C 高速接口** 供电

如果用于调试的 USB 数据线无法提供足够电流，可通过任一 USB Type-C 接口将开发板连接至电源适配器供电。

硬件设置
--------

使用 USB 数据线将 ESP32-P4X-C5-Core-Board 连接到电脑，可通过任一 USB Type-C 接口为开发板供电。建议使用 **USB Type-C 转 UART 接口** 烧录固件和调试。

软件设置
--------

硬件设置完成后，请前往 `ESP-IDF 快速入门 <https://docs.espressif.com/projects/esp-idf/zh_CN/latest/esp32p4/get-started/index.html>`_，查看如何快速设置开发环境，将应用程序烧录至您的开发板。


内含组件和包装
--------------

.. include:: ordering-info.inc

如需了解更多可选型号，请访问 `乐鑫产品选型工具 <https://products.espressif.com/zh/product-selector>`__，选择 **开发板** 标签页。如果在本表或乐鑫产品选型工具中未找到所需型号，或有特殊定制需求，请联系 `乐鑫商务 <https://www.espressif.com/zh-hans/contact-us/sales-questions>`__。

零售订单
^^^^^^^^

如购买样品，每个开发板将以防静电袋或零售商选择的其他方式包装。

零售订单请前往 https://www.espressif.com/zh-hans/company/contact/buy-a-sample。

批量订单
^^^^^^^^

如批量购买，开发板将以大纸板箱包装。

批量订单请前往 https://www.espressif.com/zh-hans/contact-us/sales-questions。


硬件参考
========

.. _header-block_p4x_c5_core:

排针
----

下表列出了开发板排针 J1 和 J6 的 **名称** 和 **功能**。排针 J1 和 J6 如图 :ref:`esp32-p4x-c5-core-board-front` 所示，管脚丝印如图 :ref:`esp32-p4x-c5-core-board-back` 所示，排针的序号与 `ESP32-P4X-C5-Core-Board 原理图`_ 一致。

J1
^^^
====  =======  ==========  =================================================
序号   名称     类型 [2]_    功能
====  =======  ==========  =================================================
1     5V       P           5 V 电源
2     3V3      P           3.3 V 电源
3     NC(51)   I/O/T       GPIO51 [3]_
4     NC(52)   I/O/T       GPIO52 [4]_
5     NC(53)   I/O/T       GPIO53 [5]_
6     NC(54)   I/O/T       GPIO54 [6]_
7     0        I/O/T       GPIO0
8     1        I/O/T       GPIO1
9     NC(2)    I/O/T       GPIO2 [7]_
10    3        I/O/T       GPIO3
11    4        I/O/T       GPIO4
12    5        I/O/T       GPIO5
13    GND      P           接地
14    GND      P           接地
15    6        I/O/T       GPIO6
16    7        I/O/T       GPIO7
17    8        I/O/T       GPIO8
18    9        I/O/T       GPIO9
19    10       I/O/T       GPIO10
20    11       I/O/T       GPIO11
21    12       I/O/T       GPIO12
22    13       I/O/T       GPIO13
23    GND      P           接地
24    GND      P           接地
25    14       I/O/T       GPIO14
26    15       I/O/T       GPIO15
27    16       I/O/T       GPIO16
28    17       I/O/T       GPIO17
29    18       I/O/T       GPIO18
30    19       I/O/T       GPIO19
31    20       I/O/T       GPIO20
32    21       I/O/T       GPIO21
33    22       I/O/T       GPIO22
34    23       I/O/T       GPIO23
====  =======  ==========  =================================================

J6
^^^
====  =======  ==========  =================================================
序号   名称     类型 [2]_    功能
====  =======  ==========  =================================================
1     5V       P           5 V 电源
2     3V3      P           3.3 V 电源
3     NC(50)   I/O/T       GPIO50 [8]_
4     3V3      P           3.3 V 电源
5     NC(48)   I/O/T       GPIO48 [9]_
6     NC(49)   I/O/T       GPIO49 [10]_
7     NC(46)   I/O/T       GPIO46 [11]_
8     NC(47)   I/O/T       GPIO47 [12]_
9     NC(44)   I/O/T       GPIO44 [13]_
10    NC(45)   I/O/T       GPIO45 [14]_
11    42       I/O/T       GPIO42
12    43       I/O/T       GPIO43
13    GND      P           接地
14    GND      P           接地
15    40       I/O/T       GPIO40
16    41       I/O/T       GPIO41
17    38       I/O/T       GPIO38
18    39       I/O/T       GPIO39
19    36       I/O/T       GPIO36
20    37       I/O/T       GPIO37
21    34       I/O/T       GPIO34
22    35       I/O/T       GPIO35
23    GND      P           接地
24    GND      P           接地
25    32       I/O/T       GPIO32
26    33       I/O/T       GPIO33
27    30       I/O/T       GPIO30
28    31       I/O/T       GPIO31
29    28       I/O/T       GPIO28
30    29       I/O/T       GPIO29
31    26       I/O/T       GPIO26
32    27       I/O/T       GPIO27
33    24       I/O/T       GPIO24
34    25       I/O/T       GPIO25
====  =======  ==========  =================================================

.. [2] P：电源；I：输入；O：输出；T：可设置为高阻。
.. [3] 为启用连接器上的 GPIO51，可将 R27 移动到 R85 以禁用 SD2_CMD 功能。
.. [4] 为启用连接器上的 GPIO52，可将 R25 移动到 R82 以禁用 SD2_CLK 功能。
.. [5] 为启用连接器上的 GPIO53，可将 R23 移动到 R81 以禁用 SD2_D0 功能。
.. [6] 为启用连接器上的 GPIO54，可将 R21 移动到 R79 以禁用 SD2_D1 功能。
.. [7] 为启用连接器上的 GPIO2，可将 R254 移动到 R253 以禁用 P4_WAKEUP_C5 功能。
.. [8] 为启用连接器上的 GPIO50，可将 R30 移动到 R88 以禁用 SD2_D3 功能。
.. [9] 为启用连接器上的 GPIO48，可将 R33 移动到 R90 以禁用 C5_EN 功能。
.. [10] 为启用连接器上的 GPIO49，可将 R32 移动到 R89 以禁用 SD2_D2 功能。
.. [11] 为启用连接器上的 GPIO46，可将 R35 移动到 R93 以禁用 C5_U0RXD 功能。
.. [12] 为启用连接器上的 GPIO47，可将 R34 移动到 R91 以禁用 C5_U0TXD 功能。
.. [13] 为启用连接器上的 GPIO44，可将 R37 移动到 R95 以禁用 RGB_CTRL 功能。
.. [14] 为启用连接器上的 GPIO45，可将 R36 移动到 R94 以禁用 C5_BOOT 功能。

硬件版本
========

无历史版本。


相关文档
========

.. only:: latex

   请前往 `esp-dev-kits 文档 HTML 网页版本 <https://docs.espressif.com/projects/esp-dev-kits/zh_CN/latest/{IDF_TARGET_PATH_NAME}/index.html>`_ 下载以下文档。

* `ESP32-P4 系列芯片技术规格书`_ (PDF)
* `ESP32-C5-MINI-1 & ESP32-C5-MINI-1U 技术规格书`_ (PDF)
* `ESP32-P4X-C5-Core-Board 原理图`_ (PDF)
* `ESP32-P4X-C5-Core-Board PCB 布局图`_ (PDF)
* `ESP32-P4X-C5-Core-Board 尺寸图`_ (PDF)
* `ESP32-P4X-C5-Core-Board 尺寸图源文件`_ (DXF) - 可使用 `Autodesk Viewer <https://viewer.autodesk.com/>`_ 查看
* `ESP32-P4 系列芯片勘误表`_
* `AFA07-S15FCA-00 规格书`_

.. _ESP32-P4 系列芯片技术规格书: https://documentation.espressif.com/esp32-p4_datasheet_cn.pdf
.. _ESP32-C5-MINI-1 & ESP32-C5-MINI-1U 技术规格书: https://documentation.espressif.com/esp32-c5-mini-1_mini-1u_datasheet_cn.pdf
.. _ESP32-P4 系列芯片勘误表: https://docs.espressif.com/projects/esp-chip-errata/zh_CN/latest/esp32p4/index.html
.. _AFA07-S15FCA-00 规格书: https://item.szlcsc.com/253980.html
.. _芯片版本标识: https://docs.espressif.com/projects/esp-chip-errata/zh_CN/latest/esp32p4/01-chip-identification/index.html
.. _ESP32-P4X-C5-Core-Board 原理图: https://dl.espressif.com/schematics/SCH_ESP32-P4X_C5_CORE_BOARD_V2.0_20261230.pdf
.. _ESP32-P4X-C5-Core-Board PCB 布局图: https://dl.espressif.com/schematics/ESP32-P4X-C5-Core-Board_V2.0_pcb-layout.pdf
.. _ESP32-P4X-C5-Core-Board 尺寸图: https://dl.espressif.com/schematics/ESP32-P4X-C5-Core-Board_V2.0_dimensions.pdf
.. _ESP32-P4X-C5-Core-Board 尺寸图源文件: https://dl.espressif.com/schematics/ESP32-P4X-C5-Core-Board_V2.0_dimensions.dxf

有关本开发板的更多设计文档，请联系我们的商务部门 `sales@espressif.com <sales@espressif.com>`_。

免责声明和版权公告
==================

请参阅 :doc:`免责声明和版权公告 <../disclaimer-and-copyright>`。
