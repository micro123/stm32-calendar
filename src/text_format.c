#include "text_format.h"
#include <stdio.h>
#include <string.h>

static const char *const event_types[] = {"ONCE", "YEAR", "LUNAR"};

static bool parse_number(const char *p, size_t len, int max, int *value)
{
	int n = 0;
	if (!len) {
		return false;
	}
	for (size_t i = 0; i < len; i++) {
		if (p[i] < '0' || p[i] > '9') {
			return false;
		}
		n = n * 10 + p[i] - '0';
		if (n > max) {
			return false;
		}
	}
	*value = n;
	return true;
}

static bool parse_date(const char *s, struct date *date)
{
	if (s[4] != '-' || s[7] != '-') {
		return false;
	}
	int y, m, d;
	if (!parse_number(s, 4, 2099, &y) || !parse_number(s + 5, 2, 12, &m) ||
	    !parse_number(s + 8, 2, 31, &d)) {
		return false;
	}
	struct date value = {y, m, d};
	if (!valid_date(value)) {
		return false;
	}
	*date = value;
	return true;
}

static bool parse_time(const char *s, uint8_t *hour, uint8_t *minute)
{
	if (s[2] != ':') {
		return false;
	}
	int h, m;
	if (!parse_number(s, 2, 23, &h) || !parse_number(s + 3, 2, 59, &m)) {
		return false;
	}
	*hour = h;
	*minute = m;
	return true;
}

static bool parse_mask(const char *s, uint8_t *mask)
{
	if (!strncmp(s, "DAILY", 5)) {
		if (s[5] != ' ' && s[5] != 0) {
			return false;
		}
		*mask = 0x7f;
		return true;
	}
	uint8_t value = 0;
	for (int i = 0; i < 7; i++) {
		if (s[i] == '1') {
			value |= 1 << i;
		} else if (s[i] != '0') {
			return false;
		}
	}
	if (!value || (s[7] != ' ' && s[7] != 0)) {
		return false;
	}
	*mask = value;
	return true;
}

size_t text_format_export(char *out, size_t cap, const struct app_state *st)
{
	if (cap < 32) {
		return 0;
	}
	size_t used = 0;
#define APPEND(...)                                                                              \
	do {                                                                                     \
		int n_ = snprintf(out + used, cap - used, __VA_ARGS__);                          \
		if (n_ < 0 || (size_t)n_ >= cap - used) {                                        \
			return 0;                                                                \
		}                                                                                \
		used += (size_t)n_;                                                              \
	} while (0)
	APPEND("# STM32 Calendar Text v1\n");
	APPEND("LIGHT %u\n", st->settings.brightness);
	APPEND("TIMEOUT %u\n", st->settings.idle_seconds);
	if (st->settings.reminder_enabled) {
		APPEND("REMIND %02u:%02u\n", st->settings.reminder_hour,
		       st->settings.reminder_minute);
	} else {
		APPEND("REMIND OFF\n");
	}
	for (int i = 0; i < EVENT_COUNT; i++) {
		const struct event *e = &st->agenda.items[i];
		if (e->year) {
			APPEND("EVENT %04u-%02u-%02u %s %s\n", e->year, e->month, e->day,
			       event_types[e->repeat], e->title);
		}
	}
	for (int i = 0; i < ALARM_COUNT; i++) {
		const struct alarm *a = &st->alarms[i];
		if (alarm_empty(a)) {
			continue;
		}
		if (a->mask == 0x7f) {
			APPEND("ALARM %02u:%02u DAILY %s\n", a->hour, a->minute, a->title);
		} else {
			APPEND("ALARM %02u:%02u %c%c%c%c%c%c%c %s\n", a->hour, a->minute,
			       (a->mask & 1) ? '1' : '0', (a->mask & 2) ? '1' : '0',
			       (a->mask & 4) ? '1' : '0', (a->mask & 8) ? '1' : '0',
			       (a->mask & 16) ? '1' : '0', (a->mask & 32) ? '1' : '0',
			       (a->mask & 64) ? '1' : '0', a->title);
		}
	}
	for (int i = 0; i < TODO_COUNT; i++) {
		const struct todo *t = &st->todos[i];
		if (!todo_empty(t)) {
			APPEND("TODO %u %s\n", t->done, t->title);
		}
	}
#undef APPEND
	return used;
}

static bool parse_line(const char *line, struct app_state *st)
{
	if (!strncmp(line, "LIGHT ", 6)) {
		int value;
		if (!parse_number(line + 6, strlen(line + 6), 10, &value) || value < 1) {
			return false;
		}
		st->settings.brightness = value;
		return true;
	}
	if (!strncmp(line, "TIMEOUT ", 8)) {
		int value;
		if (!parse_number(line + 8, strlen(line + 8), 3600, &value)) {
			return false;
		}
		st->settings.idle_seconds = value;
		return true;
	}
	if (!strncmp(line, "REMIND ", 7)) {
		const char *value = line + 7;
		if (!strcmp(value, "OFF")) {
			st->settings.reminder_enabled = 0;
			return true;
		}
		if (strlen(value) != 5 ||
		    !parse_time(value, &st->settings.reminder_hour, &st->settings.reminder_minute)) {
			return false;
		}
		st->settings.reminder_enabled = 1;
		return true;
	}
	if (!strncmp(line, "EVENT ", 6)) {
		const char *p = line + 6;
		if (strlen(p) < 16 || p[10] != ' ') {
			return false;
		}
		struct date d;
		if (!parse_date(p, &d)) {
			return false;
		}
		const char *kind = p + 11;
		int repeat = -1;
		for (int i = 0; i < 3; i++) {
			size_t n = strlen(event_types[i]);
			if (!strncmp(kind, event_types[i], n) && kind[n] == ' ') {
				repeat = i;
				kind += n + 1;
				break;
			}
		}
		if (repeat < 0 || !event_title_valid(kind) || strlen(kind) >= 25) {
			return false;
		}
		struct event e = {d.year, d.month, d.day, repeat, {0}};
		strcpy(e.title, kind);
		int slot = -1;
		for (int i = 0; i < EVENT_COUNT; i++) {
			if (!memcmp(&e, &st->agenda.items[i], sizeof(e))) {
				return false;
			}
			if (!st->agenda.items[i].year && slot < 0) {
				slot = i;
			}
		}
		if (slot < 0) {
			return false;
		}
		st->agenda.items[slot] = e;
		return true;
	}
	if (!strncmp(line, "ALARM ", 6)) {
		const char *p = line + 6;
		if (strlen(p) < 13 || p[5] != ' ') {
			return false;
		}
		uint8_t hour, minute, mask;
		if (!parse_time(p, &hour, &minute) || !parse_mask(p + 6, &mask)) {
			return false;
		}
		const char *title = p + 6 + (p[6] == 'D' ? 5 : 7);
		if (*title != ' ' || !event_title_valid(title + 1) || strlen(title + 1) >= 25) {
			return false;
		}
		struct alarm a = {.hour = hour, .minute = minute, .mask = mask, .enabled = 1, {0}};
		strcpy(a.title, title + 1);
		int slot = -1;
		for (int i = 0; i < ALARM_COUNT; i++) {
			if (!memcmp(&a, &st->alarms[i], sizeof(a))) {
				return false;
			}
			if (alarm_empty(&st->alarms[i]) && slot < 0) {
				slot = i;
			}
		}
		if (slot < 0) {
			return false;
		}
		st->alarms[slot] = a;
		return true;
	}
	if (!strncmp(line, "TODO ", 5)) {
		const char *p = line + 5;
		if ((p[0] != '0' && p[0] != '1') || p[1] != ' ') {
			return false;
		}
		const char *title = p + 2;
		if (!*title || strlen(title) >= 25 || !event_title_valid(title)) {
			return false;
		}
		struct todo t = {.done = p[0] - '0', .title = {0}};
		strcpy(t.title, title);
		int slot = -1;
		for (int i = 0; i < TODO_COUNT; i++) {
			if (!todo_empty(&st->todos[i]) && !strcmp(st->todos[i].title, title)) {
				return false;
			}
			if (todo_empty(&st->todos[i]) && slot < 0) {
				slot = i;
			}
		}
		if (slot < 0) {
			return false;
		}
		st->todos[slot] = t;
		return true;
	}
	return false;
}

bool text_format_parse(const char *text, size_t len, struct app_state *st)
{
	struct app_state tmp;
	memset(&tmp, 0, sizeof(tmp));
	tmp.settings.brightness = BRIGHTNESS_MAX;
	tmp.settings.idle_seconds = 0;
	tmp.settings.reminder_enabled = 0;
	tmp.settings.reminder_hour = 9;
	tmp.settings.reminder_minute = 0;
	size_t pos = 0;
	char line[128];
	while (pos < len) {
		size_t end = pos;
		while (end < len && text[end] != '\n' && text[end] != '\r') {
			end++;
		}
		size_t line_len = end - pos;
		if (line_len >= sizeof(line)) {
			return false;
		}
		memcpy(line, text + pos, line_len);
		line[line_len] = 0;
		while (pos < len && (text[pos] != '\n' && text[pos] != '\r')) {
			pos++;
		}
		if (pos < len) {
			char term = text[pos++];
			if (term == '\r' && pos < len && text[pos] == '\n') {
				pos++;
			}
		}
		if (line_len && line[0] != '#' && !parse_line(line, &tmp)) {
			return false;
		}
	}
	if (!settings_valid(&tmp.settings)) {
		return false;
	}
	*st = tmp;
	return true;
}
