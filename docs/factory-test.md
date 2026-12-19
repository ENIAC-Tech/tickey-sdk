# TICKEY factory-test

Run the public SDK checks in one session. Use a genuine TICKEY test unit you can
reprogram. The example partition tables can overwrite factory and OTA data.
Back up all 8 MB of boot flash before flashing and verify the backup. Open the serial monitor
at 115200 baud. Reset to repeat.

## Build

Use the [supported toolchains](status.md). For Arduino or PlatformIO, first
assemble the library with `python tools/arduino_package.py --output work/arduino`
if building from a fresh checkout. Pick one command from the repository root.

```sh
idf.py -C examples/idf/factory-test build
arduino-cli compile --fqbn esp32:esp32:esp32s3:PSRAM=opi,FlashSize=8M,USBMode=hwcdc,CDCOnBoot=cdc,PartitionScheme=default_8MB --library work/arduino examples/arduino/factory-test
pio run -d examples/platformio/factory-test
```

In Arduino IDE, open **TICKEY > factory-test** under Examples. Select ESP32S3
Dev Module, 8 MB flash, the default 8 MB partition scheme and OPI PSRAM.
Select Hardware CDC and JTAG for USB Mode and enable USB CDC On Boot.

## Run

1. Startup samples 64 KiB of PSRAM, reads battery and charger status, checks
   the NFC UID and NDEF layout, and mounts optional NAND without formatting.
   Battery sampling can briefly pause charging. The test checks the original state.
   The battery check requires 3300 to 4300 mV. An out-of-range reading skips
   the optional charger toggle. The reading alone cannot identify the cause.
2. Inspect the border, Chinese text, fine lines and six bars. Quality shows
   black, blue, green, yellow, red and white. Fast reverses them. Press Up to
   accept, Down for a defect or Back to skip within 60 seconds per image.
   Put a valid `TEST.TTF` in the NAND root before boot to test TrueType loading.
   Check the glyphs visually on the Quality page.
3. Press and release all three keys in any order within 45 seconds.
4. On the optional page, Back or a 45 second timeout finishes. Down requests
   only a five second timer sleep. Hold Up for two seconds to run the writes
   below before sleeping. Keep power connected until the summary appears.

| Optional check | Behavior |
| --- | --- |
| Charge | If enabled, disable charging, read back the state, then restore and verify it. |
| NFC write | Only a formatted empty NDEF message qualifies. Write and verify the TICKEY URL, then clear and verify the empty message. Use a test tag with no other data. Keep RF readers away during the write. |
| File R/W | Create `/galleryfs/TKFTEST.TMP` exclusively, sync, reopen, compare and remove it. An existing file causes a failure and stays untouched. |
| Wake | After unmounting NAND, save results in RTC memory and verify the timer wake cause on reboot. A failed unmount prevents sleep. |

**PASS** requires all 17 checks. **PARTIAL** means some were skipped and none
failed. **FAIL** means at least one failed. Treat a missing wake as a failure.
NFC readback uses I2C. Check antenna range with a phone separately. Charger
state does not measure current.

## 操作与判定

请使用可以重新烧录的 TICKEY 测试机。默认分区可能覆盖出厂数据和 OTA 分区。烧录前请先备份并校验完整的 8 MB 启动闪存。串口波特率选 115200，复位后重新测试。

1. 启动时抽查 64 KiB PSRAM，读取电池、充电状态和 NFC，尝试挂载外置存储，不格式化。测电压时可能短暂停充，程序会检查充电开关是否恢复。电池检查要求读数在 3300 至 4300 mV 之间，超出范围会报错并跳过可选的充电开关测试。单凭读数无法判断原因。
2. 检查边框、中文、细线和色条。高清模式从左到右为黑、蓝、绿、黄、红、白，快速模式顺序相反。每页 60 秒内，按上键确认正常，下键标记异常，返回键跳过。可在外置存储根目录放入有效的 `TEST.TTF`。TTF 项只判断加载结果，字形需要在高清页目视确认。
3. 在 45 秒内按下并松开三个按键，顺序不限。
4. 选项页按返回键或等待 45 秒结束，按下键只测定时唤醒。长按上键 2 秒才会先执行写入检查。请保持供电，等待 5 秒休眠和唤醒后的汇总页。

写入检查会短暂关闭原本已启用的充电开关，再恢复并回读。NFC 只在已格式化且 NDEF 消息为空时写入官网地址，读回比对后清空并复查。请只用没有其他数据的测试标签，期间移开手机。外置存储临时文件 `/galleryfs/TKFTEST.TMP` 读写比对后会删除，如有同名文件则报错并保留原文件。卸载失败时不会休眠。

17 项全部通过才显示 **PASS**。有跳过且无失败时显示 **PARTIAL**，任一项失败显示 **FAIL**。若休眠后始终未唤醒，按失败处理。NFC 使用板内接口回读，手机感应距离和实际充电电流需要单独测量。
