# 从空片烧录到日常升级

适用于本仓库的 STM32H743IIT6 板和 Linux 主机。只需要一条支持数据传输的 USB 线。预编译包可以直接安装，无需搭建 Zephyr 编译环境。

| 当前状态 | 使用的文件 | 从哪里开始 |
| --- | --- | --- |
| 空片、没有 MCUboot 或仅有早期单串口版 | `factory.bin`，包含 MCUboot 和签名应用 | [首次烧录](#首次烧录) |
| 已运行双串口万年历，能查询镜像状态 | `application.signed.bin`，仅含签名应用 | [日常升级](#日常升级) |
| 试用版有问题，尚未确认 | 无需固件文件 | [回滚与恢复](#回滚与恢复) |

日常升级走 USB 串口，无需按 ISP。当前没有无线传输。先看状态再决定操作，已经运行目标版本时可跳过刷写。

## 准备工具

以下命令使用 Bash。第一次在新电脑上操作时安装 Git、Python 3、pip、venv、dfu-util 0.11、usbutils、sudo 和 GNU coreutils。Arch Linux 可使用下列命令。

```sh
sudo pacman -S --needed git python python-pip dfu-util usbutils curl
git clone https://github.com/micro123/stm32-calendar.git
cd stm32-calendar
python3 -m venv .venv
.venv/bin/python -m pip install -r tools/requirements.txt
```

已有仓库和环境时，从仓库根目录直接执行后续命令。固件由 GitHub Actions 构建，克隆源码后还需下载。下面从 [Releases](https://github.com/micro123/stm32-calendar/releases) 获取 1.2.2 并验包，这一步不会访问设备。也可将 [Actions](https://github.com/micro123/stm32-calendar/actions/workflows/firmware.yml) 中同一版本的 Artifacts 压缩包解压到相同目录，跳过下载循环。

```sh
mkdir -p firmware/v1.2.2
for file in factory.bin application.signed.bin SHA256SUMS; do
  curl -fL --retry 3 "https://github.com/micro123/stm32-calendar/releases/download/v1.2.2/$file" -o "firmware/v1.2.2/$file" || break
done
(cd firmware/v1.2.2 && sha256sum -c SHA256SUMS)
./tools/flash.sh --check firmware/v1.2.2/factory.bin
```

两个文件都应显示 `OK`，并看到 `Image was correctly validated` 和版本号。保留同目录下的两个 bin 文件，脚本会核对应用签名、向量表、偏移和完整包内的应用内容。SHA256SUMS 校验文件传输完整性。项目密钥已公开，安装前还需自行核对包的来源。

## 首次烧录

1. 断电接好 40 针屏，接上主板 USB 数据口。按下并松开 **ISP**，等待 STM32 内置 ROM DFU 枚举。普通 **RST** 只会重启。
2. 执行下列只读命令，确认设备为 `0483:df11`，`alt=0` 指向 `@Internal Flash   /0x08000000/16*128Kg`。本板 DFU 序列号为 `200364500000`。

```sh
lsusb -d 0483:df11
sudo dfu-util -d 0483:df11 -l
```

如果本机只有项目目录下的 dfu-util，可用 `sudo .tools/usr/bin/dfu-util -d 0483:df11 -l`。换同型号板时请用实际值设置 `export DFU_SERIAL='实际序列号'`，避免写错板子。不要选择 OTP 或选项字节。

3. 确认目标后执行完整烧录。脚本会擦写镜像覆盖的片内扇区，写入起点为 `0x08000000`，随后回读逐字节比较并请求退出 DFU。全程保持供电稳定。

```sh
./tools/flash.sh firmware/v1.2.2/factory.bin
```

4. 应看到 `Verified ... bytes.`。等待数秒，检查正常运行时的 USB 身份与两个串口。

```sh
lsusb -d 2fe3:0004
ls -l /dev/serial/by-id/*Calendar*
./tools/update.sh status
```

若退出 DFU 时出现 `Error during download get_status`，先检查是否已回读通过并出现双串口。若仍在 DFU，松开 ISP 后单按 RST。未通过回读校验时不要按成功处理。

### 识别串口并校时

脚本默认匹配本板的稳定路径。换板时根据上面的实际列表设置两个路径。下例仅适用于确认 `if00` 指向 ACM0、`if02` 指向 ACM1 的情况。端口编号可能在复位后变化，优先使用完整的 by-id 路径。

```sh
export CAL_PORT=/dev/ttyACM0
export SMP_PORT=/dev/ttyACM1
```

如果没有串口访问权限，用 `ls -l /dev/ttyACM*` 查看设备组，将当前用户加入对应组并重新登录。先关闭占用串口的终端工具。

```sh
TZ=Asia/Shanghai ./tools/clock.sh sync
./tools/clock.sh
./tools/clock.sh TOUCH
./tools/clock.sh STORAGE
# 已插卡时可选，只读检查 SD 卡
./tools/clock.sh SD
```

首次显示“待校时”属于正常情况。核对 PC 时间和时区后校时。预期 `GET` 返回正确时间和 `LIVE LCD 1 LIGHT 1`，触控显示 `GT911 0x5d 1024x600`。检查时钟持续走动，再试一次翻月和点选。

## 日常升级

**第一步，检查已有版本。** 保持万年历正常运行，全程无需进入 DFU。

```sh
./tools/update.sh status
```

以 `active=True` 的记录为准。确认它的版本和 `confirmed=True`。如果当前还在试用，先确认或回滚，再发下一个包。

**第二步，上传并试运行。** 下面以从低版本升级到 1.2.2 为例。已有同版本时跳过。如果是自行编译的新版本，运行 `./build.sh` 后使用 `./tools/update.sh test`，默认读取 `build/secure/application.signed.bin`。

```sh
./tools/update.sh test firmware/v1.2.2/application.signed.bin
```

脚本核对签名与 768 KiB 大小限制，通过 MCUmgr 上传到备用槽，设置试用标记并自动复位。看到 `Upgrade complete` 后保持供电，等待双串口重新出现，本板通常需要十余秒。不要在这个阶段重复按复位键。

**第三步，核对试用状态和功能。**

```sh
./tools/update.sh status
./tools/clock.sh
./tools/clock.sh TOUCH
```

在同一条镜像记录中核对目标版本、`active=True`、`confirmed=False`。还可将该记录的 hash 与上传前 imgtool 输出的 Image digest 比较，忽略大小写。检查时间、显示、左右滑动、日期点选，以及选回今天后按钮消失。若异常，跳到回滚步骤。

**第四步，确认保留。** 仅在新版正常时执行。

```sh
./tools/update.sh confirm
./tools/update.sh status
```

目标版本应同时显示 `active=True` 和 `confirmed=True`。可再用 `./tools/update.sh reset` 复位，等串口恢复后重新查询版本。确认后普通复位会继续运行新版。

## 回滚与恢复

- **已试启动但尚未确认**。执行下面的复位命令，等待 MCUboot 换回上一版，再查状态。应用卡死时可单按 RST。没有自动超时复位，等候本身不会触发回滚。
- **已确认的版本出问题**。复位不会自动撤销确认。如果管理口可用，使用同一把密钥将修复后的程序签为更高版本，按日常升级处理。
- **USB 管理口消失**。先等待换槽结束，按 RST 尝试回滚。如果仍无法启动，使用 ISP 进入 ROM DFU。只有确定要放弃全部片内内容时才使用下面的恢复命令。

试用回滚命令如下。

```sh
./tools/update.sh reset
# 等待设备重新枚举
./tools/update.sh status
```

彻底恢复会清除 **整个 2 MiB 片内 Flash**，包括两个槽的残留状态、旧固件和可能存在的数据。先核对序列号和完整包。输入 `ERASE` 后才会执行。这个全擦分支未在当前正常工作的板上做破坏性实测。

```sh
./tools/flash.sh --recover firmware/v1.2.2/factory.bin
```

恢复后重新执行串口检查和校时。切勿将完整包发到管理口，也不要把应用包直接刷到 `0x08000000`，那会覆盖 MCUboot。

## 排错速查

| 现象 | 检查 |
| --- | --- |
| 找不到 DFU | 数据线、USB 口、ISP 操作、序列号和 `alt=0`。正常运行时只有串口 |
| 管理口超时 | 检查 `if02`、权限、端口占用和重新枚举。早期 1.0.0 可能提示参数查询 ENOTSUP，以后续镜像查询结果为准 |
| 未启动目标版本 | 查看活动版本和哈希，核对签名密钥、版本号、分区和文件类型，暂缓确认 |
| `ERR UNSET` | 执行 `./tools/clock.sh sync`，检查备用电池 |
| `ERR TOUCH` | 断电后检查 FPC 方向和插接，再上电查询 |
