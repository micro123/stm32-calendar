#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")/.."
mkdir -p build
"${ZEPHYR_WORKSPACE:-$HOME/Zephyr}/.venv/bin/python" tools/font.py build/glyphs.inc
cc -std=c11 -Wall -Wextra -Werror -O1 -fsanitize=address,undefined -Isrc -Ibuild \
   tests/calendar_test.c src/calendar.c src/control.c src/render.c -o build/calendar_test
build/calendar_test
cc -std=c11 -Wall -Wextra -Werror -O1 -fsanitize=address,undefined -Isrc \
   tests/gesture_test.c src/gesture.c src/calendar.c -o build/gesture_test
build/gesture_test
