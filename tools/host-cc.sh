#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
workspace="${ZEPHYR_WORKSPACE:-$HOME/Zephyr}"
lv="$workspace/modules/lib/gui/lvgl"
./tools/host-lvgl.sh > build/host-lvgl.log 2>&1 || { tail -30 build/host-lvgl.log; exit 1; }
"$workspace/.venv/bin/python" tools/font.py build/glyphs.inc
cc -std=c11 -Wall -Wextra -Werror -O1 -Isrc -Ibuild -I"$lv/include/lvgl" -I"$lv/include" -I"$lv" \
    -DLV_CONF_PATH="\"$PWD/tests/lv_conf.h\"" -DLV_KCONFIG_IGNORE -DLV_LVGL_H_INCLUDE_SIMPLE \
    "$@" src/calendar.c src/render.c build/lvgl/liblvgl.a -lm
