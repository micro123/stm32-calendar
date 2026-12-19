#pragma once
#include "calendar.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define ALARM_COUNT 8
struct alarm {
	uint8_t hour, minute, mask;
	uint8_t enabled;
	char title[25];
};
extern struct alarm alarms[ALARM_COUNT];

bool alarm_valid(const struct alarm *a);
bool alarm_empty(const struct alarm *a);
int alarm_poll(struct date today, int hour, int minute);
int alarm_due_count(void);
const char *alarm_add(int hour, int minute, int mask, const char *title, int *index);
const char *alarm_delete(int index);
const char *alarm_enable(int index, bool enabled);
bool alarm_command(const char *line, char *buf, size_t size);
