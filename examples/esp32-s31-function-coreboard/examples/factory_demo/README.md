# ESP32-S31-Function-CoreBoard-1 Factory Demo

[中文](./README_CN.md)

## Quick Start

Attach a 4 Ω / 3 W speaker. Connect the USB Type-C to UART port to your computer.

Run these commands in an [ESP-IDF](https://docs.espressif.com/projects/esp-idf/en/latest/esp32s31/get-started/index.html) `release/v6.1` terminal. Replace `PORT` with your serial port.

```sh
git clone --recursive https://github.com/espressif/esp-dev-kits.git
cd esp-dev-kits/examples/esp32-s31-function-coreboard/examples/factory_demo
idf.py set-target esp32s31
idf.py build
idf.py -p PORT flash monitor
```

## Feature Checks

| Action | Expected behavior |
|---|---|
| Power on with Type-A and RJ45 disconnected | The LED cycles through the rainbow. |
| Speak into the onboard microphone | The speaker plays your voice in real time. |
| Plug a USB device into Type-A, then unplug it | The LED turns green after enumeration. The serial log reports connection and removal. |
| Connect the RJ45 port to a switch | The LED blinks yellow on link-up. The serial log shows link speed and duplex mode. |

Ethernet takes priority over USB on the LED. Unplug the Ethernet cable to check the green USB indicator. The demo checks the link without requesting an IP address.
