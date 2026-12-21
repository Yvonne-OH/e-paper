# Paper · Bluetooth firmware updates

**English** · [简体中文](firmware.md) · [Project overview](../README.md)

Open `html/index.html` in desktop Chrome or Edge and expand **Bluetooth firmware update**. Keep external power connected, close other Bluetooth clients and keep the page open. The browser checks the file locally. Use a trusted build.

| Target | Select | First installation |
| --- | --- | --- |
| [nRF52811](#nrf52811) | Signed application ZIP | Requires the matching Nordic Secure DFU bootloader and S112 7.3.0 |
| [ESP32-C3](#esp32-c3) | Private `PaperNode.ino.bin` | Older single-slot boards require [USB migration](#usb-migration) |

**Test coverage** · Screenshots show local file checks. Transfer tests used simulated devices. Physical BLE flashing, first USB migration and recovery have not been verified on these units.

## nRF52811

![The signed ZIP is selected and the button to enter DFU is available](ink/dfu-display.png)

1. Select **Connect** at the top of the page. Choose **nRF52811 · Display** and the application ZIP. The browser checks the application layout, target, digest and signature. Skip the repository ZIP, raw HEX and full flash backups.
2. Select **Enter DFU mode**. The display disconnects as it switches to its bootloader. If it is already in DFU mode, skip this step.
3. Select **Select DFU & install** and choose the bootloader in the Bluetooth picker. The browser checks each object's CRC before execution. Keep the board powered through the restart.

### Build the ZIP

Follow the [nRF build instructions](../README.md#build-and-test). The packager uses Python `cryptography` and expects `.build/arm/bin/arm-none-eabi-objcopy`. Use a version higher than the installed version. The example uses 27.

```sh
make firmware
python3 tools/dfu_zip.py --version 27 --key /path/to/signing.pem
```

The application occupies at most 52 KiB from `0x19000` to `0x25FFF`. Preserve the bootloader and settings. The upstream example key is publicly known, so a valid signature alone cannot establish who built the package. For a new device, provision your own signing key and update both the bootloader and browser verification keys.

## ESP32-C3

![The private application has passed local checks. Authorization is required before installation](ink/ota-network.png)

1. Connect to Paper and select **ESP32-C3 · Network**. Choose `.build/bleota/PaperNode.ino.bin` from the same installation. Keep this file private. It contains credentials. Never use a merged image, a bootloader or another board’s BIN.
2. Select **Authorize via Paper**. The paired nRF forwards a one-time authorization to the ESP32. HomeKit, sampling and weather pause during the update.
3. Within **two minutes**, select **Select ESP32 & install** and choose the exact `Paper-XXXX` name shown on the page. The browser now transfers directly to the ESP32. The session has a 45-minute limit.
4. The ESP32 authenticates each block of up to 4,096 bytes, writes to the inactive slot and checks the image and SHA-256 before switching boot slots. A rollback-capable bootloader can revert if startup checks fail.

### USB migration

The migration utility targets the original PaperNode 4 MiB single-slot layout. Use the same private build directory and pairing files. Build with Arduino ESP32 3.3.12, ArduinoJson 7.4.3 and HomeSpan 2.1.8. See [PaperLink](../esp32/PaperLink.md) for the commands. The sketch’s `partitions.csv` defines the actual layout.

```mermaid
flowchart LR
    A["Original app + SPIFFS"] -->|USB migration| B["app0 · running"]
    B -->|BLE writes app1| C["Verify image"]
    C -->|Passed| D["Boot app1"]
    C -->|Interrupted| B
```

| Region | Address | Purpose |
| --- | --- | --- |
| NVS and OTA data | `0x9000–0xFFFF` | Preserved during migration |
| app0 | `0x10000–0x1FFFFF` | First 2,031,616-byte slot |
| app1 | `0x200000–0x3EFFFF` | Second slot, replacing the unused application tail and SPIFFS |
| Core dump | `0x3F0000–0x3FFFFF` | Preserved |

Use Python `esptool` 4.8.1 and substitute your board’s actual USB port. If the ESP32 is asleep, hold BOOT, tap RESET and release BOOT. The installer backs up all 4 MiB and checks the bootloader, partition table, keys and unused space. If a check fails, stop and inspect the backup. Keep the USB cable attached throughout migration.

```sh
python3 tools/esp_ota_install.py --port /dev/cu.usbmodem1301 --install
```

## Recovery

| Symptom | Action |
| --- | --- |
| The Nordic transfer stopped | Choose the same signed ZIP and reconnect to the DFU bootloader. If both the application and DFU are unavailable, use J-Link with the original backup. |
| The ESP32 transfer stopped | Wait for restart, authorize again and send the entire BIN. |
| The progress bar reached 100% | Reconnect to Paper, select **Request readings**, then sync the clock or calendar. Check the display, sensor data and HomeKit if enabled. |

## Offline test

With both builds, Playwright and Edge installed, run this from the project root. Adjust the ZIP name to match the build.

```sh
node tools/firmware_check.cjs .build/Paper-nRF52811-v27.zip .build/bleota/PaperNode.ino.bin
```
