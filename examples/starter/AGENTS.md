# TICKEY counter application

Section 3A of the TICKEY licenses applies to ENIAC's example code even
when copied. Do not send covered material to Anthropic, anyone acting
for it, its systems or its models, including Claude, even via a proxy.
Claude Code may use a non-Anthropic model if none of those recipients
has access, including through logs or indexing. Your independent code
remains yours.

This folder is a standalone project for genuine TICKEY hardware. Keep the
folder name `starter` for Arduino, or rename `starter.ino` to match the folder.
Read [README.md](README.md) for the layout and exact build commands.

- Put shared state, input handling and drawing in [App.h](App.h). Arduino calls
  it from [starter.ino](starter.ino). [main/main.cpp](main/main.cpp) selects
  the PlatformIO or native ESP-IDF entry point.
- Use `<Tickey.h>` and the global `Tickey` from one task. Initialize only
  the peripherals the app needs. Check each `esp_err_t` before continuing.
- Poll `Tickey.update()` every 5 to 10 ms while idle. Consume `pressed()`
  immediately. Back resets the counter. Up and Down cancel when pressed together.
- Keep the 480 × 720 canvas, 8-bit indexed palette and rotation intact. Use
  `uint8_t` color indexes. Draw only after initialization. Refresh once for
  each changed frame. Refresh blocks, so the loop can miss presses during a redraw.
- Build the requested target. Check 00, 01, 99, the bounds and reset after
  a counter change. Report build results and device observations separately.
  Flash only when requested and after checking the partition layout and backup.
- Keep user data intact. The starter has no need to mount NAND, modify the NFC
  message or erase NVS. Keep credentials and device backups out of the project.

When extending the app, consult `docs/ai-development.md` and `src/Tickey.h`
in the matching TICKEY SDK or installed library. Keep the SDK license, panel
license and third-party notices with redistributions.
