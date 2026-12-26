# PawFrame Lite

**[Try the live demo](https://sakurajima-mai-1.github.io/PawFrame-Lite/)** · [中文](README.md) · [Wiring and build](docs/hardware.md) · [Simulator source](simulator/index.html)

A tiny five-button photo album built as a birthday present for a dog. Flip through pictures, double-tap the center button to read the story on the back, or start a slideshow. The ESP32 hosts its own photo manager and runs from USB power.

![Illustrated demo in the offline simulator](docs/simulator.png)

## Try it without hardware

Open the [live simulator](https://sakurajima-mai-1.github.io/PawFrame-Lite/). Use the arrow keys or the buttons below the display to navigate. Tap a picture to read its story. For offline use, download and extract the repository and open `simulator/index.html` in a browser.

The interface is in Chinese. Photos are processed in your browser and do not sync with the device. An exported HTML album includes personal pictures and text. Keep exports outside the repository.

## Build and use

Follow the [wiring table](docs/hardware.md). Open [PawFrame.ino](firmware/PawFrame/PawFrame.ino) in Arduino IDE with the three adjacent headers. The reference hardware is an ESP32-S3-Zero, a 128×128 ST7735 and five momentary buttons.

| Button | Tap | Hold |
| --- | --- | --- |
| K1 / K2 | Previous / next | Repeat |
| K3 | Play or pause, double-tap for the story | Change slideshow interval |
| K4 | Cycle brightness | Sleep, tap any button to wake |
| K5 | Toggle a temporary favorite | Start the access point |

Hold K5, join **PawFrame** using the displayed password and stay connected even without internet. Open [the local manager](http://192.168.4.1) and expand **导入新照片** to import. Choose **编辑时间和故事** to edit a card. Keep the hotspot open until saving finishes, then tap K5. Dates sort oldest first with undated cards last.

The password persists across restarts. Hold K3 for three seconds on the Wi-Fi screen to rotate it. The hotspot closes after ten minutes of web inactivity. Anyone on the hotspot can manage pictures over local HTTP.

## Scope

The firmware includes two illustrated cards and up to 30 user uploads, subject to free flash space. The browser converts photos to small RGB565 copies and renders story text. Keep the originals. The bundled samples and screenshot can be rebuilt with Node.js and Playwright Chromium using `node tools/demo.cjs` from the project root.

This PT1.3 example adapts a working personal prototype. The generic assets, font and display initialization have not been verified together on a physical board.

## License

PawFrame Lite is distributed under the [MIT License](LICENSE).
