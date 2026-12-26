# Wiring · 接线与烧录

断电接线。以屏幕背面丝印为准。此版本针对有 SDO 的八针模块，板载复位。其他 ST7735 模块可能采用 RST 或不同像素偏移。

Disconnect power before wiring. This configuration expects an eight-pin panel with onboard reset. Check the labels on your panel. SDO and RST are different signals.

| TFT | ESP32-S3-Zero |
| --- | --- |
| VCC | 3V3 |
| GND | GND |
| SDI / MOSI | GPIO11 |
| CLK | GPIO12 |
| CS | GPIO13 |
| SDO | RX / GPIO44 |
| D/C | GPIO10 |
| BLK | GPIO9 |

K1–K5 分别接 GPIO4–8，按键另一端共地。程序启用内部上拉。BLK 使用 20 kHz PWM。屏幕默认 SPI Mode 3、4 MHz、列偏移 2、行偏移 3。

Wire each button between its GPIO (4 through 8 in order) and GND. Inputs use internal pull-ups. Verify that the module supports direct PWM on its backlight control pin.

## Arduino IDE

- ESP32 Arduino core 4.0.0, ESP32S3 Dev Module
- Flash 4 MB, QIO, default partition scheme, PSRAM enabled
- Hardware CDC, USB CDC on boot enabled, serial monitor 115200
- Sketch file — [PawFrame.ino](../firmware/PawFrame/PawFrame.ino)

在 Arduino IDE 中选对主板与端口，备份旧数据后再上传。不要启用整片擦除。程序仅在检测到默认 spiffs 数据分区完全空白时初始化 LittleFS。非空但无法挂载时会保留数据并提示 Storage offline。

Back up the board first. Leave full-chip erase off. On first use, the firmware initializes LittleFS only if the default spiffs data partition is entirely blank. If the partition has unreadable data, the upload screen reports Storage offline.

## Compile only · 仅编译

Windows PowerShell with Arduino CLI on PATH

```powershell
./tools/build.ps1
```

Arduino CLI on other systems

```sh
arduino-cli compile --fqbn 'esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=cdc,FlashSize=4M,FlashMode=qio,PSRAM=enabled,PartitionScheme=default' firmware/PawFrame
```

## Smoke test · 首次验收

1. Check that the splash and both samples are visible. 检查启动图和两张示例图。
2. Use K1 and K2, then double-tap K3. 测试翻页和背面。
3. Import one JPEG, edit the timestamp and save. 导入照片、修改时间并保存。
4. Exit the hotspot, restart and confirm the card remains. 退出热点，重启检查保存结果。
