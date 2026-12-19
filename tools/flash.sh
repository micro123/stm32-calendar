#!/usr/bin/env bash
# First installation only. For routine upgrades use MCUmgr.
set -euo pipefail
cd "$(dirname "$0")/.."
dfu=${DFU_UTIL:-.tools/usr/bin/dfu-util}
if [[ ! -x "$dfu" ]]; then dfu=$(command -v dfu-util); fi
serial=${DFU_SERIAL:-200364500000}
cmd=(sudo "$dfu" -d 0483:df11 -S "$serial" -a 0)
"${cmd[@]}" -l | grep -F 'name="@Internal Flash   /0x08000000/16*128Kg"'
./build.sh
dir=$(mktemp -d)
trap 'rm -f "$dir"/{image,verify}.bin; rmdir "$dir"' EXIT
cp build/secure/factory.bin "$dir/image.bin"
size=$(stat -c %s "$dir/image.bin")
"${cmd[@]}" -s 0x08000000 -D "$dir/image.bin"
"${cmd[@]}" -s "0x08000000:$size" -U "$dir/verify.bin"
cmp "$dir/image.bin" "$dir/verify.bin"
echo "Verified $size bytes."
if ! "${cmd[@]}" -s 0x08000000:leave; then
    sleep 3
    grep -lx 'STM32H743II Calendar' /sys/bus/usb/devices/*/product || exit 1
fi
