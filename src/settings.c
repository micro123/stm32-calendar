#include "settings.h"

struct settings settings = {.brightness = BRIGHTNESS_MAX,
			    .idle_seconds = 0,
			    .reminder_enabled = 0,
			    .reminder_hour = 9,
			    .reminder_minute = 0};

bool settings_valid(const struct settings *s)
{
	return s->brightness >= 1 && s->brightness <= BRIGHTNESS_MAX &&
	       s->idle_seconds <= IDLE_TIMEOUT_MAX && s->reminder_enabled <= 1 &&
	       s->reminder_hour <= 23 && s->reminder_minute <= 59;
}
