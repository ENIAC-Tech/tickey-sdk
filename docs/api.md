# TICKEY SDK 接口参考

[入门](zh-CN.md) | [公开头文件](../src/Tickey.h) | [外置存储](external-flash.md)

## 初始化

```cpp
#include <Tickey.h>

esp_err_t startDisplay() {
    tickey::Options options;
    options.power = false;
    options.nfc = false;
    return Tickey.begin(options);
}
```

一个设备只使用一个全局 `Tickey`，从同一个任务调用。不要在中断中绘图、操作 NFC 或切换电源。先检查初始化返回值，失败后用 `esp_err_to_name(error)` 查看错误。初始化中途失败时，已启动的模块可能仍在运行。

| 选项 | 默认值 | 用途 |
| --- | --- | --- |
| `screen` | `true` | 创建画布并启动屏幕 |
| `nfc` | `true` | 初始化 ST25DV 标签 |
| `power` | `true` | 初始化充电管理和电池读取 |
| `storage` | `false` | 尝试挂载外置 NAND，不自动格式化 |

按键和 NVS 始终初始化。若设备不一定有外置存储，保留默认值，在初始化成功后单独调用 `Tickey.storage.begin()`。

## 按键和屏幕

每隔 5 至 10 毫秒调用一次 `Tickey.update()`。按键为 `tickey::Key::Back`、`Up` 和 `Down`，消抖时间为 25 毫秒。

| 调用 | 结果 |
| --- | --- |
| `Tickey.buttons.pressed(key)` 或 `released(key)` | 最近一次更新时产生的按下或松开事件。下一次更新会清除 |
| `Tickey.buttons.down(key)` | 当前是否按住 |
| `Tickey.buttons.heldMs(key)` | 消抖确认后的持续毫秒数。松开后为 0 |
| `Tickey.screen.canvas()` | 480 × 720 竖屏 LovyanGFX 画布，初始化成功后使用 |
| `Tickey.screen.refresh()` | 同步执行高质量刷新，返回 `esp_err_t` |
| `Tickey.screen.refresh(tickey::Refresh::Fast)` | 临时申请 345600 字节 PSRAM 转换颜色，保留原画布 |

画布底层是 720 × 480 的 8 位索引缓冲。请保留尺寸、旋转方向、色深和调色板。绘图只改变内存，完成后再刷新屏幕。

切换内置字体无需文件系统。可用 `fonts::efontCN_16`、`fonts::efontTW_16`、`fonts::efontJA_16` 和 `fonts::efontKR_16`。数字编号 2、4、6、7、8 分别选择同名字体，0、1、3、5 使用 Font0。

```cpp
auto& canvas = Tickey.screen.canvas();
canvas.setFont(&fonts::efontCN_24);
canvas.setCursor(24, 48);
canvas.print("你好，TICKEY");
```

需要自定义字体时，先挂载文件系统，再调用 `Tickey.screen.font("/galleryfs/my-project/font.ttf", 24)`。路径必须是绝对路径，字号范围为 1 至 256 像素。字体由应用提供，使用期间保持文件可访问。默认字形缓存为 32 KiB。可以用 `lgfx::TTFfont::cacheStats()` 查看命中情况，用 `setCacheLimits(bytes, entries)` 调整字形字节数和度量条目上限。

## NFC、电源和存储

- `Tickey.nfc.setUrl("https://example.com")` 覆盖标签上的 NDEF 内容。必须有小写 `https://` 前缀，其后最多 254 字节。此接口只编码链接，应用负责检查网址是否有效。
- `Tickey.nfc.read(data, capacity, &length)` 读取原始 NDEF 字节。`uid(out)` 需要 8 字节缓冲区，`clear()` 会清空标签内容。ST25DV 是标签，不能读取其他卡片。
- `Tickey.power.status(status)` 填充 `Aw32001Charger::Status_t`。`Tickey.power.charging(enabled)` 设置充电开关。
- `Tickey.power.battery(out)` 填充 `tickey::Power::Battery`。电压为校准毫伏值，百分比在 3300 至 4000 mV 之间线性估算。外部供电且充电已启用时，采样会暂停充电，等待 200 ms，采样后尝试恢复。请先检查返回值。
- `Tickey.storage.info(info)` 返回可用容量、扇区大小和 JEDEC ID。使用 `/galleryfs` 下自己的目录，保留原有文件。详见[存储说明](external-flash.md)。
- `Tickey.sleepFor(seconds)` 只支持正整数秒的定时唤醒。请先关文件。SDK 会同步已挂载的存储并让屏幕休眠。成功时不返回，唤醒后从头初始化。失败时返回错误。
