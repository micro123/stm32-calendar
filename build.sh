#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")"
workspace="${ZEPHYR_WORKSPACE:-$HOME/Zephyr}"
source "$workspace/.venv/bin/activate"
export ZEPHYR_BASE="$workspace/zephyr"
key="${CALENDAR_KEY:-$PWD/keys/signing.pem}"
if [[ ! -f "$key" ]]; then
    echo "Missing signing key: $key. Restore it or run tools/new-key.sh for a new installation." >&2
    exit 1
fi
west build --sysbuild -b h743ii_usb -d build/secure . "$@" -- \
    -DBOARD_ROOT="$PWD" -DSB_CONFIG_BOOT_SIGNATURE_KEY_FILE="\"$key\""
python tools/factory.py "$key"
