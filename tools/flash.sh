#!/usr/bin/env bash
# First installation or explicit recovery only. Routine upgrades use update.sh.
set -euo pipefail
cd "$(dirname "$0")/.."
mode=install
case ${1:-} in
    --check) mode=check; shift ;;
    --recover) mode=recover; shift ;;
esac
if (( $# > 1 )) || [[ ${1:-} == -* ]]; then
    echo 'Usage: tools/flash.sh [--check | --recover] [path/to/factory.bin]' >&2
    exit 2
fi
if (( $# == 0 )); then
    ./build.sh
    source "${ZEPHYR_WORKSPACE:-$HOME/Zephyr}/.venv/bin/activate"
    file=build/secure/factory.bin
else
    export PATH="$PWD/.venv/bin:$PATH"
    file=$1
fi
dir=$(mktemp -d)
trap 'rm -f "$dir"/{image,verify,application.signed}.bin; rmdir "$dir"' EXIT
cp -- "$file" "$dir/image.bin"
cp -- "$(dirname "$file")/application.signed.bin" "$dir/"
python3 tools/factory.py --check "$dir/image.bin" "${CALENDAR_KEY:-$PWD/keys/signing.pem}"
if [[ $mode == check ]]; then exit 0; fi
dfu=${DFU_UTIL:-.tools/usr/bin/dfu-util}
if [[ ! -x "$dfu" ]]; then dfu=$(command -v dfu-util); fi
serial=${DFU_SERIAL:-200364500000}
cmd=(sudo "$dfu" -d 0483:df11 -S "$serial" -a 0)
"${cmd[@]}" -l | grep -F 'name="@Internal Flash   /0x08000000/16*128Kg"'
address=0x08000000
if [[ $mode == recover ]]; then
    echo "Recovery will erase all 2 MiB of internal flash on $serial."
    read -r -p "Type ERASE to proceed: " answer
    [[ $answer == ERASE ]] || exit 1
    address=0x08000000:mass-erase:force
fi
size=$(stat -c %s "$dir/image.bin")
"${cmd[@]}" -s "$address" -D "$dir/image.bin"
"${cmd[@]}" -s "0x08000000:$size" -U "$dir/verify.bin"
cmp "$dir/image.bin" "$dir/verify.bin"
echo "Verified $size bytes."
if ! "${cmd[@]}" -s 0x08000000:leave; then
    sleep 3
    grep -lx 'STM32H743II Calendar' /sys/bus/usb/devices/*/product || exit 1
fi
