# 编译和开发

直接使用预编译包请看[刷写指南](flashing.md)。串口命令格式见[控制协议](protocol.md)。下面的流程用于修改源码和构建新的签名镜像。

## 环境

实测使用 Arch Linux、Zephyr v4.5.0、Zephyr SDK 1.0.1、west 1.5.0、imgtool 2.4.0、Pillow 13.0.0。Zephyr 的 west 清单锁定了 MCUboot v2.5.0 和 LVGL 9.6.0。

已有 `~/Zephyr/zephyr`、`~/Zephyr/.venv` 和 SDK 时可以直接进入编译步骤。新电脑先按[刷写指南](flashing.md#准备工具)建立项目的 `.venv`，再单独准备 Zephyr 工作区。以下以 Arch Linux 为例。首次 west update 会下载依赖，需要网络和充足磁盘空间。

```sh
sudo pacman -S --needed base-devel cmake ninja dtc git python python-pip gperf wget xz file wqy-microhei ttf-dejavu
project="$PWD"
export ZEPHYR_WORKSPACE="$HOME/Zephyr"
python3 -m venv "$ZEPHYR_WORKSPACE/.venv"
source "$ZEPHYR_WORKSPACE/.venv/bin/activate"
python -m pip install west==1.5.0
west init -m https://github.com/zephyrproject-rtos/zephyr --mr v4.5.0 "$ZEPHYR_WORKSPACE"
cd "$ZEPHYR_WORKSPACE"
west update
west zephyr-export
python -m pip install -r zephyr/scripts/requirements-base.txt imgtool==2.4.0 Pillow==13.0.0
west sdk install --version 1.0.1 --gnu-toolchains arm-zephyr-eabi
cd "$project"
deactivate
```

更换工作区位置时设置 `ZEPHYR_WORKSPACE` 为含 `zephyr` 和 `.venv` 的绝对目录。其他发行版的字体安装路径可能不同，检查 [tools/font.py](../tools/font.py) 中的文泉驿微米黑和 DejaVu 字体路径。构建仅提取界面实际使用的字形，新增文案时需在对应字号中增加字符。

## 构建、测试和交付

先提升 [VERSION](../VERSION) 中的版本号，例如从 1.2.1 升至 1.2.2 时把 `PATCHLEVEL` 改成 2。命令从仓库根目录执行。

```sh
./tests/run.sh
./tools/preview.sh 2026 12 19
./build.sh
./tools/flash.sh --check build/secure/factory.bin
```

- 主机测试使用同一份 LVGL 界面，检查 36,525 天的日期连续性、已知农历与节气、农历周年推算、日程与闹钟命令、持久化记录编解码和 CRC、命令解析、格子命中、指针事件、选回今天、字形白名单和双缓冲切换。预览输出为 `build/calendar.png`。
- `./build.sh` 只编译和验签。变更 SDK、板级配置或签名密钥后可用 `./build.sh -p always` 做干净构建。
- `build/secure/factory.bin` 用于首次安装。带参数执行 `./tools/flash.sh build/secure/factory.bin` 烧录这份包，省略参数则脚本会先构建再烧录。
- `build/secure/application.signed.bin` 用于日常试升级。执行 `./tools/update.sh test`，按[升级步骤](flashing.md#日常升级)验证成功后再确认。

## GitHub Actions 自动生成固件

[构建工作流](../.github/workflows/firmware.yml) 在推送 main、提交拉取请求、手动运行和推送版本标签时执行。工作流安装指定版本的 Zephyr 和 ARM 工具链，运行主机测试，编译 MCUboot 和应用，再检查镜像布局与签名。Git 只记录源码、配置、项目密钥、资料和测试。历史提交中的旧固件保留，当前分支不再跟踪固件文件。

工作流使用 `actions/cache` 缓存 Zephyr 源码、west 模块、ARM SDK 和 pip 下载包。缓存键包含运行环境、Zephyr 和 SDK 版本、模块列表及 [Python 依赖](../.github/requirements-ci.txt) 的哈希。首次运行或缓存被清理后会重新下载，命中时跳过源码和 SDK 下载。每次仍会安装系统依赖、重建 Python 虚拟环境、运行测试并从源码编译和验签。Actions 的任务摘要中可查看 `Dependency cache hit`。需要强制重建缓存时，递增工作流中的 `deps-v1` 前缀。

- 日常构建可在 [Actions](https://github.com/micro123/stm32-calendar/actions/workflows/firmware.yml) 的成功运行中下载 `stm32-calendar-提交哈希`，保留 30 天。手动触发时选择 Run workflow。
- 正式发布时先修改 VERSION、提交并推送 main，检查构建通过后再推送同一提交的版本标签。标签必须匹配 VERSION，否则构建会失败。发布任务从构建任务下载已验签的文件，将 `factory.bin`、`application.signed.bin` 和 `SHA256SUMS` 附加到 [GitHub Releases](https://github.com/micro123/stm32-calendar/releases)。构建任务只有读取仓库的权限，发布任务仅在推送标签时获得写入权限。
- 只有版本号变更后才创建新标签。不要重新指向旧标签。签名和构建环境可能造成文件哈希不同，使用下载包内配套的 SHA256SUMS 校验。自动构建完成后仍需在板上试运行，再确认升级。

```sh
version=$(awk '/^(VERSION_MAJOR|VERSION_MINOR|PATCHLEVEL) / {print $3}' VERSION | paste -sd.)
git tag "v$version"
git push origin "v$version"
```

## Flash 分区与余量

| 区域 | 起始地址 | 容量 |
| --- | --- | ---: |
| MCUboot | `0x08000000` | 128 KiB |
| 主槽 slot 0 | `0x08020000` | 896 KiB |
| 备用槽 slot 1 | `0x08100000` | 1024 KiB |

芯片共有 16 个 128 KiB 扇区，编程粒度 32 字节。MCUboot 使用 swap using offset，备用槽比主槽多一个扇区。主槽开头为 0x400 字节镜像头，向量表在 `0x08020400`。考虑交换尾部信息，工具将签名应用限制在 768 KiB。不要在槽内的空隙保存用户数据。

当前本地实测的 MCUboot 为 28,452 字节，签名应用约 560 KiB（573,848 字节），距离应用限制 768 KiB 还有约 208 KiB。完整包 704,928 字节，包含对齐填充。LVGL 采用 RGB565 直接渲染，两个全屏缓冲共 2,457,600 字节，改变区域自动同步。LTDC 在垂直同步时切换帧。加上初始显示缓冲与山景，链接报告中 SDRAM 共 3,810,400 字节。FAT 文件系统、双扇区 Flash 状态和新增字形使应用体积增加；余量仍需在后续功能中关注。

## 签名密钥

演示板的 [keys/signing.pem](../keys/signing.pem) 随仓库公开。持有仓库的人可以签发本板会接受的固件，签名无法用来区分发布者。设备管理口也没有访问认证，应控制物理接入。仓库没有启用选项字节保护。

若为自己的板子建立独立密钥，在构建和升级时一直使用同一个 `CALENDAR_KEY`。下列命令只适合独立的新安装。密钥脚本拒绝覆盖现有文件。

```sh
export CALENDAR_KEY="$HOME/.config/my-calendar/signing.pem"
./tools/new-key.sh
./build.sh -p always
```

新公钥随 MCUboot 一起写入，已有板子换密钥需要重新安装完整包。请备份独立私钥。使用个人密钥时不要把它或对应的私有构建产物提交到公开仓库。

## 源码导航

| 文件 | 用途 |
| --- | --- |
| [boards](../boards/others/h743ii_usb/) 和 [app.overlay](../app.overlay) | 片内分区、时钟、SDRAM、RTC、触控、USB 和 SD 磁盘 |
| [src/render.c](../src/render.c) | LVGL 控件、顶部导航、日历/待办/日程/闹钟/设置独立页面、倒计时、日期标记和闹钟/纪念日弹窗 |
| [src/touch.c](../src/touch.c) 和 [src/gesture.c](../src/gesture.c) | GT911 读取、LVGL 指针、滑动和日期选择 |
| [src/main.c](../src/main.c) 和 [src/control.c](../src/control.c) | RTC、显示状态、背光/自动熄屏、闹钟轮询和 PC 命令 |
| [src/agenda.c](../src/agenda.c)、[src/alarm.c](../src/alarm.c) 和 [src/todo.c](../src/todo.c) | 日程、闹钟与待办模型、命令和触发判断 |
| [src/settings.c](../src/settings.c)、[src/backlight.c](../src/backlight.c) | 亮度/熄屏设置与 PB5 软件 PWM 背光 |
| [src/state.c](../src/state.c)、[src/state_codec.c](../src/state_codec.c) 和 [src/text_format.c](../src/text_format.c) | 双扇区持久化、CRC 记录编解码与 SD 二进制/文本备份恢复 |
| [src/storage.c](../src/storage.c) | 外部 Flash 探测、按页写入和扇区擦除 |
| [src/sdcard.c](../src/sdcard.c) 和 [src/sd_layout.c](../src/sd_layout.c) | SD 磁盘探测与分区标识 |
| [src/calendar.c](../src/calendar.c) 和 [tools/months.py](../tools/months.py) | 农历、节气与农历周年推算。数据表已入库，需要重建时执行 `.venv/bin/python tools/months.py` |

第三方库、数据和字体的许可说明收录在 [licenses](licenses/)。硬件资料来源见[板卡说明](hardware/README.md)。
