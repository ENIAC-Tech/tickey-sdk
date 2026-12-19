# TICKEY hardware

[Device overview](status.md) | [Application guide](ai-development.md) | [Hardware checks](factory-test.md)

| Resource | Application behavior |
| --- | --- |
| ESP32-S3 | Select 8 MB boot flash and octal PSRAM. Use the 1000 Hz FreeRTOS tick for native IDF projects. |
| Color e-paper | Draw in portrait at 480 × 720. The driver scans a 720 × 480 buffer. Leave rotation, palette and color depth intact. |
| Buttons | Back is active low. Up and Down are active high. Use the logical events from `Tickey.buttons`. |
| Charger and battery | The charger shares I²C with the NFC tag. Sampling may pause charging for 200 ms before restoring it. Percentage is a voltage estimate. |
| ST25DV | The device acts as a tag. A phone can read its NDEF message. The SDK cannot scan other tags. |
| Optional NAND | This chip is separate from the boot flash. Mount at `/galleryfs` only when needed. See [external flash](external-flash.md). |
| Sleep | `Tickey.sleepFor(seconds)` requests a timer wake. Close files first. Success restarts the application on wake. |

## Display budget

The indexed canvas uses 345,600 bytes. Fast refresh needs an additional
345,600 bytes of PSRAM while converting to the fast palette. Reserve space
for any font caches and application buffers as well.

Use palette indexes as `uint8_t` values. The following are examples from the
[quality palette](../src/ui/SpectraPalette.cpp).

| Black | White | Blue | Red | Green | Yellow |
| --- | --- | --- | --- | --- | --- |
| 3 | 11 | 24 | 39 | 51 | 60 |

Finish the frame in memory before calling `refresh()`. Both modes block the
calling task. A press that starts and ends during a refresh can be missed.
Update the display on meaningful state changes. For a timer, use a clock
to compute elapsed time and refresh only when the displayed value changes.

## Before flashing

Check the intended device and the partition table against what is installed.
An example layout can overwrite factory data or OTA slots. Back up all 8 MB
of boot flash and verify the backup before changing the layout. The boot flash
backup does not contain the external NAND or NFC message. Keep device backups
private. Never use a full device dump as an application release.
