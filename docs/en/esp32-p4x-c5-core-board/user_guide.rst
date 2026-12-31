=======================
ESP32-P4X-C5-Core-Board
=======================

:link_to_translation:`zh_CN:[中文]`

.. note::

    To identify the embedded chip revision, refer to `ESP32-P4 Series SoC Errata`_ > `Chip Revision Identification`_.

This user guide will help you get started with ESP32-P4X-C5-Core-Board and will also provide more in-depth information.

The document consists of the following major sections:

- `Board Overview`_: A brief introduction to the board's software and hardware.
- `Start Application Development`_: Hardware and software setup for application development.
- `Hardware Reference`_: Detailed information about the board's hardware.
- `Hardware Revision Details`_: Hardware revision history and known issues, with links to user guides for previous board versions (if any).
- `Related Documents`_: Links to related documentation.
- `Disclaimer and Copyright Notice`_: Link to the disclaimer and copyright notice.

Board Overview
==============

ESP32-P4X-C5-Core-Board is a multimedia development board based on the ESP32-P4 chip. ESP32-P4 features a dual-core RISC-V processor and supports up to 32 MB PSRAM. In addition, ESP32-P4 supports USB 2.0 specification, MIPI CSI/DSI, H264 Encoder, and various other peripherals, meeting the development needs of low-cost, high-performance, low-power multimedia products.

The board is equipped with the ESP32-C5-MINI-1 module, which supports 2.4 GHz & 5 GHz dual-band Wi-Fi 6 and Bluetooth 5 (LE) for Wi-Fi and Bluetooth communication. Most of the I/O pins are broken out to the pin headers (J1 and J6) for easy interfacing. The board also has on-board MIPI CSI and MIPI DSI connectors for connecting an external camera and display.

.. figure:: ../../_static/esp32-p4x-c5-core-board/esp32-p4x-c5-core-board-isometric.png
    :align: center
    :alt: ESP32-P4X-C5-Core-Board (with ESP32-C5-MINI-1 module)

    ESP32-P4X-C5-Core-Board (with ESP32-C5-MINI-1 module)


Feature List
------------

The board has the following features:

- **Main SoC**: ESP32-P4, a dual-core RISC-V processor with 16 MB SPI flash and 32 MB PSRAM on board
- **On-board Module**: ESP32-C5-MINI-1, supports 2.4 GHz & 5 GHz dual-band Wi-Fi 6, Bluetooth 5 (LE), and IEEE 802.15.4
- **Display**: MIPI DSI interface, for connecting an external display
- **Camera**: MIPI CSI interface, for connecting an external camera
- **USB**: USB Type-C to UART port and USB Type-C High-Speed port (USB 2.0 OTG)
- **LED**: Addressable RGB LED (driven by GPIO44)
- **Expansion**: J1 and J6 headers with available GPIO pins broken out
- **Buttons**: BOOT button and Reset button

Block Diagram
-------------

The block diagram below shows the components of ESP32-P4X-C5-Core-Board and their interconnections.

.. figure:: ../../_static/esp32-p4x-c5-core-board/esp32-p4x-c5-core-board-block-diagram.png
    :align: center
    :width: 100%
    :alt: ESP32-P4X-C5-Core-Board block diagram
    :figclass: align-center

    ESP32-P4X-C5-Core-Board block diagram

Description of Components
-------------------------

.. _esp32-p4x-c5-core-board-front:

.. figure:: ../../_static/esp32-p4x-c5-core-board/esp32-p4x-c5-core-board-front.png
    :align: center
    :width: 100%
    :alt: ESP32-P4X-C5-Core-Board - front
    :figclass: align-center

    ESP32-P4X-C5-Core-Board - front

.. _esp32-p4x-c5-core-board-back:

.. figure:: ../../_static/esp32-p4x-c5-core-board/esp32-p4x-c5-core-board-back.png
    :align: center
    :width: 90%
    :alt: ESP32-P4X-C5-Core-Board - back
    :figclass: align-center

    ESP32-P4X-C5-Core-Board - back

The key components on the front and back of the board are described below, starting from J1 and proceeding clockwise.

.. list-table::
   :widths: 10 20 70
   :header-rows: 1

   * - No.
     - Key Component
     - Description
   * - 1
     - J1
     - Available GPIO pins are broken out to the header block J1 for easy interfacing. For more details, see :ref:`header-block_p4x_c5_core`.
   * - 2
     - ESP32-C5-MINI-1 Module
     - This module serves as the Wi-Fi and Bluetooth communication module for the board.
   * - 3
     - Reset Button
     - Resets the board.
   * - 4
     - RGB LED
     - Addressable RGB LED, driven by GPIO44.
   * - 5
     - BOOT Button
     - The boot mode control button. Press the **Reset Button** while holding down the **BOOT Button** to reset ESP32-P4 and enter firmware download mode. Firmware can then be downloaded to on-board SPI flash via the USB Type-C to UART Port.
   * - 6
     - USB Type-C to UART Port
     - Used for power supply to the board, flashing applications to the chip, as well as communication with the ESP32-P4 chip via the on-board USB-to-UART bridge.
   * - 7
     - Buck Converter
     - A buck DC-DC converter for the 3.3 V power supply.
   * - 8
     - USB Type-C High-Speed Port
     - Connected to the USB 2.0 High-Speed OTG interface of ESP32-P4, compliant with the USB 2.0 specification. This port can be used for High-Speed USB communication and for powering the board.
   * - 9
     - J6
     - Available GPIO pins are broken out to the header block J6 for easy interfacing. For more details, see :ref:`header-block_p4x_c5_core`.
   * - 10
     - Buck Converter
     - A buck DC-DC converter for the VDD_HP power supply of ESP32-P4.
   * - 11
     - MIPI CSI Connector
     - The drawer-type, bottom-contact FPC connector AFA07-S15FCA-00 is used for connecting external camera modules to enable image transmission. For details, see the `AFA07-S15FCA-00 Specification`_ in Related Documents. FPC specifications: 1.0 mm pitch, 0.7 mm pin width, 0.3 mm thickness, 15 pins.
   * - 12
     - ESP32-P4
     - A high-performance MCU with large internal memory and powerful image and voice processing capabilities.
   * - 13
     - 40 MHz XTAL
     - 40 MHz crystal oscillator that provides the system clock.
   * - 14
     - SPI flash [1]_
     - 16 MB flash connected to the ESP32-P4 chip via the SPI interface.
   * - 15
     - MIPI DSI Connector
     - The drawer-type, bottom-contact FPC connector AFA07-S15FCA-00 is on the back of the board, labeled **DISPLAY** (J7), and is used for connecting an external display. For details, see the `AFA07-S15FCA-00 Specification`_ in Related Documents. FPC specifications: 1.0 mm pitch, 0.7 mm pin width, 0.3 mm thickness, 15 pins.

.. [1] By default, the on-board SPI flash connected to the ESP32-P4 chip operates at a maximum clock frequency of 80 MHz and does not support the auto suspend feature. If you have a requirement for a higher flash clock frequency of 120 MHz or if you need the flash auto suspend feature, please `contact us <https://www.espressif.com/en/contact-us/sales-questions>`_.

.. note::

    Usage notes for LDO_VO3 / LDO_VO4:

    On the ESP32-P4X-C5-Core-Board, LDO_VO3 powers certain ESP32-P4 VDD domains. If R107 is moved to R106, LDO_VO4 also powers certain ESP32-P4 VDD domains. You must configure the correct output voltage and enable state in software.

    In Light-sleep or Deep-sleep mode, if LDO_VO3, or LDO_VO4 after the resistor modification, remains enabled, the system power consumption will be relatively high. Even when turned off, the total power consumption may still exceed the typical low-power specifications listed in the chip datasheet due to the board-level power architecture.

    For applications with strict power consumption requirements, it is recommended to optimize the power architecture in custom hardware designs.

Start Application Development
=============================

This section describes how to set up the hardware and software, and how to flash firmware onto the development board for application development.


Required Hardware
-----------------

- ESP32-P4X-C5-Core-Board
- USB cable
- Computer running Windows, Linux, or macOS

.. note::

    Be sure to use a USB cable that supports data transfer. Some cables are for charging only and cannot be used for data transfer or programming.


Power Supply Options
--------------------

The board can be powered in either of the following two ways:

- Via the **USB Type-C to UART Port**
- Via the **USB Type-C High-Speed Port**

If the USB cable used for debugging cannot provide enough current, you can connect the board to a power adapter via either USB Type-C port.

Hardware Setup
--------------

Connect the ESP32-P4X-C5-Core-Board to your computer using a USB cable. The board can be powered through either of the USB Type-C ports. The **USB Type-C to UART Port** is recommended for flashing firmware and debugging.

Software Setup
--------------

After completing the hardware setup, please follow `ESP-IDF Get Started <https://docs.espressif.com/projects/esp-idf/en/latest/esp32p4/get-started/index.html>`__ to set up your development environment and flash an application onto your board.


Contents and Packaging
----------------------

.. include:: ordering-info.inc

For more information about available variants, visit the `ESP Product Selector <https://products.espressif.com/#/product-selector?names=>`__ and select the **Development Board** tab. If you cannot find the variant you need in the table or Product Selector, or if you have special customization requirements, contact `Espressif Sales <https://www.espressif.com/en/contact-us/sales-questions>`__.

Retail Orders
^^^^^^^^^^^^^

If you order a few samples, each board comes in an individual package in either antistatic bag or any packaging depending on your retailer.

For retail orders, please go to https://www.espressif.com/en/company/contact/buy-a-sample.

Wholesale Orders
^^^^^^^^^^^^^^^^

If you order in bulk, the boards come in large cardboard boxes.

For wholesale orders, please go to https://www.espressif.com/en/contact-us/sales-questions.


Hardware Reference
==================

.. _header-block_p4x_c5_core:

Header Block
------------

The tables below provide the **Name** and **Function** of the pin headers J1 and J6 of the board. The pin headers J1 and J6 are shown in Figure :ref:`esp32-p4x-c5-core-board-front`. The pin names on the silkscreen are shown in Figure :ref:`esp32-p4x-c5-core-board-back`. The numbering is the same as in the `ESP32-P4X-C5-Core-Board Schematics`_.

J1
^^^
====  =======  ==========  =================================================
No.   Name     Type [2]_   Function
====  =======  ==========  =================================================
1     5V       P           5 V power supply
2     3V3      P           3.3 V power supply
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
13    GND      P           Ground
14    GND      P           Ground
15    6        I/O/T       GPIO6
16    7        I/O/T       GPIO7
17    8        I/O/T       GPIO8
18    9        I/O/T       GPIO9
19    10       I/O/T       GPIO10
20    11       I/O/T       GPIO11
21    12       I/O/T       GPIO12
22    13       I/O/T       GPIO13
23    GND      P           Ground
24    GND      P           Ground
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
No.   Name     Type [2]_   Function
====  =======  ==========  =================================================
1     5V       P           5 V power supply
2     3V3      P           3.3 V power supply
3     NC(50)   I/O/T       GPIO50 [8]_
4     3V3      P           3.3 V power supply
5     NC(48)   I/O/T       GPIO48 [9]_
6     NC(49)   I/O/T       GPIO49 [10]_
7     NC(46)   I/O/T       GPIO46 [11]_
8     NC(47)   I/O/T       GPIO47 [12]_
9     NC(44)   I/O/T       GPIO44 [13]_
10    NC(45)   I/O/T       GPIO45 [14]_
11    42       I/O/T       GPIO42
12    43       I/O/T       GPIO43
13    GND      P           Ground
14    GND      P           Ground
15    40       I/O/T       GPIO40
16    41       I/O/T       GPIO41
17    38       I/O/T       GPIO38
18    39       I/O/T       GPIO39
19    36       I/O/T       GPIO36
20    37       I/O/T       GPIO37
21    34       I/O/T       GPIO34
22    35       I/O/T       GPIO35
23    GND      P           Ground
24    GND      P           Ground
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

.. [2] P: Power supply; I: Input; O: Output; T: High impedance.
.. [3] To enable GPIO51 on the connector, move R27 to R85 to disable the SD2_CMD function.
.. [4] To enable GPIO52 on the connector, move R25 to R82 to disable the SD2_CLK function.
.. [5] To enable GPIO53 on the connector, move R23 to R81 to disable the SD2_D0 function.
.. [6] To enable GPIO54 on the connector, move R21 to R79 to disable the SD2_D1 function.
.. [7] To enable GPIO2 on the connector, move R254 to R253 to disable the P4_WAKEUP_C5 function.
.. [8] To enable GPIO50 on the connector, move R30 to R88 to disable the SD2_D3 function.
.. [9] To enable GPIO48 on the connector, move R33 to R90 to disable the C5_EN function.
.. [10] To enable GPIO49 on the connector, move R32 to R89 to disable the SD2_D2 function.
.. [11] To enable GPIO46 on the connector, move R35 to R93 to disable the C5_U0RXD function.
.. [12] To enable GPIO47 on the connector, move R34 to R91 to disable the C5_U0TXD function.
.. [13] To enable GPIO44 on the connector, move R37 to R95 to disable the RGB_CTRL function.
.. [14] To enable GPIO45 on the connector, move R36 to R94 to disable the C5_BOOT function.

Hardware Revision Details
=========================

No previous revisions.


Related Documents
=================

.. only:: latex

   Please download the following documents from `the HTML version of esp-dev-kits Documentation <https://docs.espressif.com/projects/esp-dev-kits/en/latest/{IDF_TARGET_PATH_NAME}/index.html>`_.

* `ESP32-P4 Series Datasheet`_ (PDF)
* `ESP32-C5-MINI-1 & ESP32-C5-MINI-1U Datasheet`_ (PDF)
* `ESP32-P4X-C5-Core-Board Schematics`_ (PDF)
* `ESP32-P4X-C5-Core-Board PCB Layout`_ (PDF)
* `ESP32-P4X-C5-Core-Board Dimensions`_ (PDF)
* `ESP32-P4X-C5-Core-Board Dimensions Source File`_ (DXF) - Can be viewed using `Autodesk Viewer <https://viewer.autodesk.com/>`_
* `ESP32-P4 Series SoC Errata`_
* `AFA07-S15FCA-00 Specification`_

.. _ESP32-P4 Series Datasheet: https://documentation.espressif.com/esp32-p4_datasheet_en.pdf
.. _ESP32-C5-MINI-1 & ESP32-C5-MINI-1U Datasheet: https://documentation.espressif.com/esp32-c5-mini-1_mini-1u_datasheet_en.pdf
.. _ESP32-P4 Series SoC Errata: https://docs.espressif.com/projects/esp-chip-errata/en/latest/esp32p4/index.html
.. _AFA07-S15FCA-00 Specification: https://item.szlcsc.com/253980.html
.. _Chip Revision Identification: https://docs.espressif.com/projects/esp-chip-errata/en/latest/esp32p4/01-chip-identification/index.html
.. _ESP32-P4X-C5-Core-Board Schematics: https://dl.espressif.com/schematics/SCH_ESP32-P4X_C5_CORE_BOARD_V2.0_20261230.pdf
.. _ESP32-P4X-C5-Core-Board PCB Layout: https://dl.espressif.com/schematics/ESP32-P4X-C5-Core-Board_V2.0_pcb-layout.pdf
.. _ESP32-P4X-C5-Core-Board Dimensions: https://dl.espressif.com/schematics/ESP32-P4X-C5-Core-Board_V2.0_dimensions.pdf
.. _ESP32-P4X-C5-Core-Board Dimensions Source File: https://dl.espressif.com/schematics/ESP32-P4X-C5-Core-Board_V2.0_dimensions.dxf

For further design documentation for the board, please contact us at `sales@espressif.com <sales@espressif.com>`_.

Disclaimer and Copyright Notice
===============================

See :doc:`Disclaimer and Copyright Notice <../disclaimer-and-copyright>`.
