# Paper · E-Paper Air Quality Clock

**English** · [简体中文](README.zh-CN.md)

**Bluetooth firmware update** · Use a signed nRF52811 application ZIP or a private ESP32-C3 application BIN. The ESP32 needs a one-time USB migration to two slots. Keep external power connected. [Installation and recovery (Chinese)](docs/firmware.md)

> **PaperLink** · Apple Home is optional and off by default. Save Wi-Fi, connect continuous external power and enable **HomeKit** in the controller. Scan the private QR card with Apple Home to add temperature, humidity and air quality. Keeping Wi-Fi on increases power consumption. Turn HomeKit off to restore deep sleep between requests. When saving Wi-Fi settings for the first time, enter the six digits on the display in the system Bluetooth prompt. No key file is needed in the browser. Weather defaults to Beijing (BJ). The bottom row shows the city code and current conditions in Clock or three daily forecasts in Calendar. [Layout preview](docs/ink/weather-layout.png) [Setup and wiring (Chinese)](esp32/PaperLink.md)

A 2.9-inch clock that keeps the time front and center, with room for a monthly calendar and indoor air readings. Use Bluetooth in your browser to set the time, choose a refresh interval or send a photo.

[Download ZIP](https://github.com/Yvonne-OH/e-paper/archive/refs/heads/main.zip) · [Quick start](#try-it-in-your-browser) · [Sensor wiring](#connect-a-21voc) · [Build](#build-and-test) · [Upstream](https://github.com/tsl0922/EPD-nRF5)

![Clock at 08:36 with temperature and humidity faces and three air readings](docs/ink/clock-3x.png)

**HINK-E029A14-A1　·　296 × 128　·　nRF52811　·　Optional 21VOC**

The date and colon appear in red. The three air readings stay black, and two small faces show how comfortable the temperature and humidity are. The display shows voltage directly. When it runs low, the voltage turns red and the battery icon appears empty.

## One display, two calendars

| Full month | Month with air readings |
| :---: | :---: |
| ![Full monthly calendar](docs/ink/calendar-3x.png) | ![Calendar with sensor readings](docs/ink/calendar-air-3x.png) |
| The date advances at midnight. | The right column updates hourly by default. |

The three previews above use the firmware renderer at 3× magnification. See the original pixels in the [clock](docs/ink/clock.png), [calendar](docs/ink/calendar.png) and [calendar with readings](docs/ink/calendar-air.png). Color and ghosting depend on the physical panel.

## Try it in your browser

| Dark theme · Clock | Light theme · Calendar |
| :---: | :---: |
| ![Clock controls in dark mode](docs/ink/desktop.png) | ![Calendar controls in light mode](docs/ink/calendar-desktop.png) |

[Mobile clock](docs/ink/mobile.png) · [Mobile calendar](docs/ink/calendar-mobile.png) · [Clock without readings](docs/ink/clock-only.png) · [Simulated alert](docs/ink/high-demo.png)

1. Download and extract the ZIP. Open `html/index.html` in desktop Chrome or Edge. The preview works offline without hardware or a build toolchain.
2. Choose **Clock** or **Calendar**. Adjust the time or browse months, then select **Save PNG** to export a 296 × 128 image. Switch themes in the upper right.
3. With compatible firmware, select **Connect** and pair your device. Set **Air quality**, **Sensor refresh** and **Status LED**, then select **Sync Clock** or **Sync Calendar**. Sync uses your computer’s current time. A date selected manually affects only the preview. Sync again after a power loss.

The screenshots use a simulated device. If you see **Firmware update required**, check the firmware version on your board.

## Display a message

Choose **Text** and type one or more lines. Pick a font and weight, set the size (8–128 px) and adjust the width for wrapping. Choose black, red or white for the ink and background. Fonts come from your computer or phone.

Drag the preview or enter **X** and **Y** in display pixels to move the block. **Align** positions lines within the block. **Center block** moves the whole message to the middle of the screen. If the message exceeds the display, shorten it or reduce the size before sending.

Use **Save PNG** to export the preview or **Send Text** to display a static image. Sync Clock or Calendar to resume automatic updates. [View the mobile editor](docs/ink/text-mobile.png).

## Refresh schedule

| Mode | Display | Default sensor refresh |
| --- | --- | --- |
| Clock | Updates changed digits every minute, with periodic full refreshes to clear ghosting | Auto, on each full refresh every 2–3 minutes |
| Calendar | Advances at midnight | Every 60 minutes when enabled |

Each mode remembers its own sensor switch and interval. Choose **5, 10, 15, 30, 60 or 120 minutes**. A 15-minute interval shows the latest reading at 00, 15, 30 and 45 minutes past each hour. Turning off air monitoring stops UART reception. The module still draws power on this board.

### Status LEDs

At startup the LEDs blink red, green and blue in sequence. The **Status LED** switch controls subsequent alerts. The startup check always runs.

| 🟢 Within limits | 🔴 Any reading above its threshold | 🔵 Waiting for fresh data |
| :---: | :---: | :---: |
| Every 500 seconds | Every 120 seconds | Every 500 seconds |

eCO₂ is an estimate. Use these readings to follow trends. A single reading cannot establish indoor air quality compliance.

## Connect a 21VOC

| Module | nRF52811 board |
| --- | --- |
| TX | P0.26 (UART RX, 9600 baud, 8N1) |
| RX | Leave disconnected for receive-only operation |
| GND | Common ground |
| VCC | Check the supply and UART voltage limits for your module revision before connecting. |

The receiver checks 12-byte frames beginning with `0x2C`. See the [parser](GUI/Voc21.h) and [protocol notes in Chinese](21VOC.md).

## Build and test

The browser runs the same [C layout code](GUI/Ink029.h) as the firmware through WebAssembly. The [glyph generator](tools/digits.py) produces separate monochrome digits for the clock and calendar. See [InkRefresh.h](EPD/InkRefresh.h) for the partial refresh policy.

On macOS, install a C compiler, Make, Python 3, Pillow and Node.js. From the project root, run these commands.

```sh
make preview
make check
```

After editing the layout, rebuild the web preview with Zig 0.13.0. The web build runs without the Nordic SDK or Arm toolchain.

```sh
make web ZIG="$(command -v zig)"
make check
```

To build the device application, install Git and the Arm GNU toolchain. The script extracts nRF5 SDK 17.1.0 from a pinned upstream commit and verifies the SDK directory’s Git tree ID.

```sh
sh tools/fetch-sdk.sh
ARM_PREFIX=arm-none-eabi- make firmware
```

> **Check the flash layout before programming.** Back up the original device first. `.build/ink029.hex` contains only the application, starting at `0x19000`. The target already has S112 7.3.0 and a bootloader. See the [board notes in Chinese](START.md). The latest calendar and independent refresh schedules have passed software tests and await another check on the physical display.

## Credits and license

Based on [tsl0922/EPD-nRF5 · 06e5711](https://github.com/tsl0922/EPD-nRF5/tree/06e5711cab290df9d880582433e6cd35b6e5f48f) under [GPL v3](LICENSE). Thanks to [GxEPD2](https://github.com/ZinggJM/GxEPD2), [Waveshare e-Paper](https://github.com/waveshareteam/e-Paper) and [ATC_TLSR_Paper](https://github.com/atc1441/ATC_TLSR_Paper). Third-party components and the separately downloaded SDK retain their own licenses.
