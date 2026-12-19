#include "control.h"
#include <string.h>

static int digits(const char *p, int n)
{
	int v = 0;
	for (int i = 0; i < n; i++) {
		if (p[i] < '0' || p[i] > '9') {
			return -1;
		}
		v = 10 * v + p[i] - '0';
	}
	return v;
}

static int number(const char *s, int max)
{
	int n = 0;
	if (!*s) {
		return -1;
	}
	while (*s) {
		if (*s < '0' || *s > '9' || n > max / 10) {
			return -1;
		}
		n = n * 10 + *s++ - '0';
		if (n > max) {
			return -1;
		}
	}
	return n;
}

struct command parse(const char *s)
{
	struct command c = {0};
	if (!strcmp(s, "GET")) {
		c.action = CMD_GET;
	} else if (!strcmp(s, "TODAY")) {
		c.action = CMD_TODAY;
	} else if (!strcmp(s, "LIGHT ON")) {
		c.action = CMD_LIGHT_ON;
	} else if (!strcmp(s, "LIGHT OFF")) {
		c.action = CMD_LIGHT_OFF;
	} else if (!strncmp(s, "LIGHT LEVEL ", 12)) {
		c.value = number(s + 12, 10);
		if (c.value >= 1) {
			c.action = CMD_LIGHT_LEVEL;
		}
	} else if (!strncmp(s, "LIGHT TIMEOUT ", 14)) {
		c.value = number(s + 14, 3600);
		if (c.value >= 0) {
			c.action = CMD_LIGHT_TIMEOUT;
		}
	} else if (!strcmp(s, "SETTINGS")) {
		c.action = CMD_SETTINGS;
	} else if (!strcmp(s, "PROTO")) {
		c.action = CMD_PROTO;
	} else if (!strcmp(s, "TOUCH")) {
		c.action = CMD_TOUCH;
	} else if (!strcmp(s, "STORAGE")) {
		c.action = CMD_STORAGE;
	} else if (!strcmp(s, "SD")) {
		c.action = CMD_SD;
	} else if (!strcmp(s, "HELP")) {
		c.action = CMD_HELP;
	} else {
		enum action a;
		if (!strncmp(s, "SET ", 4)) {
			a = CMD_SET;
			s += 4;
		} else if (!strncmp(s, "SHOW ", 5)) {
			a = CMD_SHOW;
			s += 5;
		} else if (!strncmp(s, "QUERY ", 6)) {
			a = CMD_QUERY;
			s += 6;
		} else {
			return c;
		}
		if (strlen(s) != (a == CMD_SET ? 19 : 10) || s[4] != '-' || s[7] != '-') {
			return c;
		}
		c.date = (struct date){digits(s, 4), digits(s + 5, 2), digits(s + 8, 2)};
		if (!valid_date(c.date)) {
			return c;
		}
		if (a == CMD_SET) {
			if (s[10] != ' ' || s[13] != ':' || s[16] != ':') {
				return c;
			}
			c.hour = digits(s + 11, 2);
			c.minute = digits(s + 14, 2);
			c.second = digits(s + 17, 2);
			if ((unsigned)c.hour > 23 || (unsigned)c.minute > 59 ||
			    (unsigned)c.second > 59) {
				return c;
			}
		}
		c.action = a;
	}
	return c;
}
