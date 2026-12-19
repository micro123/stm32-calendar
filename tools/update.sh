#!/usr/bin/env bash
# Management port is the second USB function. Never send SMP frames to the calendar UART.
set -euo pipefail
cd "$(dirname "$0")/.."
port=${SMP_PORT:-/dev/serial/by-id/usb-Zephyr_Project_STM32H743II_Calendar_37333633303351140047002F-if02}
if [[ ! -c "$port" ]]; then
    echo "Calendar management port unavailable. Check /dev/serial/by-id/ or set SMP_PORT." >&2
    exit 1
fi
manager=(.venv/bin/smpmgr --port "$port" --timeout 30 --line-buffers 12)
case ${1:-status} in
    status) "${manager[@]}" image state-read ;;
    test)
        file=${2:-build/secure/application.signed.bin}
        .venv/bin/imgtool verify \
            -k "${CALENDAR_KEY:-$PWD/keys/signing.pem}" "$file"
        [[ $(stat -c %s "$file") -le 786432 ]] || { echo 'Image too large' >&2; exit 1; }
        "${manager[@]}" upgrade "$file" ;;
    confirm) "${manager[@]}" image state-write --confirm ;;
    reset) "${manager[@]}" os reset ;;
    *) echo 'Usage: tools/update.sh status | test [signed.bin] | confirm | reset' >&2; exit 2 ;;
esac
