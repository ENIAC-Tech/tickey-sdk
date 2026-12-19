# TICKEY troubleshooting

Start with the exact failing call and the result from `esp_err_to_name(error)`.
Record the SDK revision, framework version and the first failing step.

## Build and upload

| Symptom | Check |
| --- | --- |
| ESP-IDF cannot find the component | Keep the checkout named `tickey-sdk`. The copied [starter](../examples/starter/README.md) expects a sibling component directory. Check for an extra directory level after extracting an archive. |
| Arduino or PlatformIO cannot find `Tickey.h` | Check the library root for `src/Tickey.h`, `library.properties` and `library.json`. When building from source, [generate the library](ai-development.md#start-with-a-working-project) first. |
| Local SDK changes have no effect | Check which library path appears in the compile log. Generate a fresh package in a new directory and point the project at that copy. |
| PlatformIO cannot find the Xtensa compiler on Windows | Use a terminal outside ESP-IDF. For pioarduino 54.03.21, set `$env:IDF_TOOLS_PATH = "$env:USERPROFILE\.platformio"` for that PowerShell session before installing the platform. |
| Application exceeds its partition | Check the application partition size as well as total flash. For factory-test use its [documented settings](factory-test.md#build). Changing the layout on a device can overwrite data. |
| Boot messages appear but Arduino `Serial` is silent | Use Hardware CDC and JTAG with USB CDC On Boot enabled. Open the correct port at 115200 baud. Reopen it after a USB reconnect. |

## Runtime

| Symptom | Check |
| --- | --- |
| `Tickey.begin()` fails | Log the first error. Enable only the peripherals you need. Probe optional storage separately. Preserve NVS and the persistent panel fault state. |
| `screen.begin()` returns `ESP_ERR_NOT_SUPPORTED` | Check the [archive for the selected framework](status.md). Arduino and native ESP-IDF can have different FreeRTOS object sizes. Regenerate the library if an archive was copied manually. |
| `screen.refresh()` returns `ESP_ERR_INVALID_SIZE` | Verify the buffer exists, dimensions are 480 × 720 and the depth is `lgfx::color_depth_t::palette_8bit`. The depth includes a palette flag. |
| Text disappears or colors are unexpected | Use [palette indexes](hardware.md#display-budget) such as `uint8_t{3}` for black. Check font coverage and bounds before refreshing. |
| Fast refresh runs out of memory | Verify octal PSRAM and leave room for the extra 345,600-byte frame. Release unused buffers before retrying. |
| An image stalls or the board restarts | Save the serial log from before the refresh through boot. Note the refresh mode, elapsed time and reset cause. Stop repeated refresh attempts while diagnosing the fault. |
| Button events disappear | Poll during idle time. A second `update()` clears the previous edges. Wait for each blocking refresh to finish before testing the next press. |
| NAND reports `ESP_ERR_NOT_FOUND` | The optional chip may be absent or unresponsive. Continue without it when possible. Other mount errors need investigation. Never format as an automatic fallback. |
| Battery voltage looks implausible | Record raw millivolts, external power and charger status. A successful read only confirms sampling. Refer to the [factory-test limits](factory-test.md#run). |

See [external storage](external-flash.md) for filesystem ownership and
[hardware checks](factory-test.md) for the manual test sequence.
