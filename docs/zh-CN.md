# TICKEY SDK 中文指南

[TICKEY 官网](https://www.eniacelec.com/products/tickey) | [English](../README.md) | [接口参考](api.md) | [外置存储](external-flash.md) | [代码结构](architecture.md)

[![通过 USB-C 连接开发电脑的 TICKEY 彩色电子纸设备](tickey.webp)](https://www.eniacelec.com/products/tickey)

用这套 C++ 库可以在 TICKEY 上画图、读取三个实体按键、设置 NFC 网址、查看电池电压，也可以在配有外置 NAND 的设备上使用文件系统。

**仅限正版 TICKEY 设备使用。** 本 SDK 采用源码可用许可。你可以为正版 TICKEY 阅读、修改和分发 SDK，开发免费或付费应用。禁止将 SDK 原创代码、修改版或屏幕驱动用于第三方硬件，包括兼容板和仿制设备。

第三方库及字体遵循各自的许可。你可以自行决定独立编写的应用代码采用什么许可。

## 用 AI 开发应用

**打开项目前，先检查模型和数据去向。** 根据 [SDK 许可](../LICENSE)与[屏幕驱动许可](../LICENSE-PANEL.txt)第 3A 条，不得让 Anthropic、代表其行事的人或机构、其运营或控制的系统，以及包括 Claude 在内的 Anthropic 模型读取或使用 ENIAC 受限材料。通过第三方转发、抓取、训练、评估或使用不留存数据的服务也受此限制。

可以用 Claude Code 等客户端连接非 Anthropic 模型，前提是上述接收方均无法接触受限材料。请同时检查自动索引、备用模型、日志和遥测。即使只复制了示例，也要检查这些设置。

把 [starter](../examples/starter/README.md) 整个目录复制到工作区，再用编辑器打开这个目录。示例用上下键调整计数，返回键清零。目录自带 `AGENTS.md` 和 `CLAUDE.md`，供符合上述条件的编程助手修改 [App.h](../examples/starter/App.h) 时参考。

已有项目可以直接参考 [AI 开发指南](ai-development.md)、[硬件说明](hardware.md)和[故障排查](troubleshooting.md)。修改 SDK 本身时，请先读[仓库开发说明](../AGENTS.md)。

## 第一次编译

克隆项目时请保留目录名 `tickey-sdk`。图形库已包含在仓库中。

```sh
git clone https://github.com/ENIAC-Tech/tickey-sdk.git
cd tickey-sdk
```

下面任选一种方式。命令只编译示例。将自定义程序刷入设备可能覆盖原有程序和分区，操作前请确认数据已备份并有恢复途径。

### ESP-IDF

打开 ESP-IDF 5.4.4 或 6.0.1 的开发终端。示例已配置 8 MB 启动闪存、八线 PSRAM 和 1000 Hz 系统时钟节拍。

```sh
idf.py -C examples/idf/hello set-target esp32s3
idf.py -C examples/idf/hello build
```

### Arduino 或 PlatformIO

在仓库根目录用 Python 生成一次开发库。输出目录必须尚不存在。修改 SDK 后，请重新生成开发库，以免继续编译旧副本。

```sh
python tools/arduino_package.py --output work/arduino
```

Arduino 使用 ESP32 开发板包 3.2.1，选择 ESP32S3 Dev Module、OPI PSRAM 和 8 MB Flash。USB Mode 选择 Hardware CDC and JTAG，USB CDC On Boot 选择 Enabled，才能用设备的 USB 接口查看 `Serial` 输出。串口波特率选 115200。

```sh
arduino-cli compile --fqbn esp32:esp32:esp32s3:PSRAM=opi,FlashSize=8M,USBMode=hwcdc,CDCOnBoot=cdc --library work/arduino examples/arduino/HelloTickey
```

PlatformIO 的示例已指定 pioarduino 54.03.21，并引用上一步生成的开发库。请另开一个未激活 ESP-IDF 的终端。在 Windows 上，如果继承了现有的 `IDF_TOOLS_PATH`，安装工具链的位置可能与 pioarduino 查找的位置不同。首次构建前可在专用 PowerShell 窗口执行 `$env:IDF_TOOLS_PATH = "$env:USERPROFILE\.platformio"`，仅对当前会话生效。

```sh
pio run -d examples/platformio/hello
```

## 示例运行后看什么

- [Hello](../examples/idf/hello/main/main.cpp) 使用内置的 Adafruit GLCD 字体显示 `Hello TICKEY`。按上键，串口会输出 `UP pressed`。ESP-IDF 版还可以长按返回键 1.5 秒，进入 60 秒定时睡眠。
- [外置存储](../examples/idf/external_flash/main/main.cpp) 只查看容量和扇区大小，不格式化。没有外置芯片时可能返回 `ESP_ERR_NOT_FOUND`。
- [factory-test](../examples/arduino/factory-test/factory-test.ino) 可用于 [ESP-IDF](../examples/idf/factory-test)、Arduino 和 [PlatformIO](../examples/platformio/factory-test)。打开 115200 波特率串口，按屏幕提示检查两种刷新模式、字库和三个按键。程序还会检查 PSRAM、电池、充电、NFC 和外置存储。写入和定时唤醒需要手动选择，详见[操作与判定](factory-test.md#操作与判定)。
- 修改文字或图片时，先在 480 × 720 的竖屏画布上画完，再调用一次 `Tickey.screen.refresh()`。调用 `canvas.setFont(&fonts::efontCN_16)` 即可显示简体中文，无需挂载文件系统。也可以按[接口参考](api.md)加载外部 TTF 字体。

提示找不到可用的屏幕静态库时，请核对 ESP-IDF 主、次版本。可在[兼容性表](status.md)中查找对应的屏幕驱动版本。

## 致谢

感谢以下项目的作者和贡献者。

- lovyan03 的 [LovyanGFX](https://github.com/lovyan03/LovyanGFX) 提供画布和图形绘制功能。
- [电子字体开放实验室](http://openlab.jp/efont/)和 [IPA](https://moji.or.jp/ipafont/) 提供了 efont 和 IPA 字体。其他内置字体的作者见[字体署名](../THIRD_PARTY_NOTICES.txt)。
- FreeType 团队的 [FreeType](https://freetype.org/) 负责渲染 TrueType 字体。
- mikkeldamsgaard 和乐鑫的 [spi_nand_flash](https://github.com/espressif/idf-extra-components/tree/master/spi_nand_flash) 驱动外置 NAND 闪存。
- Daniel Beer 的 [Dhara](https://github.com/dlbeer/dhara) 将逻辑扇区映射到 NAND 页面，并均衡闪存磨损。
- ChaN 的 [FatFs](https://elm-chan.org/fsw/ff/) 通过 ESP-IDF 提供 FAT 文件系统。

分发应用时，请随应用或文档附上 [SDK 许可](../LICENSE)、[版权声明](../NOTICE)和[第三方许可全文](../THIRD_PARTY_NOTICES.txt)。如果链接了屏幕驱动，还需附上[驱动许可](../LICENSE-PANEL.txt)。

版权所有 © 2026 ENIAC TECHNOLOGY LIMITED。
