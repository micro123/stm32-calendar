# 串口控制协议 v1

万年历通过 `if00` 的 CDC ACM 串口提供行式文本控制协议。`if02` 专用于 MCUmgr 升级，不承载本协议。

## 传输与帧格式

- 串口参数：115200、8N1，主机启用 DTR。
- 请求以 `\n`、`\r` 或 `\r\n` 结束，每行最多 **63 字节**（不含行尾）。
- 空行被忽略，不产生应答。
- 命令关键字和字段名使用大写 ASCII，字段之间用一个空格分隔。
- `TITLE` 是行尾最后一个字段，因此可以包含空格，编码为 UTF-8。标题不能以空格开头或结尾。
- 控制字符（`0x00`–`0x1F`、`0x7F`）、超长行和非法命令返回 `ERR INPUT`。
- 每个非空请求恰好返回一行 UTF-8 应答，以 `\r\n` 结束。
- 设备不发送未经请求的事件；闹钟弹窗和背光闪烁只体现在屏幕上。

## 应答格式

成功：

```text
OK
OK <字段>...
```

失败：

```text
ERR <错误码>[ <附加信息>]
```

常用错误码：

| 错误码 | 含义 |
| --- | --- |
| `ERR INPUT` | 命令语法、日期、时间或掩码无效 |
| `ERR UNSET` | RTC 尚未设置有效日期 |
| `ERR RTC` | RTC 写入失败 |
| `ERR LCD` | 显示界面尚未就绪 |
| `ERR TOUCH` | 触控芯片不可用 |
| `ERR TITLE` | 标题为空、超宽、首尾有空格、不是合法 UTF-8 或含未打包字形 |
| `ERR DUPLICATE` | 已存在完全相同的日程或闹钟 |
| `ERR FULL` | 日程达到 24 条或闹钟达到 8 个 |
| `ERR MISSING` | 编号不存在或该槽位为空 |
| `ERR STORAGE` | 外部 Flash 不可写或写入/校验失败，内存状态保持不变 |
| `ERR SD INIT <rc>` | SD 卡初始化失败 |
| `ERR SD GEOMETRY` | SD 块大小或容量不支持 |
| `ERR SD READ <rc>` | 读取 SD 扇区或文件失败 |
| `ERR SD WRITE <rc>` | 写入 SD 文件失败 |
| `ERR SD MOUNT` / `ERR SD MOUNT <rc>` | 挂载或卸载 FAT 失败 |
| `ERR SD FORMAT` | 备份文件长度、版本、校验或内容无效 |

客户端应把整行按空白分隔解析。`OK` 应答中未知的尾部 `KEY VALUE` 字段应被忽略，以兼容后续追加字段；`TITLE` 永远位于行尾。

## 版本查询

| 请求 | 应答 |
| --- | --- |
| `PROTO` | `OK PROTO 1` |
| `HELP` | `OK` 后列出所有命令关键字 |

当前协议版本为 `1`。

## 时间与日历

| 请求 | 成功应答 | 说明 |
| --- | --- | --- |
| `GET` | `OK YYYY-MM-DD HH:MM:SS LUNAR y m d VIEW YYYY-MM-DD LIVE\|FIXED LCD 0\|1 LIGHT 0\|1 FRAMES n BRIGHT n TIMEOUT n` | 读取 RTC、农历、当前视图、背光和刷新计数。`LUNAR` 的月为负表示闰月，星期日为 0 |
| `SET YYYY-MM-DD HH:MM:SS` | `OK` | 写入本地时间并回到实时模式；失败返回 `ERR RTC` |
| `SHOW YYYY-MM-DD` | `OK` | 预览指定日期，不修改 RTC；选中今天恢复实时模式 |
| `TODAY` | `OK` | 回到实时模式 |
| `QUERY YYYY-MM-DD` | `OK LUNAR y m d WEEKDAY n FESTIVAL [名称] TERM [名称]` | 查询指定日期的农历、星期、节日和节气；没有内容时方括号为空 |

## 背光与显示设置

| 请求 | 成功应答 | 说明 |
| --- | --- | --- |
| `LIGHT ON` / `LIGHT OFF` | `OK` | 立即开关背光；关闭时忽略日历手势 |
| `LIGHT LEVEL 1-10` | `OK` | 设置并保存亮度；等级超出范围返回 `ERR INPUT` |
| `LIGHT TIMEOUT 0-3600` | `OK` | 设置并保存无操作自动熄屏秒数，`0` 为关闭 |
| `SETTINGS` | `OK BRIGHTNESS n TIMEOUT n LIGHT 0\|1 REMIND OFF\|HH:MM` | 查询已保存亮度、熄屏超时、当前背光开关和纪念日提醒时间 |

亮度和熄屏超时写入外部 Flash；写入失败返回 `ERR STORAGE`，原值不变。`LIGHT ON/OFF` 只改变当前运行状态，不持久化。

## 日程与纪念日

日程编号为 `1` 到 `24`，对应内部槽位；删除后编号可以复用。

| 请求 | 成功应答 | 说明 |
| --- | --- | --- |
| `EVENT LIST` | `OK READY\|LOCKED COUNT n IDS id...` | `IDS` 按最近到期优先排序；RTC 未校时时按槽位顺序。`LOCKED` 表示外部 Flash 不可写 |
| `EVENT GET 编号` | `OK id YYYY-MM-DD ONCE\|YEAR\|LUNAR DUE YYYY-MM-DD DAYS n TITLE 标题` | RTC 未校时时 `DUE UNSET`；超出 2099 年无下次日期时 `DUE END` |
| `EVENT ADD YYYY-MM-DD ONCE\|YEAR\|LUNAR 标题` | `OK 编号` | 添加单次、每年或农历纪念日 |
| `EVENT DEL 编号` | `OK` | 删除日程 |
| `EVENT CLEAR` | `OK` | 删除全部日程 |
| `EVENT REMIND HH:MM` | `OK` | 设置并保存纪念日提醒时间，如 `09:00` |
| `EVENT REMIND OFF` | `OK` | 关闭纪念日主动提醒 |
| `EVENT STOP` | `OK` | 停止当前正在进行的纪念日提醒；没有活动提醒时也返回 `OK` |

规则：

- `YEAR`：每年公历月日；`LUNAR`：按起始日期的农历月日，闰月出生以后按普通月份匹配，遇到小月没有原日时跳过该年。
- `ONCE`：只匹配起始日期当年；`EVENT GET` 仍返回该日期。
- 标题最多 16 个显示列，ASCII 占 1 列，中文占 2 列；中文只能使用 [tools/font.py](../tools/font.py) 中打包的字形。
- 添加、删除和清空只有成功写入外部 Flash 后才返回 `OK`；失败返回 `ERR STORAGE`，内存状态不变。
- 开启 `EVENT REMIND HH:MM` 后，当天有匹配日程且时间到达（或设备在该时间之后启动）时，会弹出“纪念日提醒”并闪烁背光，每个自然日最多提醒一次。触摸屏幕、点击“关闭”或发送 `EVENT STOP` / `ALARM STOP` 可停止。修改提醒时间或日程后会重新判断当天是否可以触发。

## 闹钟与到期提醒

闹钟编号为 `1` 到 `8`，最多 8 个。重复掩码为 `DAILY` 或 7 位 `0/1`，从左到右依次表示星期日到星期六，例如 `0111110` 表示周一到周五。

| 请求 | 成功应答 | 说明 |
| --- | --- | --- |
| `ALARM LIST` | `OK READY\|LOCKED COUNT n IDS id...` | `IDS` 按编号升序 |
| `ALARM GET 编号` | `OK id HH:MM MASK 1111111 ENABLED 0\|1 TITLE 标题` | 查询单个闹钟 |
| `ALARM ADD HH:MM DAILY\|掩码 标题` | `OK 编号` | 添加已启用闹钟 |
| `ALARM DEL 编号` | `OK` | 删除闹钟 |
| `ALARM ON 编号` / `ALARM OFF 编号` | `OK` | 启用或停用闹钟 |
| `ALARM STOP` | `OK` | 停止当前正在进行的闹钟或纪念日提醒；没有活动提醒时也返回 `OK` |
| `ALARM CLEAR` | `OK` | 删除全部闹钟 |

闹钟到点后由设备主动弹出提醒并闪烁背光，不通过串口上报。触摸屏幕、点击“关闭”或发送 `ALARM STOP` 可停止提醒。同一分钟同一闹钟只触发一次。

## 待办列表

待办编号为 `1` 到 `16`。触摸管理页的“待办”标签可以逐项点按“完成/撤销”，串口命令如下：

| 请求 | 成功应答 | 说明 |
| --- | --- | --- |
| `TODO LIST` | `OK READY\|LOCKED COUNT n PENDING m IDS id...` | 列出待办编号、总数和未完成数；`IDS` 按槽位升序 |
| `TODO GET 编号` | `OK id DONE 0\|1 TITLE 标题` | 查询单条待办 |
| `TODO ADD 标题` | `OK 编号` | 添加未完成待办 |
| `TODO DEL 编号` | `OK` | 删除待办 |
| `TODO DONE 编号` / `TODO UNDO 编号` | `OK` | 标记完成或恢复未完成 |
| `TODO TOGGLE 编号` | `OK` | 切换完成状态 |
| `TODO CLEAR` | `OK` | 删除全部待办 |

标题规则与日程标题相同（最多 16 个显示列，中文使用已打包字形）。所有修改成功写入外部 Flash 后才返回 `OK`。

## 存储与 SD 卡

| 请求 | 成功应答 | 说明 |
| --- | --- | --- |
| `STORAGE` | `OK JEDEC XXYYZZ BYTES n` | 查询外部 Flash 身份和容量 |
| `SD` | `OK SD SECTORS n BLOCK n MIB n TABLE 类型 START n FS 类型` | 只读查询 SD 卡几何信息和分区标识 |
| `SD BACKUP` | `OK SD BACKUP 1390` | 将日程、闹钟、待办和设置写入 FAT 分区 `/SD:/CALENDAR.DAT` |
| `SD RESTORE` | `OK SD RESTORE EVENTS n ALARMS n TODOS n` | 校验二进制备份并恢复到内存和外部 Flash |
| `SD EXPORT` | `OK SD EXPORT n` | 将可读文本格式导出到 `/SD:/CALENDAR.TXT` |
| `SD IMPORT` | `OK SD IMPORT EVENTS n ALARMS n TODOS n` | 校验文本文件并替换当前日程、闹钟、待办和设置 |

`SD BACKUP`、`SD RESTORE`、`SD EXPORT` 和 `SD IMPORT` 内部分别挂载和卸载 FAT，不自动格式化。`SD RESTORE` 接受当前 v2 记录（1390 字节）和旧版 v1 记录（971 字节），要求 CRC 正确，失败时不改变当前状态；读取旧版记录时纪念日提醒默认关闭。外部 Flash 最后 8 KiB 保存两个交替记录扇区；格式化或写入 SD 卡不会影响设备上的持久状态。

### 文本格式

`CALENDAR.TXT` 为 UTF-8 文本，最大 4095 字节，每行一条记录，空行和 `#` 开头的注释行忽略。`SD IMPORT` 以文件内容完整替换当前状态，未出现的类别使用默认值：

```text
# STM32 Calendar Text v1
LIGHT 10
TIMEOUT 0
REMIND 09:00
EVENT 2000-06-15 LUNAR 生日
ALARM 07:30 DAILY 起床
TODO 0 买药
```

- `LIGHT` 范围 1–10；`TIMEOUT` 范围 0–3600；`REMIND` 为 `OFF` 或 `HH:MM`。
- `EVENT` 后依次是日期、`ONCE|YEAR|LUNAR` 和标题。
- `ALARM` 后依次是时间、`DAILY` 或 7 位掩码和标题；导入的闹钟默认启用。
- `TODO` 后是 `0`（未完成）或 `1`（已完成）及标题。
- 任一行格式、数量、重复项或标题字形非法时整体导入失败，返回 `ERR SD FORMAT`，不改变当前状态。

## 示例会话

```text
> PROTO
< OK PROTO 1
> EVENT ADD 2000-06-15 LUNAR 生日
< OK 1
> EVENT GET 1
< OK 1 2000-06-15 LUNAR DUE 2027-06-18 DAYS 181 TITLE 生日
> ALARM ADD 07:30 0111110 起床
< OK 1
> EVENT REMIND 09:00
< OK
> TODO ADD 买药
< OK 1
> LIGHT LEVEL 8
< OK
> SETTINGS
< OK BRIGHTNESS 8 TIMEOUT 0 LIGHT 1 REMIND 09:00
> SD BACKUP
< OK SD BACKUP 1390
```

## 兼容性与扩展

- 协议版本 `1` 保持现有命令和字段顺序不变；新增字段只能追加在行尾。
- 新增错误码继续使用 `ERR <CODE>` 形式，可带空格分隔的附加信息。
- 新增命令使用大写关键字，避免与已有命令前缀歧义。
