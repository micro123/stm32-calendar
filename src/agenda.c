#include "agenda.h"
#include "control.h"
#include "state.h"
#include <stdio.h>
#include <string.h>

struct agenda agenda;
static const char *const types[] = {"ONCE", "YEAR", "LUNAR"};

static struct date origin(const struct event *e)
{
	return (struct date){e->year, e->month, e->day};
}

/* Limit the display width and reject truncated, non-canonical or unsupported UTF-8. */
bool event_title_valid(const char *s)
{
	const unsigned char *p = (const unsigned char *)s;
	int width = 0;
	size_t len = strlen(s);
	if (!len || *p == ' ' || s[len - 1] == ' ') {
		return false;
	}
	while (*p) {
		uint32_t c = *p++;
		if (c >= 32 && c <= 126) {
			width++;
		} else if (c >= 0xe0 && c <= 0xef && (p[0] & 0xc0) == 0x80 &&
			   (p[1] & 0xc0) == 0x80) {
			c = ((c & 15) << 12) | ((p[0] & 63) << 6) | (p[1] & 63);
			if (c < 0x800 || !title_glyph(c)) {
				return false;
			}
			p += 2;
			width += 2;
		} else {
			return false;
		}
	}
	return width <= 16;
}

bool event_valid(const struct event *e)
{
	return valid_date(origin(e)) && e->repeat <= LUNAR &&
	       memchr(e->title, 0, sizeof(e->title)) && event_title_valid(e->title);
}

bool event_matches(const struct event *e, struct date day)
{
	if (!e->year || !valid_date(day) || days_between(origin(e), day) < 0) {
		return false;
	}
	if (e->repeat == LUNAR) {
		struct date a = lunar(origin(e)), b = lunar(day);
		return a.day == b.day && b.month == (a.month < 0 && a.year != b.year ? -a.month : a.month);
	}
	return (e->repeat == YEARLY || e->year == day.year) && e->month == day.month &&
	       e->day == day.day;
}

int agenda_matches(struct date day, const char **titles, int max)
{
	int n = 0;
	for (int i = 0; i < EVENT_COUNT; i++) {
		const struct event *e = &agenda.items[i];
		if (!event_matches(e, day)) {
			continue;
		}
		if (n < max) {
			titles[n] = e->title;
		}
		n++;
	}
	return n;
}

static struct date due(const struct event *e, struct date today)
{
	struct date d = origin(e);
	if (!valid_date(today) || e->repeat == ONCE || days_between(today, d) >= 0) {
		return d;
	}
	if (e->repeat == LUNAR) {
		return next_lunar(d, today);
	}
	for (d.year = today.year; d.year <= 2099; d.year++) {
		if (valid_date(d) && days_between(today, d) >= 0) {
			return d;
		}
	}
	return (struct date){0};
}

/* Upcoming first, followed by past entries (most recent first). */
static int rank(struct occurrence o)
{
	return !o.date.year ? 80000 : o.days < 0 ? 40000 - o.days : o.days;
}

int agenda_sorted(struct date today, struct occurrence out[EVENT_COUNT])
{
	int count = 0;
	for (int i = 0; i < EVENT_COUNT; i++) {
		const struct event *e = &agenda.items[i];
		if (!e->year) {
			continue;
		}
		struct date d = due(e, today);
		struct occurrence o = {i, d, valid_date(today) && d.year ? days_between(today, d) : 0};
		int j = count++;
		while (j && rank(out[j - 1]) > rank(o)) {
			out[j] = out[j - 1];
			j--;
		}
		out[j] = o;
	}
	return count;
}

const char *agenda_add(struct date d, int repeat, const char *title, int *index)
{
	struct agenda next = agenda;
	struct event e = {d.year, d.month, d.day, repeat, {0}};
	if (!valid_date(d) || (unsigned)repeat > LUNAR) {
		return "ERR INPUT";
	}
	if (strlen(title) >= sizeof(e.title) || !event_title_valid(title)) {
		return "ERR TITLE";
	}
	strcpy(e.title, title);
	int slot = -1;
	for (int i = 0; i < EVENT_COUNT; i++) {
		if (!memcmp(&e, &next.items[i], sizeof(e))) {
			return "ERR DUPLICATE";
		}
		if (!next.items[i].year && slot == -1) {
			slot = i;
		}
	}
	if (slot < 0) {
		return "ERR FULL";
	}
	next.items[slot] = e;
	if (!state_save_agenda(&next)) {
		return "ERR STORAGE";
	}
	agenda = next;
	*index = slot;
	return NULL;
}

const char *agenda_delete(int index)
{
	if ((unsigned)index >= EVENT_COUNT || !agenda.items[index].year) {
		return "ERR MISSING";
	}
	struct agenda next = agenda;
	next.items[index] = (struct event){0};
	if (!state_save_agenda(&next)) {
		return "ERR STORAGE";
	}
	agenda = next;
	return NULL;
}

static int parse_id(const char *s)
{
	int n = 0;
	if (!*s || *s == '0') {
		return -1;
	}
	while (*s) {
		if (*s < '0' || *s > '9' || n > EVENT_COUNT) {
			return -1;
		}
		n = n * 10 + *s++ - '0';
	}
	return n <= EVENT_COUNT ? n - 1 : -1;
}

/* Returns true only after a successful mutation. */
bool agenda_command(const char *line, struct date today, char *buf, size_t size)
{
	const char *err = "ERR INPUT";
	struct occurrence list[EVENT_COUNT];
	int count = agenda_sorted(today, list);
	if (!strcmp(line, "EVENT LIST")) {
		size_t used = snprintf(buf, size, "OK %s COUNT %d IDS", agenda_writable ? "READY" : "LOCKED", count);
		for (int i = 0; i < count && used < size; i++) {
			used += snprintf(buf + used, size - used, " %d", list[i].index + 1);
		}
		return false;
	}
	if (!strcmp(line, "EVENT CLEAR")) {
		int removed = 0;
		for (int i = 0; i < EVENT_COUNT; i++) {
			removed += agenda.items[i].year != 0;
		}
		if (!removed) {
			snprintf(buf, size, "OK");
			return false;
		}
		struct agenda empty = {0};
		if (!state_save_agenda(&empty)) {
			snprintf(buf, size, "ERR STORAGE");
			return false;
		}
		agenda = empty;
		snprintf(buf, size, "OK");
		return true;
	}
	if (!strncmp(line, "EVENT GET ", 10)) {
		int id = parse_id(line + 10);
		for (int i = 0; i < count; i++) {
			if (list[i].index != id) {
				continue;
			}
			const struct event *e = &agenda.items[id];
			struct date d = list[i].date;
			char delta[48] = "UNSET";
			if (valid_date(today)) {
				if (d.year) {
					snprintf(delta, sizeof(delta), "%04d-%02d-%02d DAYS %d", d.year, d.month, d.day, list[i].days);
				} else {
					strcpy(delta, "END");
				}
			}
			snprintf(buf, size, "OK %d %04u-%02u-%02u %s DUE %s TITLE %s", id + 1,
				 e->year, e->month, e->day, types[e->repeat], delta, e->title);
			return false;
		}
		err = "ERR MISSING";
	} else if (!strncmp(line, "EVENT DEL ", 10)) {
		err = agenda_delete(parse_id(line + 10));
	} else if (!strncmp(line, "EVENT ADD ", 10) && strlen(line) > 21 && line[20] == ' ') {
		char date[16] = "SHOW ";
		memcpy(date + 5, line + 10, 10);
		struct command c = parse(date);
		const char *kind = line + 21;
		for (int i = ONCE; i <= LUNAR && c.action == CMD_SHOW; i++) {
			size_t n = strlen(types[i]);
			if (!strncmp(kind, types[i], n) && kind[n] == ' ') {
				int id;
				err = agenda_add(c.date, i, kind + n + 1, &id);
				if (!err) {
					snprintf(buf, size, "OK %d", id + 1);
					return true;
				}
				break;
			}
		}
	}
	snprintf(buf, size, "%s", err ? err : "OK");
	return !err;
}
