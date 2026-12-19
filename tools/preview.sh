#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build
python="${ZEPHYR_WORKSPACE:-$HOME/Zephyr}/.venv/bin/python"
./tools/host-cc.sh tests/preview.c -o build/preview
build/preview "$@" | "$python" -c 'from PIL import Image
import sys
Image.frombytes("RGB",(1024,600),sys.stdin.buffer.read(),"raw","BGR;16").save("build/calendar.png")'
