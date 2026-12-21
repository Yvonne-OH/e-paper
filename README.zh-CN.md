# Paper · 电子纸空气时钟

[English](README.md) · **简体中文**

一块 2.9 英寸的红黑白墨水屏，可以看时间、翻月历、查看室内空气读数。用桌面浏览器通过蓝牙控制。搭配 ESP32-C3 后，还可以获取天气、联网校时和接入苹果家庭。

[下载源码](https://github.com/Yvonne-OH/e-paper/archive/refs/heads/main.zip) · [快速上手](#先在浏览器里试试) · [苹果家庭](#苹果家庭) · [蓝牙升级](#蓝牙升级) · [接线](#双板接线) · [构建](#开发与验证)

![上方为带日期框和三天分格预报的月历，下方为显示当天室外气温与室内舒适度的时钟](docs/ink/weather-layout.png)

**HINK-E029A14-A1 · 296 × 128 · nRF52811 + ESP32-C3 · 21VOC**

| 时钟 | 月历 |
| --- | --- |
| 大号时间、红色日期和电池电压。低电量时显示红色空电池。 | 左侧日期带圆角外框，右侧月历用红色标出今天。 |
| 底部同时显示室外天气和室内温湿度表情。 | 底部一天一格，依次显示星期、天气图标和最低／最高气温（°C）。 |

上图使用固件绘图代码和示例数据。两张小脸分别表示温度和湿度是否舒适，eCO₂、TVOC 和 HCHO 数字始终为黑色。实际色泽和残影以实屏为准。

## 先在浏览器里试试

| 深色 · 时钟 | 浅色 · 月历 |
| :---: | :---: |
| ![黑色主题控制页](docs/ink/desktop.png) | ![白色主题控制页](docs/ink/calendar-desktop.png) |

[手机上的时钟](docs/ink/mobile.png) · [手机上的月历](docs/ink/calendar-mobile.png) · [关闭空气读数](docs/ink/clock-only.png) · [模拟超限提醒](docs/ink/high-demo.png)

1. 下载并解压整个项目，用桌面 Chrome 或 Edge 打开 `html/index.html`。离线预览无需开发板或编译工具。
2. 选择 **Clock** 或 **Calendar**，调整时间或翻月。用 **Save PNG** 导出 296 × 128 图片。右上角可切换网页黑白主题。
3. 有兼容固件时，点 **Connect** 选择设备，设置 **Air quality**、**Sensor refresh** 和 **Status LED**，再点 **Sync Clock** 或 **Sync Calendar**。设备同步电脑当前时间，手选日期仅影响预览。断电后请重新校时。

网页截图使用模拟设备演示。若出现 **Firmware update required**，请先核对设备固件版本。

## 天气与校时

展开 **Apple Home · HomeKit → Optional · Wi-Fi, time & weather**，填写 2.4 GHz Wi-Fi 名称和密码。默认城市为北京（`BJ`），也可以输入城市名，或选 **Device IP** 按公网出口估算位置。**City code** 可覆盖自动生成的两位字母缩写。设备不保存经纬度。

![网络校时、时区偏移与天气设置，默认城市为北京](docs/ink/wifi-weather.png)

点击 **Save to ESP32 via Paper**。首次配对时，在电脑的系统蓝牙提示框输入墨水屏上的六位数字。保存会替换整份网络设置，修改城市时也要重新填写 Wi-Fi 密码。保存后点 **Request readings** 检查结果。

顶部三个图标依次表示浏览器蓝牙连接、最近一次通过校验的串口通信和上次请求时的 Wi-Fi 状态。Wi-Fi 图标显示的是上次结果。天气消失时，先请求新读数并核对时间戳。成功获取的天气会缓存 30 分钟。

## 苹果家庭

![模拟设备已启用 HomeKit，页面显示外接电源提示和私人配对卡入口](docs/ink/apple-home.png)

**HomeKit 默认关闭。开启后 Wi-Fi 持续在线，功耗增加，必须保持外部供电。**

1. 保存 Wi-Fi，打开 **HomeKit** 并确认外部供电。等约 10 秒，点击 **Request readings**。
2. 看到 **HomeKit online** 后，在同一局域网的 iPhone 打开「家庭」→「+」→「添加配件」。在构建固件的电脑上点击 **Open private pairing QR**，用 iPhone 扫描配对卡。
3. 开启 **Air quality** 并同步当前显示模式，让传感器定期更新。苹果家庭可接收温度、湿度和包含 TVOC 浓度的空气质量信息。eCO₂ 和 HCHO 单项读数可在墨水屏及控制页查看。

关闭 HomeKit 后，ESP32 在两次请求之间恢复深睡，配对关系保留。请勿公开二维码或八位 HomeKit 配对码。

## 蓝牙升级

展开控制页底部的 **Bluetooth firmware update**，两块板都要保持供电。页首下载的是项目源码，不能直接用于烧录。

| 显示板 · nRF52811 | 联网板 · ESP32-C3 |
| :--- | :--- |
| [![显示板签名 ZIP 已通过文件检查](docs/ink/dfu-display.png)](docs/firmware.md#nrf52811--display) | [![联网板专用 BIN 已通过文件检查，等待授权](docs/ink/ota-network.png)](docs/firmware.md#esp32-c3--network) |
| 签名应用 ZIP → **Enter DFU mode** → **Select DFU & install** | 专用应用 BIN → **Authorize via Paper** → **Select ESP32 & install** |
| 保留 Nordic 引导程序。中断后用同一个 ZIP 尝试续传。 | 单槽旧版首次必须用 USB 迁移。中断后需要重新授权并完整重传。 |

[首次安装、蓝牙升级与故障恢复](docs/firmware.md) · [English guide](docs/firmware.en.md)

**验证范围** · 使用真实固件文件和模拟蓝牙设备完成了浏览器传输测试。双槽迁移和无线烧录仍需真机验证。

## 显示文字

选择 **Text**，输入单行或多行中英文。可选字体和字重，字号为 8–128 像素，**Width** 控制自动换行宽度。文字和背景都可选黑、红、白。实际字体取决于手机或电脑安装的字体。

拖动预览或输入 **X** 和 **Y**，可按屏幕像素移动整段文字。**Align** 设置行对齐，**Center block** 将整段文字放回屏幕中央。文字超出屏幕时，请先缩小字号或精简内容。

用 **Save PNG** 导出预览，或用 **Send Text** 发送静态画面。重新同步时钟或日历即可恢复自动更新。[查看手机编辑界面](docs/ink/text-mobile.png)。

## 显示照片

在 **Photo** 里选择 **Choose photo**。可先发送下方的八级测试图，观察黑色和红色在实屏上的深浅。不同深浅由像素覆盖率模拟，屏幕仍只有红、黑、白三色。

![黑色与红色八级像素覆盖率测试](docs/ink/ink-steps.png)

## 什么时候刷新？

| 模式 | 画面 | 空气读数默认设置 |
| --- | --- | --- |
| 时钟 | 每分钟走时，局刷只更新变化的数字，定期全刷清理残影 | Auto，随全刷每 2–3 分钟更新 |
| 月历 | 午夜换日 | 开启后每 60 分钟更新 |

两种模式分别保存空气开关和更新周期，可选 **5、10、15、30、60、120 分钟**。例如设置为 15 分钟，屏幕会在每小时的 00、15、30、45 分显示最新读数。PaperLink 仅在采样时给 21VOC 通电。关闭自动采集后，天气请求仍可独立运行。

### 状态灯

上电依次闪红、绿、蓝。可在网页关闭状态提示。

| 🟢 读数正常 | 🔴 任一指标超过提醒线 | 🔵 等待数据 |
| :---: | :---: | :---: |
| 每 500 秒 | 每 120 秒 | 每 500 秒 |

eCO₂ 是估算值。瞬时读数适合观察趋势，不能用来判定室内空气是否达标。

## 双板接线

nRF52811 负责蓝牙控制、定时和屏幕刷新。它通过串口请求 ESP32-C3 采样、校时或获取天气。开启 HomeKit 后，ESP32 会持续联网，传感器仍然按需供电。

| 信号 | 发送端 | 接收端 |
| --- | --- | --- |
| 唤醒与请求 | nRF P0.25 | ESP GPIO4 |
| 读数与回执 | ESP GPIO5 | nRF P0.26 |
| 21VOC 数据 | 模块 TX | ESP GPIO0 |
| 传感器电源 | ESP GPIO2 | AO3401A 栅极控制电路，低电平开启 |

两板共地，串口为 **9600 8N1**。使用双板接法时，P0.26 接收 ESP32 的回复，不能再并接传感器 TX。[双板接线图与协议](esp32/PaperLink.md) · [旧版直连说明](21VOC.md)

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

> **烧录前请核对分区。** `.build/ink029.hex` 只包含应用。目标板已有 S112 7.3.0 和引导程序，应用起点为 `0x19000`。请先阅读 [板级记录](START.md)，保留原机备份。无线安装请使用[签名应用 ZIP](docs/firmware.md)。

## 来源与许可

基于 [tsl0922/EPD-nRF5 · 06e5711](https://github.com/tsl0922/EPD-nRF5/tree/06e5711cab290df9d880582433e6cd35b6e5f48f) 开发，沿用 [GPL v3](LICENSE)。感谢 [GxEPD2](https://github.com/ZinggJM/GxEPD2)、[Waveshare e-Paper](https://github.com/waveshareteam/e-Paper) 和 [ATC_TLSR_Paper](https://github.com/atc1441/ATC_TLSR_Paper)。第三方代码及单独获取的 SDK 遵循各自许可。

