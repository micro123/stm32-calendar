#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")/.."
mkdir -p build
python="${ZEPHYR_WORKSPACE:-$HOME/Zephyr}/.venv/bin/python"
"$python" tools/font.py build/glyphs.inc
cc -Isrc -Ibuild tests/preview.c src/calendar.c src/render.c -o build/preview
build/preview "$@" | "$python" -c 'from PIL import Image
import sys
Image.frombytes("RGB",(1024,600),sys.stdin.buffer.read(),"raw","BGR;16").save("build/calendar.png")'
