#include "alarm.h"
#include "agenda.h"
#include "state.h"
#include <stdio.h>
#include <string.h>

struct alarm alarms[ALARM_COUNT];
static int last_minute = -1;

bool alarm_empty(const struct alarm *a)
{
	return !a->hour && !a->minute && !a->mask && !a->enabled && !a->title[0];
}

bool alarm_valid(const struct alarm *a)
{
	return a->hour <= 23 && a->minute <= 59 && a->mask &&
	       memchr(a->title, 0, sizeof(a->title)) && event_title_valid(a->title);
}

int alarm_due_count(void)
{
	int n = 0;
	for (int i = 0; i < ALARM_COUNT; i++) {
		if (!alarm_empty(&alarms[i])) {
			n++;
		}
	}
	return n;
}

int alarm_poll(struct date today, int hour, int minute)
{
	if (!valid_date(today) || hour < 0 || hour > 23 || minute < 0 || minute > 59) {
		last_minute = -1;
		return -1;
	}
	int stamp = days_between((struct date){2000, 1, 1}, today) * 1440 + hour * 60 + minute;
	if (stamp == last_minute) {
		return -1;
	}
	last_minute = stamp;
	int wday = weekday(today);
	for (int i = 0; i < ALARM_COUNT; i++) {
		const struct alarm *a = &alarms[i];
		if (!alarm_empty(a) && a->enabled && a->hour == hour && a->minute == minute &&
		    (a->mask & (1U << wday))) {
			return i;
		}
	}
	return -1;
}

static int parse_id(const char *s)
{
	int n = 0;
	if (!*s || *s == '0') {
		return -1;
	}
	while (*s) {
		if (*s < '0' || *s > '9' || n > ALARM_COUNT) {
			return -1;
		}
		n = n * 10 + *s++ - '0';
	}
	return n <= ALARM_COUNT ? n - 1 : -1;
}

const char *alarm_add(int hour, int minute, int mask, const char *title, int *index)
{
	if (hour < 0 || hour > 23 || minute < 0 || minute > 59 || !mask || mask > 0x7f) {
		return "ERR INPUT";
	}
	struct alarm e = {.hour = hour, .minute = minute, .mask = mask, .enabled = 1, {0}};
	if (strlen(title) >= sizeof(e.title) || !event_title_valid(title)) {
		return "ERR TITLE";
	}
	strcpy(e.title, title);
	int slot = -1;
	for (int i = 0; i < ALARM_COUNT; i++) {
		if (!memcmp(&e, &alarms[i], sizeof(e))) {
			return "ERR DUPLICATE";
		}
		if (alarm_empty(&alarms[i]) && slot == -1) {
			slot = i;
		}
	}
	if (slot < 0) {
		return "ERR FULL";
	}
	struct alarm next[ALARM_COUNT];
	memcpy(next, alarms, sizeof(next));
	next[slot] = e;
	if (!state_save_alarms(next)) {
		return "ERR STORAGE";
	}
	memcpy(alarms, next, sizeof(next));
	*index = slot;
	last_minute = -1;
	return NULL;
}

const char *alarm_delete(int index)
{
	if ((unsigned)index >= ALARM_COUNT || alarm_empty(&alarms[index])) {
		return "ERR MISSING";
	}
	struct alarm next[ALARM_COUNT];
	memcpy(next, alarms, sizeof(next));
	next[index] = (struct alarm){0};
	if (!state_save_alarms(next)) {
		return "ERR STORAGE";
	}
	memcpy(alarms, next, sizeof(next));
	return NULL;
}

const char *alarm_enable(int index, bool enabled)
{
	if ((unsigned)index >= ALARM_COUNT || alarm_empty(&alarms[index])) {
		return "ERR MISSING";
	}
	struct alarm next[ALARM_COUNT];
	memcpy(next, alarms, sizeof(next));
	next[index].enabled = enabled;
	if (!state_save_alarms(next)) {
		return "ERR STORAGE";
	}
	memcpy(alarms, next, sizeof(next));
	last_minute = -1;
	return NULL;
}

static bool parse_time(const char *s, int *hour, int *minute)
{
	if (!((s[0] >= '0' && s[0] <= '9') && (s[1] >= '0' && s[1] <= '9') && s[2] == ':' &&
	      (s[3] >= '0' && s[3] <= '9') && (s[4] >= '0' && s[4] <= '9') &&
	      (s[5] == ' ' || s[5] == 0))) {
		return false;
	}
	*hour = (s[0] - '0') * 10 + s[1] - '0';
	*minute = (s[3] - '0') * 10 + s[4] - '0';
	return *hour <= 23 && *minute <= 59;
}

static int parse_mask(const char *s)
{
	if (!strncmp(s, "DAILY", 5) && (s[5] == ' ' || s[5] == 0)) {
		return 0x7f;
	}
	int mask = 0;
	for (int i = 0; i < 7; i++) {
		if (s[i] == '1') {
			mask |= 1 << i;
		} else if (s[i] != '0') {
			return 0;
		}
	}
	return (s[7] == ' ' || s[7] == 0) ? mask : 0;
}

bool alarm_command(const char *line, char *buf, size_t size)
{
	const char *err = "ERR INPUT";
	if (!strcmp(line, "ALARM LIST")) {
		size_t used = snprintf(buf, size, "OK %s COUNT %d IDS", agenda_writable ? "READY" : "LOCKED",
				       alarm_due_count());
		for (int i = 0; i < ALARM_COUNT; i++) {
			if (!alarm_empty(&alarms[i]) && used < size) {
				used += snprintf(buf + used, size - used, " %d", i + 1);
			}
		}
		return false;
	}
	if (!strcmp(line, "ALARM CLEAR")) {
		if (!alarm_due_count()) {
			snprintf(buf, size, "OK");
			return false;
		}
		struct alarm empty[ALARM_COUNT] = {0};
		if (!state_save_alarms(empty)) {
			snprintf(buf, size, "ERR STORAGE");
			return false;
		}
		memcpy(alarms, empty, sizeof(empty));
		last_minute = -1;
		snprintf(buf, size, "OK");
		return true;
	}
	if (!strncmp(line, "ALARM GET ", 10)) {
		int id = parse_id(line + 10);
		if ((unsigned)id < ALARM_COUNT && !alarm_empty(&alarms[id])) {
			const struct alarm *a = &alarms[id];
			snprintf(buf, size, "OK %d %02u:%02u MASK %c%c%c%c%c%c%c ENABLED %d TITLE %s",
				 id + 1, a->hour, a->minute,
				 (a->mask & 1) ? '1' : '0', (a->mask & 2) ? '1' : '0',
				 (a->mask & 4) ? '1' : '0', (a->mask & 8) ? '1' : '0',
				 (a->mask & 16) ? '1' : '0', (a->mask & 32) ? '1' : '0',
				 (a->mask & 64) ? '1' : '0', a->enabled, a->title);
			return false;
		}
		err = "ERR MISSING";
	} else if (!strncmp(line, "ALARM DEL ", 10)) {
		err = alarm_delete(parse_id(line + 10));
	} else if (!strncmp(line, "ALARM ON ", 9)) {
		err = alarm_enable(parse_id(line + 9), true);
	} else if (!strncmp(line, "ALARM OFF ", 10)) {
		err = alarm_enable(parse_id(line + 10), false);
	} else if (!strncmp(line, "ALARM ADD ", 10)) {
		const char *p = line + 10;
		int hour, minute;
		if (parse_time(p, &hour, &minute) && p[5] == ' ') {
			const char *m = p + 6;
			int mask = parse_mask(m);
			const char *title = m + 5;
			if (!strncmp(m, "DAILY", 5)) {
				title = m + 5;
			} else {
				title = m + 7;
			}
			if (mask && *title == ' ') {
				int id;
				err = alarm_add(hour, minute, mask, title + 1, &id);
				if (!err) {
					snprintf(buf, size, "OK %d", id + 1);
					return true;
				}
			}
		}
	}
	snprintf(buf, size, "%s", err ? err : "OK");
	return !err;
}
