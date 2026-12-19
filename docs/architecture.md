# Architecture and contribution guide

Applications include [Tickey.h](../src/Tickey.h) and use the global `Tickey`
instance from one task. The device owns the peripherals for the life of the
program. Driver types appear in some public signatures, but applications
should start with the device methods.

## Where changes belong

| Responsibility | Start here | What to preserve |
| --- | --- | --- |
| Startup and deep sleep | [Tickey.cpp](../src/Tickey.cpp) | Check the persistent fault state first. Sync a mounted volume before sleeping. |
| Button polling | [Buttons.cpp](../src/Buttons.cpp) | Back is active low. Each update replaces the previous edge flags. |
| Display | [Screen.cpp](../src/Screen.cpp), [palette](../src/ui/SpectraPalette.cpp) | Keep the canvas in the quality palette. Convert a temporary copy for fast refresh. |
| Fonts | [FreeType adapter](../src/gfx/lovyangfx_ttf_font.hpp) | Include the adapter before LovyanGFX wherever fonts are instantiated. |
| NFC | [Nfc.cpp](../src/nfc/Nfc.cpp), [URI encoder](../src/nfc/NdefUriBuilder.cpp) | Keep record encoding separate from the ST25DV I²C transactions. |
| Charging and battery | [Power.cpp](../src/power/Power.cpp), [Battery.cpp](../src/power/Battery.cpp) | Restore charging after sampling, including on ADC errors. |
| Storage | [ExternalFlash.cpp](../src/storage/ExternalFlash.cpp), [NandBackend.cpp](../src/storage/NandBackend.cpp) | Keep the mount policy separate from IDF-specific sector access. Never format by default. |

### Initialization

`Tickey.begin(options)` initializes NVS and the fault state, then buttons,
power, NFC, storage and screen, skipping disabled peripherals. The charger
and NFC tag share I²C port 0. The display is last, so failure in an earlier
step does not start a refresh. Check the first error returned. Initialization
does not roll back modules that have already started.

### Display boundary

The SDK presents a 480 × 720 portrait sprite backed by a 720 × 480 indexed
buffer in PSRAM. [panel.h](../src/tickey/panel.h) defines the C ABI to the
separately distributed archive. The configuration includes the ABI version,
IDF version, tick rate and semaphore size. [FaultState.cpp](../src/FaultState.cpp)
owns the fault callbacks. Preserve the persistent fault flag on NVS errors.
Never erase NVS in an example to make initialization succeed.

### Build paths

ESP-IDF uses [CMakeLists.txt](https://github.com/ENIAC-Tech/tickey-sdk/blob/master/CMakeLists.txt) and the [bundled LovyanGFX sources](https://github.com/ENIAC-Tech/tickey-sdk/blob/master/third_party/lgfx/UPSTREAM.md). Arduino and PlatformIO compile the generated library recursively.
When adding a source file under `src/`, update the IDF source list and
regenerate the Arduino package. Keep vendor changes separate from SDK code.

## Local checks

Run from the repository root. Use Python 3.12
with pytest, CMake and a C++17 host compiler. These tests do not connect to a board.

```sh
python -m pytest tests -q
cmake -S tests -B work/host
cmake --build work/host --config Release
ctest --test-dir work/host -C Release --output-on-failure
```

The host tests cover button transitions, battery percentage, palette mapping
and both NAND backends. Python tests exercise package boundaries. Use the
[example builds](../README.md) for real ESP32-S3 compiler and linker checks.
