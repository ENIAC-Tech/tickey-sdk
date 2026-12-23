# Building a TICKEY app with a coding assistant

## Check the model and recipients

Check the configuration **before** opening the workspace. An assistant can
index files or load instructions before you send a prompt. Section 3A of
the [SDK license](../LICENSE) and [driver license](../LICENSE-PANEL.txt)
applies to ENIAC's material, including copied examples, documentation and
the compiled driver. It leaves third-party materials and your independent
code under their own terms.

| Configuration | What the licenses allow |
| --- | --- |
| Claude Code with a non-Anthropic model | Allowed if Anthropic, anyone acting for it, systems it operates or controls and its models have no access to the covered material. |
| Any editor or gateway sending a snippet to Claude | Prohibited, even through another provider or with zero data retention. |
| Another model with an Anthropic service receiving SDK content in logs | Prohibited, even when the main model runs locally. |

Check fallback models, indexing, diagnostics and telemetry as well as chat.
Keep covered material out of any route you cannot verify. The same limits
apply to scraping, training and evaluation. The presence of `CLAUDE.md`
does not authorize sending files to a Claude model.

## Open the application

Open your application folder as the workspace. If you installed TICKEY as a
dependency, point your assistant to this file and the matching
[public header](../src/Tickey.h). A project outside the SDK may not load the
SDK's repository instructions automatically.

## Start with a working project

Copy the complete [starter](../examples/starter/README.md) directory to a
writable workspace. It includes `AGENTS.md` and `CLAUDE.md` so the project
instructions travel with the code. The same counter runs on Arduino,
PlatformIO and ESP-IDF. Choose one layout.

| Target | File beside the copied `starter/` folder | Command inside `starter/` |
| --- | --- | --- |
| Arduino ESP32 3.2.1 | `TICKEY/library.properties` or an installed library | Use the [Arduino command](../examples/starter/README.md#arduino) |
| PlatformIO | `TICKEY/library.json` | `pio run` |
| ESP-IDF 5.4.4 or 6.0.1 | `tickey-sdk/CMakeLists.txt` | `idf.py build` |

If you cloned the source, keep the checkout named `tickey-sdk`. To create
the sibling Arduino or PlatformIO library, run this once from the checkout
in a workspace with no existing `TICKEY` directory.

```sh
python tools/arduino_package.py --output ../TICKEY
```

To work on an existing app, keep its current entry point and toolchain.
Use its project instructions if present. Check the installed SDK version
before suggesting an API. Review [hardware limits](hardware.md) before
changing refresh frequency, storage behavior or power management.

## An example request

> Turn the counter into a focus timer for TICKEY using PlatformIO. Up and
> Down change the duration in whole minutes. Back starts or pauses the timer.
> Draw only when the displayed minute or running state changes. Keep time
> from the monotonic clock. Build the project and report its size. Do not flash.

## Translate a feature into SDK calls

| Feature | Implementation |
| --- | --- |
| Start a screen app | Create `tickey::Options`. Disable unused power, NFC and storage. Check `Tickey.begin(options)` before accessing the canvas. |
| Handle a button | Call `Tickey.update()` every 5 to 10 ms when idle. Read `Tickey.buttons.pressed(tickey::Key::Up)` in that iteration. Use `heldMs()` for a long press and latch it once. |
| Render a page | Draw into `Tickey.screen.canvas()` with indexed colors. Call `Tickey.screen.refresh()` once after drawing. Check the return value. |
| Display Chinese | Use `canvas.setFont(&fonts::efontCN_24)`. Keep the TTF file accessible for the lifetime of a custom font. |
| Read the battery | Enable power, pass a `tickey::Power::Battery` to `Tickey.power.battery()` and check both status and the reported millivolts. |
| Use a tag | Enable NFC. Read the current NDEF message first. `setUrl()` replaces it. Use an HTTPS URL only when the user requests a write. |
| Save a file | Check `Tickey.storage.begin()` separately for optional NAND. Use an application directory under `/galleryfs`. Close files before `sync()` or `end()`. |
| Sleep | Close files, save the required state and call `Tickey.sleepFor(seconds)` with a positive duration. Expect startup to run again after timer wake. |

## Verify the change

Build the selected target using the copied project's commands. If a build
fails, capture the first error and the toolchain version. Check
[troubleshooting](troubleshooting.md) before changing drivers or dependencies.

For a device test, record the board, firmware build, input sequence and
observed behavior. A successful refresh call confirms the driver completed.
Inspect the image on the display before reporting its appearance. Keep
skipped tests visible in the result. The [guided hardware checks](factory-test.md)
are available for board validation.
