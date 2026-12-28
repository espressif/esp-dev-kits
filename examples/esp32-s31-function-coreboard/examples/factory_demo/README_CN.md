# ESP32-S31-Function-CoreBoard-1 Factory Demo

[English](./README.md)

## 快速入门

接好 4 Ω / 3 W 扬声器，通过 USB Type-C 转 UART 接口连接电脑。

在 [ESP-IDF](https://docs.espressif.com/projects/esp-idf/zh_CN/latest/esp32s31/get-started/index.html) `release/v6.1` 终端中执行以下命令，将 `PORT` 换成实际串口号。

```sh
git clone --recursive https://github.com/espressif/esp-dev-kits.git
cd esp-dev-kits/examples/esp32-s31-function-coreboard/examples/factory_demo
idf.py set-target esp32s31
idf.py build
idf.py -p PORT flash monitor
```

## 功能测试

| 操作 | 预期现象 |
|---|---|
| Type-A 接口和网口留空，上电 | LED 彩虹渐变。 |
| 对板载麦克风说话 | 扬声器实时回放声音。 |
| 在 Type-A 接口插拔 USB 设备 | 枚举成功后 LED 常亮绿色，串口报告接入和断开。 |
| 用网线连接交换机 | 建链后 LED 黄色闪烁，串口显示速率和双工模式。 |

以太网指示优先，测试 USB 绿灯时请拔掉网线。示例只检测链路，不申请 IP 地址。
