# Paper · 电子纸空气时钟

[English](README.md) · **简体中文**

**蓝牙升级** · 支持 nRF52811 签名应用 ZIP 和 ESP32-C3 专用应用 BIN。旧 ESP32 需先通过 USB 迁移到双槽，全程保持外接供电。[安装与恢复](docs/firmware.md)

> **PaperLink** · 原生支持苹果家庭，默认关闭。保存 Wi-Fi 后持续接入外部电源，在网页开启 **HomeKit**，用 iPhone 家庭 App 扫描本机私有配对卡，即可添加温度、湿度和空气质量。开启后 Wi-Fi 常驻，功耗增加，关闭可恢复按需唤醒。首次保存 Wi-Fi 时，在系统蓝牙配对框输入屏幕上的六位数字，网页无需密钥文件。天气默认北京（BJ）。时钟底部显示城市缩写、图标和当前温度，日历底部显示三天预报。[布局预览](docs/ink/weather-layout.png)[接线与网页配置](esp32/PaperLink.md)

一块 2.9 英寸的红黑白墨水屏，平时看时间，偶尔看空气。用浏览器通过蓝牙校时、切换月历、调整读数更新间隔，也可以送上一张照片。

[下载 ZIP](https://github.com/Yvonne-OH/e-paper/archive/refs/heads/main.zip) · [构建与硬件](START.md) · [21VOC 接线与协议](21VOC.md) · [上游项目](https://github.com/tsl0922/EPD-nRF5)

![时钟模式，08:36，温湿度表情和三项空气读数](docs/ink/clock-3x.png)

**HINK-E029A14-A1　·　296 × 128　·　nRF52811　·　可选 21VOC**

时间占据主画面。红色留给日期、冒号和低电量提醒，右侧三项读数始终为黑色。温度与湿度各有一张小脸。电池直接显示电压，电量低时改为红色空电池。

## 同一块屏，两种月历

| 纯日历 | 带空气读数的日历 |
| :---: | :---: |
| ![纯月历](docs/ink/calendar-3x.png) | ![传感器月历](docs/ink/calendar-air-3x.png) |
| 午夜换日，保留完整月视图 | 右侧显示读数，默认每小时更新 |

以上三张图由固件布局代码按原始像素绘制，放大 3 倍展示。可以查看原尺寸的 [时钟](docs/ink/clock.png)、[日历](docs/ink/calendar.png) 和 [空气日历](docs/ink/calendar-air.png)。实际墨水屏的色泽和残影需在设备上观察。

## 先在浏览器里试试

| 深色 · 时钟 | 浅色 · 月历 |
| :---: | :---: |
| ![黑色主题控制页](docs/ink/desktop.png) | ![白色主题控制页](docs/ink/calendar-desktop.png) |

[手机上的时钟](docs/ink/mobile.png) · [手机上的月历](docs/ink/calendar-mobile.png) · [关闭空气读数](docs/ink/clock-only.png) · [模拟超限提醒](docs/ink/high-demo.png)

1. 下载并解压整个项目，用桌面 Chrome 或 Edge 打开 `html/index.html`。离线预览无需开发板或编译工具。
2. 选择 **Clock** 或 **Calendar**，调整时间或翻月。用 **Save PNG** 导出 296 × 128 图片。右上角可切换网页黑白主题。
3. 有兼容固件时，点 **Connect** 选择设备，设置 **Air quality**、**Sensor refresh** 和 **Status LED**，再点 **Sync Clock** 或 **Sync Calendar**。设备同步电脑当前时间，手选日期仅影响预览。断电后请重新校时。

网页截图使用模拟设备演示。若出现 **Firmware update required**，请先核对设备固件版本。

## 显示文字

选择 **Text**，输入单行或多行中英文。可选字体和字重，字号为 8–128 像素，**Width** 控制自动换行宽度。文字和背景都可选黑、红、白。实际字体取决于手机或电脑安装的字体。

拖动预览或输入 **X** 和 **Y**，可按屏幕像素移动整段文字。**Align** 设置行对齐，**Center block** 将整段文字放回屏幕中央。文字超出屏幕时，请先缩小字号或精简内容。

用 **Save PNG** 导出预览，或用 **Send Text** 发送静态画面。重新同步时钟或日历即可恢复自动更新。[查看手机编辑界面](docs/ink/text-mobile.png)。

## 什么时候刷新？

| 模式 | 画面 | 空气读数默认设置 |
| --- | --- | --- |
| 时钟 | 每分钟走时，局刷只更新变化的数字，定期全刷清理残影 | Auto，随全刷每 2–3 分钟更新 |
| 月历 | 午夜换日 | 开启后每 60 分钟更新 |

两种模式分别保存空气开关和更新周期，可选 **5、10、15、30、60、120 分钟**。例如设置为 15 分钟，屏幕会在每小时的 00、15、30、45 分显示最新读数。关闭采集会停用串口，当前硬件仍给模块供电。

### 状态灯

上电依次闪红、绿、蓝。可在网页关闭状态提示。

| 🟢 读数正常 | 🔴 任一指标超过提醒线 | 🔵 等待数据 |
| :---: | :---: | :---: |
| 每 500 秒 | 每 120 秒 | 每 500 秒 |

eCO₂ 是估算值。瞬时读数适合观察趋势，不能用来判定室内空气是否达标。

## 开发与验证

网页通过 WebAssembly 运行与固件共用的 [C 布局](GUI/Ink029.h)。[数字轮廓](tools/digits.py) 分别生成时钟和日历的单色字形。局刷策略见 [InkRefresh.h](EPD/InkRefresh.h)。

在 macOS 上准备 C 编译器、Python 3、Pillow 和 Node.js 后运行以下命令。

```sh
make preview
make check
```

修改布局后，用 Zig 0.13.0 重新生成网页预览。只编译网页时可跳过 SDK 和 Arm 工具链。

```sh
make web ZIG="$(command -v zig)"
make check
```

编译设备应用需要 Git 和 Arm GNU 工具链。脚本会从上游固定提交提取 nRF5 SDK 17.1.0 并校验目录版本。

```sh
sh tools/fetch-sdk.sh
ARM_PREFIX=arm-none-eabi- make firmware
```

> **烧录前请核对分区。** `.build/ink029.hex` 只包含应用。目标板已有 S112 7.3.0 和引导程序，应用起点为 `0x19000`。请先阅读 [板级记录](START.md)，保留原机备份。新版月历和独立刷新周期已做软件验证，仍待实屏复测。

## 来源与许可

基于 [tsl0922/EPD-nRF5 · 06e5711](https://github.com/tsl0922/EPD-nRF5/tree/06e5711cab290df9d880582433e6cd35b6e5f48f) 开发，沿用 [GPL v3](LICENSE)。感谢 [GxEPD2](https://github.com/ZinggJM/GxEPD2)、[Waveshare e-Paper](https://github.com/waveshareteam/e-Paper) 和 [ATC_TLSR_Paper](https://github.com/atc1441/ATC_TLSR_Paper)。第三方代码及单独获取的 SDK 遵循各自许可。

