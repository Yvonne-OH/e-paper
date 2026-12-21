# Paper 蓝牙固件升级

[English](firmware.en.md) · **简体中文** · [返回项目首页](../README.zh-CN.md)

用桌面 Chrome 或 Edge 打开 [控制页](../html/index.html)，展开 **Bluetooth firmware update**。保持两块板外接供电，关闭其他正在连接设备的程序。选择文件时网页只在本地解析，不上传。传输结束后重新连接并点 **Request readings** 确认启动和串口通信。

| 目标 | 文件 | 首次使用条件 |
| --- | --- | --- |
| nRF52811 显示板 | 已签名的应用 ZIP | 已安装匹配的 Nordic Secure DFU 和 S112 7.3.0 |
| ESP32-C3 联网板 | 设备专属的 `PaperNode.ino.bin` | 旧版单槽板先通过 USB 迁移 |

**验证范围** · 下图展示本地文件校验。蓝牙传输在模拟设备上测试。首次 USB 迁移、无线刷写及回滚仍需实机验证。

## nRF52811 · Display

![签名 ZIP 已通过检查，下一步进入 Nordic DFU 模式](ink/dfu-display.png)


1. 使用已签名的 Nordic Secure DFU 应用 ZIP。页面检查压缩包、应用向量、长度、SHA-256、S112 版本和签名。仅支持当前板的公钥及应用区域 0x19000–0x25fff。不要选 HEX、整片备份或包含 SoftDevice 的升级包。
2. 在控制页上方连接 Paper，选择 ZIP，点 **Enter DFU mode**。重新加载新版页面后首次连接需从浏览器设备选择框重新授权 DFU 服务。
3. 等显示板切换到引导模式，点 **Select DFU & install**，在系统选择框选择对应的 DFU 设备。如果已经进入 DFU，可以直接进行此步。
4. 传输按引导程序返回的对象大小分块校验 CRC。中断后选择同一 ZIP 再次连接引导程序。单槽更新过程中旧应用可能已被擦除，无法启动或无法再次发现 DFU 时使用 J-Link 和原始备份恢复。保留原来的 DFU 引导程序与配置页布局。

生成本地应用包需要 Python cryptography 包和与该板引导程序相匹配的签名密钥。示例版本 27 高于本机备份中的 24。以后逐次增加，按目标板版本决定。不要公开私钥。上游示例密钥已公开，签名只能检查兼容性及完整性，不能证明来源可信。仅安装可信构建。新设备应使用独立签名密钥，并同步更新引导公钥和网页验证公钥。

```sh
make firmware
python3 tools/dfu_zip.py --version 27 --key /path/to/signing.pem
```

## ESP32-C3 · Network

![ESP32-C3 应用已通过本地检查，需先授权才能安装](ink/ota-network.png)

### 首次 USB 迁移

旧版单槽固件没有蓝牙升级接收器。首次安装须使用 USB。按 [PaperLink 编译说明](../esp32/PaperLink.md) 构建，保留同一台设备的 .build 密钥和配对卡。不要上传 BIN、NVS 或备份，固件含设备专属凭据。

首次迁移仅适用于本项目原有 4 MiB 布局，需 Python esptool 4.8.1。使用板子的实际串口名。若设备正在深睡，按住 BOOT，轻按 RESET 后松开 BOOT，进入下载模式。安装脚本会备份当前完整 Flash 并核对引导程序、旧分区、配置密钥、空白空间和新固件。遇到不匹配会停止。只写分区表与应用，不写 NVS、引导程序或 OTA 选择区。首次迁移过程不能断电，须保留 USB 恢复能力。

```sh
python3 tools/esp_ota_install.py --port /dev/cu.usbmodem1301 --install
```

```mermaid
flowchart LR
    A["旧版应用与 SPIFFS"] -->|USB 迁移| B["app0 运行"]
    B -->|蓝牙写入 app1| C["校验完整镜像"]
    C -->|通过| D["切换到 app1 启动"]
    C -->|传输中断| B
```

| 分区 | 地址 | 用途 |
| --- | --- | --- |
| NVS 与 OTA 选择区 | `0x9000–0xFFFF` | 保留配置与启动记录 |
| app0 | `0x10000–0x1FFFFF` | 第一个应用槽 |
| app1 | `0x200000–0x3EFFFF` | 第二个应用槽，使用原应用尾部空白区与 SPIFFS 区域 |
| Core dump | `0x3F0000–0x3FFFFF` | 保留故障记录区 |

每槽上限 **2,031,616 字节**，以项目中的 [partitions.csv](../esp32/PaperNode/partitions.csv) 为准。之后升级时，两个槽轮流承担运行和接收任务。

### 后续蓝牙升级

1. 连接 nRF，在 **ESP32-C3 · Network** 下选择本机的 **.build/bleota/PaperNode.ino.bin**。不能选择 merged.bin、bootloader.bin 或其他设备的固件。
2. 点击 **Authorize via Paper**，按提示完成蓝牙配对。通过 nRF 加密发送一次性会话密钥、目标标识、大小和固件摘要。授权有效期内 ESP32 会暂停 HomeKit、采集和天气。旧版只会拒绝指令。
3. 两分钟内点击 **Select ESP32 & install**，选择网页指定的 Paper-XXXX。固件直接通过 ESP32 的临时蓝牙服务传输。保持网页在前台，传输总时限 45 分钟。
4. 每 4096 字节用 AES-GCM 验证后写入非运行槽。检查 ESP 镜像和整包 SHA-256 后才提交启动槽。中断时等待 ESP32 重启，再从第一步重新授权并完整发送。首次启动验证配置可读和必要的 HomeKit 初始化，依赖已启用回滚的引导程序。蓝牙确认只代表传输和提交，不能代替重新连接后的功能测试。

## 遇到中断怎么办？

| 看到的现象 | 下一步 |
| --- | --- |
| nRF 传输中断 | 重新选择同一个签名 ZIP 并连接 DFU。应用和引导程序均不可用时，使用 J-Link 和原始备份恢复。 |
| ESP32 传输中断 | 等待设备重启，重新授权并完整发送同一份 BIN。 |
| 进度达到 100% | 重新连接，点击 **Request readings**，再同步时钟或日历。核对实屏、传感器读数和已开启的 HomeKit 服务。 |

## 离线测试

构建两份固件后，在有 Playwright 和 Edge 的环境执行以下命令。修改版本号时把实际 ZIP 路径作为第一个参数传入。

```sh
node tools/firmware_check.cjs .build/Paper-nRF52811-v27.zip .build/bleota/PaperNode.ino.bin
```
