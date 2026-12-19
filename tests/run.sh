#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build
./tools/host-cc.sh -fsanitize=address,undefined tests/calendar_test.c src/control.c src/gesture.c -o build/calendar_test
build/calendar_test
cc -std=c11 -Wall -Wextra -Werror -O1 -fsanitize=address,undefined -Isrc \
   tests/gesture_test.c src/gesture.c src/calendar.c -o build/gesture_test
build/gesture_test
./tools/host-cc.sh -fsanitize=address,undefined tests/ui_test.c src/gesture.c -o build/ui_test
build/ui_test
echo "Gesture and LVGL pointer tests passed"
cc -std=c11 -Wall -Wextra -Werror -O1 -fsanitize=address,undefined -Isrc \
   tests/sd_layout_test.c src/sd_layout.c -o build/sd_layout_test
build/sd_layout_test
cc -std=c11 -Wall -Wextra -Werror -O1 -fsanitize=address,undefined -Isrc \
   tests/state_test.c src/calendar.c src/control.c src/agenda.c src/alarm.c \
   src/todo.c src/settings.c src/state_codec.c src/text_format.c -o build/state_test
build/state_test
