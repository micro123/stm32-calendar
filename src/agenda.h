#pragma once
#include "calendar.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define EVENT_COUNT 24
enum recurrence { ONCE, YEARLY, LUNAR };
struct event {
	uint16_t year;
	uint8_t month, day, repeat;
	char title[25];
};
struct agenda {
	struct event items[EVENT_COUNT];
};
struct occurrence {
	int index;
	struct date date;
	int days;
};
extern struct agenda agenda;
bool title_glyph(uint32_t cp);
bool event_title_valid(const char *s);
bool event_valid(const struct event *e);
bool event_matches(const struct event *e, struct date day);
int agenda_sorted(struct date today, struct occurrence out[EVENT_COUNT]);
int agenda_matches(struct date day, const char **titles, int max);
const char *agenda_add(struct date d, int repeat, const char *title, int *index);
const char *agenda_delete(int index);
bool agenda_command(const char *line, struct date today, char *buf, size_t size);
