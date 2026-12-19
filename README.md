# STM32H743IIT6 触控万年历

7 寸 1024 × 600 RGB 屏，Zephyr 4.5.0、LVGL 9.6.0 和 MCUboot 2.5.0。支持 2000 至 2099 年的公历、农历、闰月、生肖、节日和二十四节气。节日标注不包含法定调休安排。

**[首次从空片烧录、校时、日常升级和回滚](docs/flashing.md)** · [硬件资料](docs/hardware/README.md) · [编译和开发](docs/development.md) · [发布固件](https://github.com/micro123/stm32-calendar/releases/latest) · [自动构建](https://github.com/micro123/stm32-calendar/actions/workflows/firmware.yml)

> 本项目特意公开了演示板的 ECDSA-P256 签名私钥。任何人都能生成这块板接受的升级包，请勿将它用于其他产品。自行部署时可使用独立密钥，见开发说明。

![LVGL 万年历界面，2026 年 12 月 19 日](docs/calendar.png)

向左滑动进入下个月，向右滑动返回上个月。点日期查看当天农历，表盘时间保持实时。点左侧日期、右上角“回今天”或在当月点选今天，都能恢复实时模式。只有预览其他日期时才会显示“回今天”按钮。

## 从电脑控制

通过 USB 数据线连接。按[准备步骤](docs/flashing.md#准备工具)安装 Python 依赖。两个 CDC ACM 串口各自独立，`if00` 负责万年历命令，`if02` 负责 MCUmgr 升级。当前提供命令接口和维护脚本，没有桌面应用。

```sh
./tools/clock.sh sync
./tools/clock.sh
./tools/clock.sh 'QUERY 2026-02-17'
./tools/clock.sh 'SHOW 2026-10-01'
./tools/clock.sh TODAY
```

上位机打开 `if00`，设置 115200、8N1，启用 DTR。每行最多 63 个可打印 ASCII 字符，命令大写，以 LF 或 CRLF 结束。应答为 UTF-8 单行，以 `OK` 或 `ERR` 开头。

| 命令 | 效果 |
| --- | --- |
| `GET` | 返回 RTC、农历、所选日期、`LIVE` 或 `FIXED`、显示与背光状态、LVGL 刷新回调计数 |
| `SET YYYY-MM-DD HH:MM:SS` | 写入本地时间并回到今天。脚本的 `sync` 会自动生成此命令 |
| `SHOW YYYY-MM-DD` | 预览指定日期，不改 RTC。选中今天会恢复实时模式 |
| `TODAY` | 回到实时模式 |
| `QUERY YYYY-MM-DD` | 查询农历、星期、节日和节气。负月份表示闰月，星期日为 0 |
| `LIGHT ON` / `LIGHT OFF` | 打开或关闭背光。关闭时忽略日历手势 |
| `TOUCH` | 查看触控芯片、分辨率、触摸次数、最近坐标和总线错误数 |
| `STORAGE` | 读取外部串行 Flash 的 JEDEC ID 和容量，不读取用户数据 |
| `SD` | 只读查询 SD 卡总扇区数、块大小、总容量、分区表和文件系统标识 |
| `HELP` | 列出命令 |

`ERR UNSET` 表示 RTC 还没有有效日期，`ERR INPUT` 表示命令格式、日期或时间无效。断电走时取决于备用电池及其供电回路，尚未验证长时间断电保持。
