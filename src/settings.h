#pragma once
#include <stdbool.h>
#include <stdint.h>

#define BRIGHTNESS_MAX 10
#define IDLE_TIMEOUT_MAX 3600

struct settings {
	uint8_t brightness;
	uint16_t idle_seconds;
	uint8_t reminder_enabled;
	uint8_t reminder_hour;
	uint8_t reminder_minute;
};

extern struct settings settings;

bool settings_valid(const struct settings *s);
