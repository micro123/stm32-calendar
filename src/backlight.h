#pragma once
#include <stdint.h>

void backlight_init(void);
void backlight_set_level(uint8_t level);
uint8_t backlight_get_level(void);
