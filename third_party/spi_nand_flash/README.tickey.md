# SPI NAND flash driver

This driver is based on [Espressif spi_nand_flash 1.0.3](https://github.com/espressif/idf-extra-components/tree/b83caa175f472f26b05148a5f56a0f4283e36ec6/spi_nand_flash).
The upstream notices and [Apache 2.0 license](LICENSE) are retained.
The diagnostic API in `src/nand_diag_api.c` carries its own Unlicense or
CC0 designation. [Dhara](../dhara/LICENSE) is distributed separately under ISC.

ENIAC added support for extended NAND IDs and three-byte cache addresses,
adapted device detection, cached Dhara metadata and pages, and updated error
propagation and resource cleanup. The affected files identify these changes
in their headers.

Arduino and PlatformIO build the legacy backend from `sources.json`.
ESP-IDF 6 also supports the block-device backend.
