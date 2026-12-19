# LovyanGFX

Source: [LovyanGFX at c14105d8a0f8b431e4fdb0b7d0757d5100ca2159](https://github.com/lovyan03/LovyanGFX/tree/c14105d8a0f8b431e4fdb0b7d0757d5100ca2159).

This source subset is maintained for TICKEY SDK on ESP32-S3 with ESP-IDF and Arduino. It includes drawing, sprites, image decoders, font rendering and the ESP32-S3 platform support. Board detection, other platform backends, examples and model-specific panel and touch drivers were omitted.

The complete [font collection](src/lgfx/Fonts) and its original registrations come from the same revision. This includes GLCD, the numbered bitmap fonts, GFX FreeFonts, efont, IPA, LVGL and custom faces. TICKEY adds a separate FreeType loader for application-provided fonts.

The upstream notices are in [license.txt](license.txt) and the individual font directories.
