# PaperLink · nRF52811 主控和 ESP32-C3 休眠节点

双板使用 [PaperNode](PaperNode/PaperNode.ino) 和 [nRF 主控](../EPD/VocUart.c)。旧版 VocMonitor 只用于连续 USB 调试，不能与 PaperNode 同时运行。

## 双板数据流

```mermaid
flowchart LR
    Web["网页控制器"] <-->|蓝牙| NRF["nRF52811"]
    NRF --> Ink["296 × 128 墨水屏"]
    NRF <-->|UART 9600| ESP["ESP32-C3"]
    ESP -->|GPIO2 控电| Sensor["21VOC"]
    Sensor -->|GPIO0 接收| ESP
    ESP <-->|Wi-Fi| Net["校时与天气"]
    ESP -->|HomeKit| Home["苹果家庭"]
    Web -.->|仅在升级授权后直传| ESP
```

## 配置

1. 用桌面 Chrome 或 Edge 打开 [英文控制页](../html/index.html)，刷新后选择 **Connect**，只选自己的 NRF_EPD 设备。日常控制和配网都通过 nRF。只有[升级 ESP32 固件](../docs/firmware.md)时，网页才会连接 ESP32 的临时蓝牙服务。
2. 展开 **Apple Home · HomeKit**，首次先保存 Wi-Fi。HomeKit 默认关闭，升级旧配置也不自动启用。开关通过 nRF 单独保存，不重填网络凭据。**开启会增加功耗，必须持续接入外部电源。** 关闭后恢复请求间深睡，苹果家庭会显示无响应，已配对关系保留。电源提示由用户确认，板子无法检测外部电源。
3. 开启后等待约 10 秒，点击 **Request readings**。看到 HomeKit online 后，在同一局域网的 iPhone「家庭」里点 + → 添加配件，扫描 **Open private pairing QR** 打开的本地二维码（仅构建机可用），或使用 `.build/homekit.txt` 首个八位数字手动配对。二维码及配对码不要公开。HomeKit online 表示服务在线，配对结果以家庭 App 为准。读数由 nRF 请求触发，请开启空气采集。温湿度和 TVOC 来自 21VOC，TVOC 按 HomeKit 量程上限截到 1000 µg/m³。任一空气指标超过墨水屏现有阈值时报告差，否则报告良好。eCO₂ 与 HCHO 单独数值在控制页查看。采集失败标记故障。
   ![模拟设备的 HomeKit 在线状态与私人配对卡入口](../docs/ink/apple-home.png)

4. 网页顶部从左至右显示网页与 nRF 的蓝牙连接、最近一次 nRF 与 ESP32 串口校验结果、ESP32 上次唤醒的 Wi-Fi 结果。时间是浏览器收到回执的本地时间。墨水屏在全刷时更新快照，网页的蓝、绿、橙图标分别对应蓝牙、串口和 Wi-Fi。墨水屏用红色蓝牙、黑色双箭头和黑色 Wi-Fi。未连接、未验证的图标隐藏。关闭 HomeKit 后 ESP32 平时休眠。
5. **Optional · Wi-Fi, time & weather** 用于网络、校时和天气。输入 2.4 GHz Wi-Fi，按需启用 NTP 和天气，设置当地 UTC 偏移分钟数，中国大陆为 480。网页默认北京（BJ）。选择 **City name** 并填写中文城市名，或选 **Device IP**。缩写按拼音首字母自动生成，常见多音字有单独校正。手动模式可以在 **City code** 指定两个英文字母。ESP32 直接请求[国内 UAPI](https://uapis.cn/docs/api-reference/get-misc-weather) 获取实况和三天预报。IP 模式由服务按设备公网出口 IP 估算城市，VPN 或运营商出口可能造成偏差。天气设置仅保存城市名、可选缩写或 IP 模式，不保存经纬度。旧坐标和旧版城市编号在读取配置时移除，Wi-Fi 和校时保留。请选择新方式并保存以启用天气。天气缓存 30 分钟，失败时限当日且最多 2 小时。时钟显示当前天气和室外温度，月历显示今天起三天的天气、最低和最高温度，单位为 °C。
   ![Wi-Fi、网络校时与天气城市选项](../docs/ink/wifi-weather.png)

6. 点击 **Pair Mac** 可单独配对，不会写入网络设置。点击 **Save to ESP32 via Paper** 也会自动发起首次配对。配对时，将墨水屏上的六位数字输入电脑的系统蓝牙配对框。不要在聊天或网页输入验证码。成功后在同一台电脑上可复用绑定。板子仅保存最近一台电脑的绑定，切换电脑或清除绑定后可能需要在系统蓝牙设置中忽略旧设备再连接。若配对时短暂断开，网页会尝试重连同一设备，不自动重发设置。请检查状态再保存。配对页会覆盖静态图片和文字，需要重新发送。看到 Saved 后点 **Request readings** 测试，再同步 Clock 或 Calendar。每次保存替换完整配置。勾选 Clear stored network settings 再保存可恢复离线。
7. 时钟 Auto 在常规全刷点采样，固定周期有 5、10、15、30、60、120 分钟。月历默认每小时。关闭空气采集仍可在同步时读取天气，启用天气后每小时单独请求，不给 21VOC 上电。手动采集会打开传感器。断电后请重新同步时间。

## 接线与协议

R5、R6 焊接，R4、R7、R10 不焊，H7 不短接，两板共地。GPIO2 低电平打开 AO3401A，21VOC TX → GPIO0。GPIO1 留作输入。H1.1 接 nRF P0.25 → ESP GPIO4，H1.2 接 ESP GPIO5 → nRF P0.26。

- nRF P0.25 平时高，先拉低 80 ms 唤醒 GPIO4，再配置 9600 8N1。ESP 回复 7E 后开始传输。nRF 在调度器中等待，中断继续计时。握手和接收设有超时，失败不把上一帧冒充为新数据。
- 请求为 A5、序号、操作、两字节小端长度、载荷、CRC16。操作 1 采集，2 保存，3 仅联网。回复 37 字节依次为 A6、序号、状态、标志、12 字节 21VOC 帧、4 字节本地秒数、2 字节室外温度十分值、天气代码、三组每日天气代码和有符号最低最高整度值、缓存年龄标记、两个 ASCII 城市字母、CRC16。缓存标记 0 关闭，255 不可用，其他值减 1 为缓存分钟数。代码 255 表示无天气。两端共用 [CRC16-CCITT](../GUI/PaperLink.h)，初值 FFFF，高字节先发。nRF 同时检查序号、原始帧校验和与湿度范围。
- 采集跳过首帧，通常取第三个有效帧，5.9 秒内只有两帧时取第二帧。温湿度和气体读数仅作趋势参考，未做冷启动精度标定。传感器采完立即关断。配置请求不用打开传感器。
- ESP32-C3 正常通过 GPIO4 低电平唤醒，串口线持续为低时改为 30 秒后检查一次，防止反复重启。深睡时 USB 串口会消失。开发板有电源灯和稳压器，整板实际电流需另测。
- BLE 写入 42 查询、43 分片、44 主动采集，均为十六进制。43 后为片号，最高位表示末片，其余每片最多 18 字节。配网使用系统 BLE Passkey Entry 和单主机绑定。配网前通过认证读取 62750004 特征中的 ESP32 公钥。网页每次生成随机 AES-256 密钥，使用 RSA-OAEP SHA-256 封装为 256 字节，随后是 12 字节随机 IV、AES-GCM 密文和 16 字节认证标签。nRF 拒绝未经认证的 43 分片。ESP 在 NVS 保存加密配置，以浏览器时间戳拒绝旧版本。请保持电脑时钟准确。nRF 无需保存联网密码。配置密钥也在 ESP 固件中，物理读出固件仍有风险。普通蓝牙显示命令仍沿用原有开放服务。
- 天气可用且协商的通知载荷允许 22 字节时，回执使用协议 3，末尾追加两个 ASCII 城市字母。其他情况下使用 20 字节协议 2。
- 20 字节回执为 42、协议 2、操作、状态、标志、序号、室外温度低高字节、天气代码、9 字节预报、缓存年龄标记和连接位图。位图低四位依次表示请求过、回复校验通过、Wi-Fi 已配置、Wi-Fi 已连接。状态 0 成功，1 唤醒超时，2 回复超时，3 校验错，4 原始帧错，5 忙，6 分片错，7 传感器超时，8 配置解密、格式或版本错误，9 未知操作，10 未认证。标志低位到高位为 Wi-Fi、时钟、HomeKit 在线、有效空气帧、配置已存、联网启用、HomeKit 启用、NTP 启用。

## 本机编译

在项目根目录执行。使用 Arduino ESP32 3.3.12 和 ArduinoJson 7.4.3 和 HomeSpan 2.1.8。密钥生成脚本会保留现有密钥。请离线备份 .build/paper.key 和 .build/provision.pem。前者用于 ESP32 本地存储，后者对应 nRF 的配网公钥。网页不需要这两个文件。重新生成前者会导致旧配置无法解密，更换后者需要重新编译烧录两块板。不要发布带密钥的固件。

```sh
make web check firmware
python3 esp32/make_key.py
# macOS only. Keep the private setup files in .build and use one build per board.
umask 077
swift tools/home_card.swift
D="$HOME/.local/share/arduino-cli"
F=esp32:esp32:esp32c3:CDCOnBoot=cdc,PartitionScheme=no_ota
arduino-cli --config-file "$D/arduino-cli.yaml" compile -b "$F" --build-path "$PWD/.build/bleota" --build-property "compiler.cpp.extra_flags=-I$PWD/GUI -I$PWD/.build" esp32/PaperNode
```

ESP32 使用项目 partitions.csv 的双应用槽，保留 NVS 并取消 SPIFFS。旧设备首次迁移需要 USB，详见[蓝牙升级](../docs/firmware.md)。两板需使用同一版串口协议。

nRF 的 HEX 仅含应用，已有 DFU 引导的板子还要匹配应用校验页。请勿直接擦除整机。
