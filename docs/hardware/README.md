# 板卡与显示模块

文档来自本项目提供的原理图和极客 7.0 寸屏幕资料。以下为本板实际采用的连接和配置。

| 文件 | 查阅内容 |
| --- | --- |
| [主板原理图 V3](board-v3.pdf) | 第 1 页为 J3 屏座和复位，第 2 页为 USB、ISP、QSPI 和 SD，第 3 页为 MCU、SDRAM 和引脚 |
| [模块规格书](module-spec.pdf) | GK-7.0 模组、电气参数和 40 针接口 |
| [模块原理图](module-schematic.pdf) | 触摸、背光和 FPC 连线 |
| [液晶面板资料](lcd-panel.pdf) | ZS070BH5044B3H7II 的时序与电气要求 |
| [GT911 手册](gt911.pdf) | 地址选择、产品标识和触摸坐标寄存器 |
| [机械图](mechanical.pdf) | 外形、安装孔和排线位置 |

## 实物与接线

主板图中混有 429 和 743 的标注。本工程使用 STM32H743IIT6 和片内 LDO，USB FS 的 DM、DP 分别接 PA11、PA12。ISP 通过 BOOT0 和复位进入 ROM DFU，SW3 为普通复位。RTC 使用 32.768 kHz LSE。

- J3 连接 1024 × 600 RGB 屏，PB5 高电平打开背光。LTDC 像素时钟 45 MHz，水平同步、后肩、前肩为 20、140、160，垂直为 3、20、12。参数取自配套例程的 0x7016 模式。引脚和极性见 [panel.dtsi](../../panel.dtsi)。
- GT911 的 SCL、SDA、INT、RESET 分别为 PH6、PI3、PH7、PI8。软件 I²C 使用 100 kHz，实测 7 位地址 0x5D，原生坐标 1024 × 600。固件读取出厂参数，未下发厂商资料中面向 800 × 480 的配置。
- W9825G6K SDRAM 挂在 FMC，地址 0xC0000000，16 位总线，时钟 100 MHz。按 32 MiB 配置。上电自检只覆盖初始帧缓冲，未对整片存储做压力测试。

## 数据保存在哪里

| 存储 | 容量 | 断电保留 | 当前用途 |
| --- | ---: | --- | --- |
| 主控片内 Flash | 2 MiB | 是 | MCUboot、应用和备用槽，分区已覆盖整片 |
| 板载 W25Q64 串行 Flash | 8 MiB | 是 | 最后 8 KiB 双扇区保存日程、闹钟、待办和设置，其余区域未写入 |
| 外部 SDRAM | 32 MiB | 否 | LVGL 双缓冲、启动帧和山景图 |
| SD 接口 | 由卡决定 | 是 | SDMMC1 四线读卡，查询容量，按 FAT32 读写 `/CALENDAR.DAT` 二进制备份和 `/CALENDAR.TXT` 文本文件 |

运行 `./tools/clock.sh STORAGE` 可复查，当前实测为 `OK JEDEC EF4017 BYTES 8388608`。QSPI 的 CS、CLK、IO0、IO1、IO2、IO3 分别为 PB6、PB2、PF8、PF9、PF7、PF6。诊断使用普通 SPI 模式；日程状态写入芯片最后的两个 4 KiB 扇区（`0x7E0000` 和 `0x7F0000`），每次写入前只擦除另一个备份扇区，读取时选择最新且 CRC 正确的记录。容量值表示芯片总容量。

后续若要把数据区移到芯片其他位置，必须确认目标扇区没有已有内容。若切换到硬件 QSPI 驱动，应移除复用同组引脚的软件 SPI 总线。

## SD 卡检测

SDMMC1 的 D0 至 D3 接 PC8 至 PC11，时钟 PC12，命令 PD2。PLL2 R 提供独立的 48 MHz 内核时钟。未配置插卡检测 GPIO，只有执行 `./tools/clock.sh SD` 时才初始化卡并读取元数据。无卡也可以正常使用日历。

实板样例为 `OK SD SECTORS 61067264 BLOCK 512 MIB 29818 TABLE MBR START 63 FS FAT32`。这张卡共有 61,067,264 个 512 字节扇区，约 29.12 GiB。第一个有效 MBR 分区从 LBA 63 开始，卷引导扇区有 FAT32 标识。

`SD` 查询只读取第 0 扇区及首个有效 MBR 分区的引导扇区，不挂载、格式化或写卡。结果为总容量，不代表剩余空间或文件系统完整性。`DIRECT` 表示直接从第 0 扇区识别到卷，`PROTECTIVE_MBR` 表示保护性 MBR，暂不解析 GPT。`UNKNOWN` 表示无法从这些标识判断格式。`SD BACKUP`、`SD RESTORE`、`SD EXPORT` 和 `SD IMPORT` 才会挂载 FAT 文件系统并读写根目录下的 `CALENDAR.DAT` / `CALENDAR.TXT`；已禁用自动格式化，挂载失败不会破坏卡上内容。遇到 `ERR SD INIT` 或 `ERR SD READ` 时，断电检查插卡方向和接触，再上电重试。
