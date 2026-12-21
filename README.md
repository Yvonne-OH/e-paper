# Paper · E-Paper Air Quality Clock

**English** · [简体中文](README.zh-CN.md)

A 2.9-inch red, black and white display that shows the time, a monthly calendar and indoor air readings. Configure it over Bluetooth from a desktop browser. Add an ESP32-C3 for weather, network time and Apple Home.

[Download source](https://github.com/Yvonne-OH/e-paper/archive/refs/heads/main.zip) · [Quick start](#try-it-in-your-browser) · [Apple Home](#apple-home) · [Bluetooth updates](#bluetooth-firmware-updates) · [Wiring](#connect-a-21voc) · [Build](#build-and-test)

![Calendar with three forecast cells and a clock with current weather, both showing indoor readings](docs/ink/weather-layout.png)

**HINK-E029A14-A1 · 296 × 128 · nRF52811 + ESP32-C3 · 21VOC**

| Clock | Calendar |
| --- | --- |
| Large digits, a red date and a voltage readout. A low battery turns red and appears empty. | A framed date sits beside the full month. The current day is highlighted in red. |
| The bottom row pairs outdoor conditions with indoor comfort faces. | Three separate cells show the day, weather icon and low/high in °C. |

The images use sample data rendered by the firmware. The two faces indicate temperature and humidity comfort. The eCO₂, TVOC and HCHO numbers stay black. Actual color and ghosting depend on the panel.

## Try it in your browser

| Dark theme · Clock | Light theme · Calendar |
| :---: | :---: |
| ![Clock controls in dark mode](docs/ink/desktop.png) | ![Calendar controls in light mode](docs/ink/calendar-desktop.png) |

[Mobile clock](docs/ink/mobile.png) · [Mobile calendar](docs/ink/calendar-mobile.png) · [Clock without readings](docs/ink/clock-only.png) · [Simulated alert](docs/ink/high-demo.png)

1. Download and extract the ZIP. Open `html/index.html` in desktop Chrome or Edge. The preview works offline without hardware or a build toolchain.
2. Choose **Clock** or **Calendar**. Adjust the time or browse months, then select **Save PNG** to export a 296 × 128 image. Switch themes in the upper right.
3. With compatible firmware, select **Connect** and pair your device. Set **Air quality**, **Sensor refresh** and **Status LED**, then select **Sync Clock** or **Sync Calendar**. Sync uses your computer’s current time. A date selected manually affects only the preview. Sync again after a power loss.

The screenshots use a simulated device. If you see **Firmware update required**, check the firmware version on your board.

## Weather and network time

Open **Apple Home · HomeKit → Optional · Wi-Fi, time & weather**. Enter a 2.4 GHz network and its password. Choose **City name** (Beijing, `BJ`, by default) or **Device IP**. The optional two-letter code overrides the automatic city label. Paper stores no coordinates.

![Network time, UTC offset and city selection with Beijing as the default](docs/ink/wifi-weather.png)

Select **Save to ESP32 via Paper**. On first use, enter the six digits from the display in your computer’s Bluetooth prompt. Saving replaces the entire network profile, so re-enter the password when changing cities. Select **Request readings** to check the result.

The three indicators show the browser’s Bluetooth connection, the last verified UART exchange and Wi-Fi on the last request. Wi-Fi is a snapshot. If the forecast disappears, request fresh readings and check the timestamp. A successful forecast is cached for 30 minutes.

## Apple Home

![HomeKit enabled on a simulated device, with the external power reminder and pairing card link](docs/ink/apple-home.png)

**HomeKit is off by default. Keep external power connected while it is on.** Wi-Fi stays active so the accessory can respond to Apple Home.

1. Save Wi-Fi, turn on **HomeKit** and confirm external power. Wait about 10 seconds and select **Request readings**.
2. When **HomeKit online** appears, open **Home → + → Add Accessory** on an iPhone on the same network. Scan the private card from **Open private pairing QR** on the build computer.
3. Enable **Air quality** and sync the active display mode for fresh readings. HomeKit exposes temperature, humidity and air quality with VOC density. Paper also shows eCO₂ and HCHO separately.

Turning HomeKit off restores deep sleep between requests and preserves pairing. Keep the QR card and the eight-digit HomeKit code private.

## Bluetooth firmware updates

Open **Bluetooth firmware update** at the bottom of the controller. Keep both boards powered. The source archive at the top of this page cannot be flashed.

| Display · nRF52811 | Network · ESP32-C3 |
| :--- | :--- |
| [![Display firmware ZIP checked in the controller](docs/ink/dfu-display.png)](docs/firmware.en.md#nrf52811) | [![Private ESP32 application checked before authorization](docs/ink/ota-network.png)](docs/firmware.en.md#esp32-c3) |
| Signed application ZIP → **Enter DFU mode** → **Select DFU & install** | Device-specific BIN → **Authorize via Paper** → **Select ESP32 & install** |
| Keep the Nordic bootloader. Retry an interrupted transfer with the same ZIP. | A single-slot board needs one USB migration. After interruption, authorize again and resend the entire file. |

[Preparation, installation and recovery](docs/firmware.en.md) · [中文升级指南](docs/firmware.md)

**Validation** · The browser transfer tests used real firmware files and simulated Bluetooth devices. The dual-slot migration and wireless flashing still need hardware verification.

## Display a message

Choose **Text** and type one or more lines. Pick a font and weight, set the size (8–128 px) and adjust the width for wrapping. Choose black, red or white for the ink and background. Fonts come from your computer or phone.

Drag the preview or enter **X** and **Y** in display pixels to move the block. **Align** positions lines within the block. **Center block** moves the whole message to the middle of the screen. If the message exceeds the display, shorten it or reduce the size before sending.

Use **Save PNG** to export the preview or **Send Text** to display a static image. Sync Clock or Calendar to resume automatic updates. [View the mobile editor](docs/ink/text-mobile.png).

## Display a photo

Choose **Photo → Choose photo**. Try the eight-step test first to see how black and red reproduce on your panel. Dithering varies pixel coverage to simulate intermediate tones on the three-color screen.

![Black and red coverage test](docs/ink/ink-steps.png)

## Refresh schedule

| Mode | Display | Default sensor refresh |
| --- | --- | --- |
| Clock | Updates changed digits every minute, with periodic full refreshes to clear ghosting | Auto, on each full refresh every 2–3 minutes |
| Calendar | Advances at midnight | Every 60 minutes when enabled |

Each mode remembers its own sensor switch and interval. Choose **5, 10, 15, 30, 60 or 120 minutes**. A 15-minute interval shows the latest reading at 00, 15, 30 and 45 minutes past each hour. PaperLink powers the 21VOC only for sampling. With air monitoring off, weather requests can still run without powering the sensor.

### Status LEDs

At startup the LEDs blink red, green and blue in sequence. The **Status LED** switch controls subsequent alerts. The startup check always runs.

| 🟢 Within limits | 🔴 Any reading above its threshold | 🔵 Waiting for fresh data |
| :---: | :---: | :---: |
| Every 500 seconds | Every 120 seconds | Every 500 seconds |

eCO₂ is an estimate. Use these readings to follow trends. A single reading cannot establish indoor air quality compliance.

## Connect a 21VOC

The nRF52811 schedules measurements and drives the screen. It asks the ESP32-C3 for readings, network time and weather over UART. Even with HomeKit online, the sensor is powered only during sampling.

| Signal | From | To |
| --- | --- | --- |
| Wake and request | nRF P0.25 | ESP GPIO4 |
| Readings and reply | ESP GPIO5 | nRF P0.26 |
| 21VOC frames | Sensor TX | ESP GPIO0 |
| Sensor power | ESP GPIO2 | AO3401A gate circuit, active low |

Use a common ground and **9600 8N1**. On this revision, P0.26 receives replies from the ESP32. Do not also connect the sensor TX to that pin. [PaperLink wiring and protocol](esp32/PaperLink.md) · [Legacy direct wiring](21VOC.md)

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

> **Check the flash layout before programming.** Back up the original device first. `.build/ink029.hex` contains only the application, starting at `0x19000`. The target already has S112 7.3.0 and a bootloader. See the [board notes in Chinese](START.md). For wireless installation, build a [signed application ZIP](docs/firmware.en.md#nrf52811).

## Credits and license

Based on [tsl0922/EPD-nRF5 · 06e5711](https://github.com/tsl0922/EPD-nRF5/tree/06e5711cab290df9d880582433e6cd35b6e5f48f) under [GPL v3](LICENSE). Thanks to [GxEPD2](https://github.com/ZinggJM/GxEPD2), [Waveshare e-Paper](https://github.com/waveshareteam/e-Paper) and [ATC_TLSR_Paper](https://github.com/atc1441/ATC_TLSR_Paper). Third-party components and the separately downloaded SDK retain their own licenses.
