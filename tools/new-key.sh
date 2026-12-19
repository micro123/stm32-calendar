#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")/.."
umask 077
key="${CALENDAR_KEY:-$PWD/keys/signing.pem}"
mkdir -p "$(dirname "$key")"
if [[ -e "$key" ]]; then echo "Key already exists, refusing to overwrite" >&2; exit 1; fi
"${ZEPHYR_WORKSPACE:-$HOME/Zephyr}/.venv/bin/imgtool" keygen -k "$key" -t ecdsa-p256
