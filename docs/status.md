# TICKEY hardware and compatibility

[![TICKEY in landscape orientation with its yellow faceplate and color display](tickey-display.webp)](https://www.eniacelec.com/products/tickey)

[TICKEY](https://www.eniacelec.com/products/tickey) uses an ESP32-S3 and a
3.7-inch color e-paper panel. The SDK rotates the native 720 × 480 image
into a 480 × 720 portrait canvas. Select 8 MB boot flash and octal PSRAM
when compiling for the board. Optional external NAND is a separate volume.

## Toolchains

| Build path | Reference version | Panel archive |
| --- | --- | --- |
| ESP-IDF | 5.4.4 | [5.4 manifest](https://github.com/ENIAC-Tech/tickey-sdk/blob/master/lib/esp32s3/idf-5.4/manifest.json) |
| ESP-IDF | 6.0.1 | [6.0 manifest](https://github.com/ENIAC-Tech/tickey-sdk/blob/master/lib/esp32s3/idf-6.0/manifest.json) |
| Arduino ESP32 | 3.2.1 | [5.4 Arduino manifest](https://github.com/ENIAC-Tech/tickey-sdk/blob/master/lib/esp32s3/idf-5.4-arduino/manifest.json) |
| PlatformIO | 6.2.0 with pioarduino 54.03.21 | [5.4 Arduino manifest](https://github.com/ENIAC-Tech/tickey-sdk/blob/master/lib/esp32s3/idf-5.4-arduino/manifest.json) |

The Arduino and PlatformIO packages use a separate panel archive built with
FreeRTOS tracing enabled. The packaging script selects it automatically.
Using the native ESP-IDF archive with these toolchains causes
`Tickey.screen.begin()` to return `ESP_ERR_NOT_SUPPORTED`.

The SDK supports timer wake. Button wake, NFC wake and shipping shutdown
are outside the high-level API. External NAND is optional. The default
initialization path never formats it.


See the [build instructions](../README.md) and [external storage guide](external-flash.md).
