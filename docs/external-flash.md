# External SPI NAND

`Tickey.storage.begin()` mounts the board NAND at `/galleryfs`. Call
`Tickey.begin()` first to initialize NVS. Storage is opt-in: `Options.storage`
defaults to false. With it enabled, an absent chip makes `Tickey.begin()` return
`ESP_ERR_NOT_FOUND`; applications supporting older boards can call storage.begin
separately and handle that result.

Use standard `fopen`/`fread`/`fwrite`/`fclose` with absolute paths. Create your own
project directory; preserve `/galleryfs/gallery` and the official firmware files.
`Tickey.screen.font("/galleryfs/my-project/font.ttf", 24)` uses the same font cache
and antialiasing path. `info()` reports usable capacity, sector size and JEDEC ID.

Close all files before `sync()`, `end()` or `sleepFor()`. Sync flushes the Dhara
journal, not application stdio buffers. `sleepFor()` syncs mounted storage and
returns on failure instead of sleeping. Failed `end()` keeps the volume mounted
for retry. Lifecycle operations are single-owner/task; do not concurrently mount
another SPI3/FAT driver on this device. Deep sleep requires a fresh mount on wake.

No automatic formatting or gallery migration occurs. On a known blank device,
explicitly use `tickey::ExternalFlash::Options options; options.formatIfEmpty=true;`
then `Tickey.storage.begin(options)`. Only FR_NO_FILESYSTEM can reach formatting;
I/O errors and the persistent `gallery_flash/formatted` guard prevent it. A missing
filesystem can also mean damaged data: do not opt in for a device containing files.
Formatting intent is persisted before writing; a power interruption or failed
format requires deliberate recovery outside this API, not an automatic retry.

The NAND uses SPI3 with CS10/SCK12/MOSI11/MISO13, HOLD9/WP14,
32 MHz SIO. Dhara provides bad-block management and wear leveling (GC factor 45). FAT uses 4096-byte clusters.
This is SPI NAND support, not a general external NOR driver.

IDF: enable `CONFIG_FATFS_SECTOR_4096=y`; IDF6 uses the block-device backend via
`CONFIG_NAND_FLASH_ENABLE_BDL=y`. Arduino ESP32 3.2.1 uses its legacy backend and
precompiled FAT configuration. A build whose FAT sector range cannot represent
the device returns `ESP_ERR_NOT_SUPPORTED`, without formatting it.

Errors: `ESP_ERR_NOT_FOUND` means the JEDEC probe found no chip;
`ESP_ERR_NOT_SUPPORTED` means an unrecognized chip or incompatible FAT geometry.
Mount/I/O failures are returned to the caller rather than falling back silently to
internal flash. An unmounted volume returns `ESP_ERR_INVALID_STATE` from info/sync.

Examples: `examples/idf/external_flash`, `examples/arduino/ExternalFlash`, and
`examples/platformio/external_flash`. They inspect capacity without changing files.
See [NOTICE](../NOTICE) for the SPI NAND and Dhara licenses.
