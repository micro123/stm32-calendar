#pragma once
#include "agenda.h"
#include "alarm.h"
#include "settings.h"
#include "todo.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define STATE_RECORD_SIZE (15 + 7 + EVENT_COUNT * 30 + ALARM_COUNT * 29 + TODO_COUNT * 26)
#define STATE_RECORD_MAX 1536

struct app_state {
	struct agenda agenda;
	struct alarm alarms[ALARM_COUNT];
	struct todo todos[TODO_COUNT];
	struct settings settings;
};

size_t state_encode(uint8_t *out, size_t cap, uint32_t seq, const struct app_state *s);
bool state_decode(const uint8_t *in, size_t len, struct app_state *s, uint32_t *seq);
