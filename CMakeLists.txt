cmake_minimum_required(VERSION 3.28.0)
list(APPEND BOARD_ROOT ${CMAKE_CURRENT_SOURCE_DIR})
find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(h743_calendar)
target_sources(app PRIVATE src/main.c src/calendar.c src/control.c src/usb.c src/gesture.c src/touch.c src/storage.c src/sdcard.c src/sd_layout.c src/agenda.c src/alarm.c src/todo.c src/settings.c src/state.c src/state_codec.c src/text_format.c src/backlight.c)

set(FONT_FILE ${CMAKE_CURRENT_BINARY_DIR}/glyphs.inc)
add_custom_command(OUTPUT ${FONT_FILE}
  COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/tools/font.py ${FONT_FILE}
  DEPENDS tools/font.py VERBATIM)
target_sources(app PRIVATE src/render.c ${FONT_FILE})
target_include_directories(app PRIVATE ${CMAKE_CURRENT_BINARY_DIR})
