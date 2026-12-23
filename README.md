# TICKEY SDK

[Official website](https://www.eniacelec.com/products/tickey) | [中文指南](docs/zh-CN.md) | [API 参考](docs/api.md) | [Hardware and compatibility](docs/status.md) | [Architecture](docs/architecture.md)

[![A TICKEY color e-paper display connected by USB-C on a developer’s workbench](docs/tickey.webp)](https://www.eniacelec.com/products/tickey)

Build C++ applications for the [TICKEY](https://www.eniacelec.com/products/tickey)
color e-paper display. Draw on a 480 × 720 portrait canvas, handle three buttons,
share an NFC link, read battery voltage and store files on devices with external NAND.

**For genuine TICKEY devices only.** This SDK is source-available. You can
inspect, modify and redistribute it for TICKEY projects, including commercial
applications. The hardware limit also covers modified copies and the display
driver. Third-party libraries and fonts keep their own licenses. You choose
the terms for your independent application code.

**Before opening the project in a coding assistant**, check the model and
where the tool sends files. Under Section 3A of the [SDK license](LICENSE)
and [driver license](LICENSE-PANEL.txt), do not give Anthropic, its
representatives, its systems or its models (including Claude) access to
ENIAC's covered material, even through another provider. You can use
Claude Code with a non-Anthropic model if no excluded recipient can access
that material. See the [configuration examples](docs/ai-development.md#check-the-model-and-recipients).

## Start an application

Copy [examples/starter](examples/starter/README.md) to build a two-digit
counter with Arduino, PlatformIO or ESP-IDF. The folder includes instructions
for coding assistants that stay with the project when you copy it.

[AI development guide](docs/ai-development.md) | [Hardware](docs/hardware.md) | [Troubleshooting](docs/troubleshooting.md) | [SDK contributor instructions](AGENTS.md)

## First build

Keep the folder name `tickey-sdk` because the ESP-IDF examples use it as
the component name. All required graphics sources are included.

```sh
git clone https://github.com/ENIAC-Tech/tickey-sdk.git
cd tickey-sdk
```

All commands below run from the repository root and only build the examples.
Flashing a custom project can replace the software and partition layout on your device.

### ESP-IDF

Use an exported ESP-IDF **5.4.4** or **6.0.1** environment. The example
defaults select ESP32-S3, 8 MB boot flash, octal PSRAM and a 1000 Hz tick.

```sh
idf.py -C examples/idf/hello set-target esp32s3
idf.py -C examples/idf/hello build
```

### Arduino and PlatformIO

First generate the library once with Python 3. The output directory must be new.
The script bundles the pinned dependencies and the IDF 5.4 panel archive.

```sh
python tools/arduino_package.py --output work/arduino
```

For **Arduino ESP32 3.2.1**, use ESP32S3 Dev Module with OPI PSRAM and 8 MB flash.
Set USB Mode to Hardware CDC and JTAG and enable USB CDC On Boot so
`Serial` uses the USB connector. Open the monitor at 115200 baud.

```sh
arduino-cli compile --fqbn esp32:esp32:esp32s3:PSRAM=opi,FlashSize=8M,USBMode=hwcdc,CDCOnBoot=cdc --library work/arduino examples/arduino/HelloTickey
```

For **PlatformIO**, the example pins pioarduino 54.03.21 and links the same directory.
Open a fresh terminal outside the ESP-IDF environment. On Windows, an inherited
`IDF_TOOLS_PATH` can put the compiler in a different directory from the one
pioarduino searches. In a dedicated PowerShell session you can set
`$env:IDF_TOOLS_PATH = "$env:USERPROFILE\.platformio"` before the first build.

```sh
pio run -d examples/platformio/hello
```

## What to try

| Example | ESP-IDF | Arduino | PlatformIO |
| --- | --- | --- | --- |
| Display text and log Up presses | [hello](examples/idf/hello/main/main.cpp) | [HelloTickey](examples/arduino/HelloTickey/HelloTickey.ino) | [hello](examples/platformio/hello) |
| Inspect external NAND without formatting | [external_flash](examples/idf/external_flash/main/main.cpp) | [ExternalFlash](examples/arduino/ExternalFlash/ExternalFlash.ino) | [external_flash](examples/platformio/external_flash) |
| [Run the guided hardware checks](docs/factory-test.md) | [factory-test](examples/idf/factory-test) | [factory-test](examples/arduino/factory-test/factory-test.ino) | [factory-test](examples/platformio/factory-test) |

Hello uses the Adafruit GLCD font (Font0). Use
`canvas.setFont(&fonts::efontCN_16)` for built-in Simplified Chinese or
`Tickey.screen.font()` to load a TrueType file from a mounted filesystem.
The ESP-IDF version also sleeps for 60 seconds
when you hold Back for 1.5 seconds. To change the message, draw into the
portrait canvas after `Tickey.begin(options)` succeeds, then refresh once.

```cpp
auto& canvas = Tickey.screen.canvas();
canvas.setCursor(24, 32);
canvas.setTextColor(uint8_t{3});  // Black in the TICKEY palette.
canvas.print("Hello TICKEY");
return Tickey.screen.refresh();  // Return esp_err_t to the caller.
```

- [Public header](src/Tickey.h) covers options, return values and task ownership.
- [Storage guide](docs/external-flash.md) covers mounting, file access and the formatting guard.
- [Architecture and tests](docs/architecture.md) explains the driver boundaries and local checks.

## Acknowledgments

Thanks to the authors and contributors of the libraries behind TICKEY.

- [LovyanGFX](https://github.com/lovyan03/LovyanGFX) by lovyan03 provides the drawing canvas and graphics primitives.
- [The Electronic Font Open Laboratory](http://openlab.jp/efont/) and [IPA](https://moji.or.jp/ipafont/) provide the efont and IPA typefaces. See [font credits](THIRD_PARTY_NOTICES.txt) for the other bundled fonts.
- [FreeType](https://freetype.org/) by the FreeType Project renders TrueType fonts.
- [spi_nand_flash](https://github.com/espressif/idf-extra-components/tree/master/spi_nand_flash) by mikkeldamsgaard and Espressif drives the external NAND flash.
- [Dhara](https://github.com/dlbeer/dhara) by Daniel Beer maps logical sectors to NAND pages and balances wear.
- [FatFs](https://elm-chan.org/fsw/ff/) by ChaN provides the FAT filesystem through ESP-IDF.

When distributing an application, include the [SDK license](LICENSE), the
[driver license](LICENSE-PANEL.txt) if linked, [copyright notices](NOTICE)
and [third-party license texts](THIRD_PARTY_NOTICES.txt) with the application
or its documentation.

Copyright © 2026 ENIAC TECHNOLOGY LIMITED.
