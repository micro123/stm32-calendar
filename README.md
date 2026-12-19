# STM32H743IIT6 触控万年历

7 寸 1024 × 600 RGB 屏，Zephyr 4.5.0、LVGL 9.6.0 和 MCUboot 2.5.0。支持 2000 至 2099 年的公历、农历、闰月、生肖、节日和二十四节气。内置单次、周年和农历纪念日、纪念日主动提醒与下次倒计时、每周闹钟、待办列表、背光亮度与自动熄屏；触摸“管理”页可调节设置并完成待办/删除日程和闹钟，并可将日程、闹钟、待办和设置备份到外部串行 Flash 或 SD 卡。节日标注不包含法定调休安排。

**[首次从空片烧录、校时、日常升级和回滚](docs/flashing.md)** · [串口控制协议](docs/protocol.md) · [硬件资料](docs/hardware/README.md) · [编译和开发](docs/development.md) · [发布固件](https://github.com/micro123/stm32-calendar/releases/latest) · [自动构建](https://github.com/micro123/stm32-calendar/actions/workflows/firmware.yml)

> 本项目特意公开了演示板的 ECDSA-P256 签名私钥。任何人都能生成这块板接受的升级包，请勿将它用于其他产品。自行部署时可使用独立密钥，见开发说明。

![LVGL 万年历界面，2026 年 12 月 19 日](docs/calendar.png)

界面采用暗色调配色。顶部固定导航栏提供五个独立页面：**日历 / 待办 / 日程 / 闹钟 / 设置**，右上角显示实时时钟。

- **日历页**：只保留月视图，显示完整月历；左侧是日期详情、农历和倒计时。左右滑动翻月，点日期预览当天农历；再次点击当前选中的日期会弹出“日程详情”，列出当天日程。点左侧日期、右上角“回今天”或选中今天恢复实时模式。
- **待办页**：整页列表，未完成优先，每页 7 条；点击整行切换完成/撤销，右侧按钮删除，底部支持分页。
- **日程页**：整页日程列表，显示日期、类型、标题和到期顺序；支持分页、删除和“查看”跳转到对应日期。
- **闹钟页**：整页闹钟列表；支持分页、切换启用状态和删除。
- **设置页**：亮度、熄屏超时、纪念日提醒时间调整和背光开关，修改后立即保存。

日程、闹钟、待办和设置保存在板载 W25Q64 串行 Flash 的最后 8 KiB（两个 4 KiB 扇区交替写入，带 CRC 校验），不会改动芯片前面的区域。设置 `EVENT REMIND HH:MM` 后，生日等纪念日当天到点会弹出提醒并闪烁背光；闹钟到点同样提醒。触摸屏幕、点击“关闭”或发送 `EVENT STOP` / `ALARM STOP` 可停止。本板没有蜂鸣器，提醒为视觉提示。自动熄屏后触摸只会唤醒屏幕，不会误选日期。背光亮度通过 PB5 软件 PWM 调节。

## 从电脑控制

通过 USB 数据线连接。按[准备步骤](docs/flashing.md#准备工具)安装 Python 依赖。两个 CDC ACM 串口各自独立，`if00` 负责万年历命令，`if02` 负责 MCUmgr 升级。当前提供命令接口和维护脚本，没有桌面应用。

```sh
./tools/clock.sh sync
./tools/clock.sh
./tools/clock.sh 'QUERY 2026-02-17'
./tools/clock.sh 'SHOW 2026-10-01'
./tools/clock.sh TODAY
./tools/clock.sh 'EVENT ADD 2026-12-20 ONCE 考试'
./tools/clock.sh 'EVENT REMIND 09:00'
./tools/clock.sh 'ALARM ADD 07:30 DAILY 起床'
./tools/clock.sh 'TODO ADD 买药'
```

上位机打开 `if00`，设置 115200、8N1，启用 DTR。每行最多 63 字节，命令关键字大写，标题使用 UTF-8 编码，以 LF 或 CRLF 结束。应答为 UTF-8 单行，以 `OK` 或 `ERR` 开头。

| 命令 | 效果 |
| --- | --- |
| `GET` | 返回 RTC、农历、所选日期、`LIVE` 或 `FIXED`、显示与背光状态、LVGL 刷新回调计数、亮度和熄屏超时 |
| `SET YYYY-MM-DD HH:MM:SS` | 写入本地时间并回到今天。脚本的 `sync` 会自动生成此命令 |
| `SHOW YYYY-MM-DD` | 预览指定日期，不改 RTC。选中今天会恢复实时模式 |
| `TODAY` | 回到实时模式 |
| `QUERY YYYY-MM-DD` | 查询农历、星期、节日和节气。负月份表示闰月，星期日为 0 |
| `LIGHT ON` / `LIGHT OFF` | 打开或关闭背光。关闭时忽略日历手势 |
| `LIGHT LEVEL 1-10` | 设置背光亮度并保存 |
| `LIGHT TIMEOUT 秒` | 无操作自动熄屏时间，`0` 为关闭，范围 0–3600，并保存 |
| `SETTINGS` | 返回当前亮度、熄屏超时、背光开关状态和纪念日提醒时间 |
| `EVENT LIST` | 列出日程编号，按最近到期优先排序；`READY` 表示 Flash 可写，`LOCKED` 表示只读 |
| `EVENT ADD YYYY-MM-DD ONCE\|YEAR\|LUNAR 标题` | 添加单次、每年或农历纪念日（日期范围 2000–2099）。`LUNAR` 遇小月没有原日时跳过，闰月生日以后按普通月份庆祝 |
| `EVENT GET 编号` | 查看日程、下次到期日期、剩余天数和标题 |
| `EVENT DEL 编号` / `EVENT CLEAR` | 删除单条日程或全部日程 |
| `EVENT REMIND HH:MM` / `EVENT REMIND OFF` / `EVENT STOP` | 设置/关闭纪念日当天主动提醒时间，或停止当前纪念日提醒 |
| `ALARM LIST` / `ALARM GET 编号` | 查看闹钟列表或详情，列表返回 `COUNT n IDS ...` |
| `ALARM ADD HH:MM 重复 标题` | 添加闹钟。`重复` 为 `DAILY` 或 7 位 `0/1` 掩码，依次表示周日到周六 |
| `ALARM DEL 编号` / `ALARM ON 编号` / `ALARM OFF 编号` / `ALARM CLEAR` | 删除、启用、停用闹钟或清空全部闹钟 |
| `ALARM STOP` | 停止当前正在提醒的闹钟或纪念日 |
| `TODO LIST` / `TODO GET 编号` | 查看待办列表（总数和未完成数）或详情 |
| `TODO ADD 标题` / `TODO DEL 编号` / `TODO CLEAR` | 添加、删除或清空待办 |
| `TODO DONE 编号` / `TODO UNDO 编号` / `TODO TOGGLE 编号` | 标记完成、恢复未完成或切换完成状态 |
| `TOUCH` | 查看触控芯片、分辨率、触摸次数、最近坐标和总线错误数 |
| `STORAGE` | 读取外部串行 Flash 的 JEDEC ID 和容量；日程状态占用最后 8 KiB |
| `SD` | 只读查询 SD 卡总扇区数、块大小、总容量、分区表和文件系统标识 |
| `SD BACKUP` | 挂载 SD 卡上的 FAT 分区，把当前日程、闹钟、待办和设置写入 `/SD:/CALENDAR.DAT`（1390 字节二进制记录） |
| `SD RESTORE` | 从 `/SD:/CALENDAR.DAT` 校验并恢复日程、闹钟、待办和设置，同时写回外部 Flash |
| `SD EXPORT` / `SD IMPORT` | 导出或导入可读文本 `/SD:/CALENDAR.TXT`，格式见协议文档 |
| `PROTO` | 返回协议版本，当前为 `OK PROTO 1` |
| `HELP` | 列出命令 |

完整帧格式、错误码和字段定义见 [串口控制协议](docs/protocol.md)。

日程标题最多 16 个显示列（中文按 2 列计），首尾不能有空格，中文只能使用 [tools/font.py](tools/font.py) 中已打包的字形（包含常用日程词汇，其他未打包汉字会返回 `ERR TITLE`）。`ERR UNSET` 表示 RTC 还没有有效日期，`ERR INPUT` 表示命令格式、日期或时间无效，`ERR STORAGE` 表示外部 Flash 不可写或写入失败。断电走时取决于备用电池及其供电回路，尚未验证长时间断电保持。
