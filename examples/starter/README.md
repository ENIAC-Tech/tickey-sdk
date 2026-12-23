# TICKEY counter

Before opening this example in a coding assistant, check the model and
data routing described in [AGENTS.md](AGENTS.md). Copying the folder
does not change the license on ENIAC's example code.

Copy this entire folder into a workspace. Keep [App.h](App.h), both entry
points, the build files and the [project instructions](AGENTS.md) together.
Pick one of the following layouts. Run commands from the copied `starter` folder.

## Arduino

Install the TICKEY Arduino ZIP or place its extracted `TICKEY` directory
beside `starter`. Use Arduino ESP32 3.2.1, ESP32S3 Dev Module, 8 MB flash,
OPI PSRAM, Hardware CDC and JTAG, and USB CDC On Boot enabled. Open
`starter.ino` in the IDE. For a sibling library the CLI command is

```sh
arduino-cli compile --fqbn esp32:esp32:esp32s3:PSRAM=opi,FlashSize=8M,USBMode=hwcdc,CDCOnBoot=cdc --library ../TICKEY .
```

Omit `--library ../TICKEY` if the library is installed in the Arduino sketchbook.

## PlatformIO

Extract the PlatformIO package to `../TICKEY` so `../TICKEY/library.json`
exists. A generated Arduino library also works. The project links that
directory and pins pioarduino 54.03.21.

```sh
pio run
```

## ESP-IDF

Place the source checkout or extracted ESP-IDF component in `../tickey-sdk`.
Use an exported ESP-IDF 5.4.4 or 6.0.1 environment.

```sh
idf.py set-target esp32s3
idf.py build
```

To use another SDK location, pass `-DTICKEY_SDK_PATH=/absolute/path/to/tickey-sdk`
to `idf.py` when configuring the project. The Arduino ZIP contains only the
Arduino build of the SDK. Use the ESP-IDF component for a native build.

## Check the counter

These commands build locally. Flashing can replace factory data and the
partition table. Use a test unit with a verified full boot flash backup.
For an authorized device test, open the serial monitor at 115200 baud.
Wait for each refresh to finish before pressing the next button.

| Action | Expected result |
| --- | --- |
| Start | The screen shows Counter and 00. |
| Press Down at 00 | The value stays at 00 without a refresh. |
| Press Up, then Down | The display shows 01, then 00. |
| Press Up at 99 | The value stays at 99 without a refresh. |
| Press Back | A nonzero counter returns to 00. |

The first frame uses quality refresh. Subsequent changes use fast refresh.
The counter lives in RAM. Restarting the application resets it.
