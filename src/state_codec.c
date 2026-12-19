#include "state_codec.h"
#include <string.h>

#define HEADER_SIZE 15
#define EVENT_SIZE  30
#define ALARM_SIZE  29
#define TODO_SIZE   26
#define V1_SETTINGS_SIZE 4
#define V2_SETTINGS_SIZE 7
#define V1_PAYLOAD_SIZE (V1_SETTINGS_SIZE + EVENT_COUNT * EVENT_SIZE + ALARM_COUNT * ALARM_SIZE)
#define V2_PAYLOAD_SIZE (V2_SETTINGS_SIZE + EVENT_COUNT * EVENT_SIZE + ALARM_COUNT * ALARM_SIZE + \
			 TODO_COUNT * TODO_SIZE)
#define V1_RECORD_SIZE (HEADER_SIZE + V1_PAYLOAD_SIZE)
#define V2_RECORD_SIZE (HEADER_SIZE + V2_PAYLOAD_SIZE)

_Static_assert(V2_RECORD_SIZE == STATE_RECORD_SIZE, "record layout mismatch");

static const uint8_t magic[4] = {'C', 'A', 'L', '1'};

static void put16(uint8_t *p, uint16_t v)
{
	p[0] = v;
	p[1] = v >> 8;
}

static uint16_t get16(const uint8_t *p)
{
	return p[0] | ((uint16_t)p[1] << 8);
}

static void put32(uint8_t *p, uint32_t v)
{
	p[0] = v;
	p[1] = v >> 8;
	p[2] = v >> 16;
	p[3] = v >> 24;
}

static uint32_t get32(const uint8_t *p)
{
	return p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint32_t crc32_update(uint32_t crc, const uint8_t *data, size_t len)
{
	for (size_t i = 0; i < len; i++) {
		crc ^= data[i];
		for (int b = 0; b < 8; b++) {
			crc = (crc >> 1) ^ (0xedb88320U & (0U - (crc & 1U)));
		}
	}
	return crc;
}

static uint32_t record_crc(const uint8_t *buf, size_t payload)
{
	uint32_t crc = 0xffffffffU;
	crc = crc32_update(crc, buf, 11);
	crc = crc32_update(crc, buf + HEADER_SIZE, payload);
	return ~crc;
}

size_t state_encode(uint8_t *out, size_t cap, uint32_t seq, const struct app_state *s)
{
	if (cap < V2_RECORD_SIZE) {
		return 0;
	}
	memset(out, 0, V2_RECORD_SIZE);
	memcpy(out, magic, sizeof(magic));
	out[4] = 2;
	put32(out + 5, seq);
	put16(out + 9, V2_PAYLOAD_SIZE);
	uint8_t *p = out + HEADER_SIZE;
	p[0] = s->settings.brightness;
	put16(p + 1, s->settings.idle_seconds);
	p[3] = s->settings.reminder_enabled;
	p[4] = s->settings.reminder_hour;
	p[5] = s->settings.reminder_minute;
	p += V2_SETTINGS_SIZE;
	for (int i = 0; i < EVENT_COUNT; i++) {
		const struct event *e = &s->agenda.items[i];
		if (e->year) {
			put16(p, e->year);
			p[2] = e->month;
			p[3] = e->day;
			p[4] = e->repeat;
			memcpy(p + 5, e->title, sizeof(e->title));
		}
		p += EVENT_SIZE;
	}
	for (int i = 0; i < ALARM_COUNT; i++) {
		const struct alarm *a = &s->alarms[i];
		if (!alarm_empty(a)) {
			p[0] = a->hour;
			p[1] = a->minute;
			p[2] = a->mask;
			p[3] = a->enabled;
			memcpy(p + 4, a->title, sizeof(a->title));
		}
		p += ALARM_SIZE;
	}
	for (int i = 0; i < TODO_COUNT; i++) {
		const struct todo *t = &s->todos[i];
		if (!todo_empty(t)) {
			p[0] = t->done;
			memcpy(p + 1, t->title, sizeof(t->title));
		}
		p += TODO_SIZE;
	}
	put32(out + 11, record_crc(out, V2_PAYLOAD_SIZE));
	return V2_RECORD_SIZE;
}

bool state_decode(const uint8_t *in, size_t len, struct app_state *s, uint32_t *seq)
{
	if (len < V1_RECORD_SIZE || memcmp(in, magic, sizeof(magic))) {
		return false;
	}
	uint8_t version = in[4];
	size_t settings_size, payload_size, record_size;
	if (version == 1) {
		settings_size = V1_SETTINGS_SIZE;
		payload_size = V1_PAYLOAD_SIZE;
		record_size = V1_RECORD_SIZE;
	} else if (version == 2) {
		settings_size = V2_SETTINGS_SIZE;
		payload_size = V2_PAYLOAD_SIZE;
		record_size = V2_RECORD_SIZE;
	} else {
		return false;
	}
	if (len < record_size || get16(in + 9) != payload_size ||
	    get32(in + 11) != record_crc(in, payload_size)) {
		return false;
	}
	struct app_state tmp;
	memset(&tmp, 0, sizeof(tmp));
	const uint8_t *p = in + HEADER_SIZE;
	tmp.settings.brightness = p[0];
	tmp.settings.idle_seconds = get16(p + 1);
	if (version >= 2) {
		tmp.settings.reminder_enabled = p[3];
		tmp.settings.reminder_hour = p[4];
		tmp.settings.reminder_minute = p[5];
	} else {
		tmp.settings.reminder_enabled = 0;
		tmp.settings.reminder_hour = 9;
		tmp.settings.reminder_minute = 0;
	}
	p += settings_size;
	if (!settings_valid(&tmp.settings)) {
		return false;
	}
	for (int i = 0; i < EVENT_COUNT; i++) {
		struct event *e = &tmp.agenda.items[i];
		bool empty = true;
		for (size_t k = 0; k < EVENT_SIZE; k++) {
			if (p[k]) {
				empty = false;
				break;
			}
		}
		if (!empty) {
			e->year = get16(p);
			e->month = p[2];
			e->day = p[3];
			e->repeat = p[4];
			memcpy(e->title, p + 5, sizeof(e->title));
			if (!event_valid(e)) {
				return false;
			}
		}
		p += EVENT_SIZE;
	}
	for (int i = 0; i < ALARM_COUNT; i++) {
		struct alarm *a = &tmp.alarms[i];
		bool empty = true;
		for (size_t k = 0; k < ALARM_SIZE; k++) {
			if (p[k]) {
				empty = false;
				break;
			}
		}
		if (!empty) {
			a->hour = p[0];
			a->minute = p[1];
			a->mask = p[2];
			a->enabled = p[3];
			memcpy(a->title, p + 4, sizeof(a->title));
			if (!alarm_valid(a)) {
				return false;
			}
		}
		p += ALARM_SIZE;
	}
	if (version >= 2) {
		for (int i = 0; i < TODO_COUNT; i++) {
			struct todo *t = &tmp.todos[i];
			if (p[0] > 1) {
				return false;
			}
			t->done = p[0];
			memcpy(t->title, p + 1, sizeof(t->title));
			if (t->title[0] && !todo_valid(t)) {
				return false;
			}
			if (!t->title[0] && p[0]) {
				return false;
			}
			p += TODO_SIZE;
		}
	}
	*s = tmp;
	if (seq) {
		*seq = get32(in + 5);
	}
	return true;
}
