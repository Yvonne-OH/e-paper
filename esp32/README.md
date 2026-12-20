# ESP32-C3 SuperMini · 21VOC USB monitor & UART bridge

> **当前使用 [PaperNode 休眠固件与配置说明](PaperLink.md)**。下文仅适用于旧的 USB 连续监测程序。

R5、R6 已焊，R4、R7 留空。两板共地。UART1 以 9600 8N1 接收并转发，USB 独立输出调试信息。

| 线路 | 连接 | 用途 |
| --- | --- | --- |
| VOC_TX | 21VOC TX → GPIO0 | 接收传感器帧 |
| VOC_RX | 21VOC RX ← GPIO1 | GPIO1 保持高阻 |
| H1.2 | ESP GPIO5 → R6 → nRF P0.26 | 转发通过校验的 12 字节原始帧 |
| H1.1 | ESP GPIO4 ← R5 ← nRF P0.25 | 预留回线，ESP 保持输入。当前 nRF 端上拉输入，未启用 UART TX |

ESP 重新上电后自动转发。nRF 需要开启 Air quality。不要把模块 TX 再直接并到 P0.26。GPIO2 开漏拉低开启 Q1，释放后由 R9 上拉。请保持 R10 空焊、H7 不短接，否则会绕过电源控制。

上电自动采集，每个通过校验的帧输出一行，每 5 秒输出状态。使用 USB Serial/JTAG，波特率 115200。双击 Monitor.command 或在项目根目录执行以下命令。端口变化时请替换最后一个参数。

```sh
esp32/Monitor.command /dev/cu.usbmodem1301
```

输入 0 释放电源开关并关闭 UART，1 开启，r 切换有效帧十六进制显示，? 查看状态。退出串口监视器不会关闭模块。当前版本用于调试，尚未启用定时采样或深睡。数值为模块原始报告，不作校准。

## 本机重编译

在工程根目录使用 Arduino ESP32 3.3.12，共用 GUI/Voc21.h 帧解析器。

```sh
D="$HOME/.local/share/arduino-cli"
F=esp32:esp32:esp32c3:CDCOnBoot=cdc
arduino-cli --config-file "$D/arduino-cli.yaml" compile -b "$F" --build-path "$PWD/.build/c3" --build-property "compiler.cpp.extra_flags=-I$PWD/GUI" esp32/VocMonitor
```

## 开关测试与曲线

诊断指令 d 释放 GPIO2，同时保持 UART 监听并关闭 GPIO0 内部上下拉。普通指令 0 仍会关闭 UART。开关测试可判断是否停发有效帧，无法测量供电电压或漏电流。

关闭串口监视器，在工程根目录运行 `python3 esp32/capture.py /dev/cu.usbmodem1301`。测试会切换三次传感器电源，随后连续记录 120 秒，结束时保持供电。使用 `python3 esp32/report.py esp32/captures/时间戳目录` 生成离线互动报告。采样记录默认不提交。
