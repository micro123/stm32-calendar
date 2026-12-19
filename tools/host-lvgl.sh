#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
lv="${ZEPHYR_WORKSPACE:-$HOME/Zephyr}/modules/lib/gui/lvgl"
cmake -G Ninja -S "$lv" -B build/lvgl -DLV_BUILD_CONF_PATH="$PWD/tests/lv_conf.h" \
    -DCONFIG_LV_BUILD_DEMOS=OFF -DCONFIG_LV_BUILD_EXAMPLES=OFF -DCONFIG_LV_USE_THORVG=OFF \
    -DLV_FETCH_DEPENDENCIES=OFF -DLV_BUILD_INSTALL=OFF
cmake --build build/lvgl --target lvgl -j 5
