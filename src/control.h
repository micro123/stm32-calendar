#pragma once
#include "calendar.h"

#define CONTROL_PROTOCOL 1

enum action {
	CMD_INVALID,
	CMD_GET,
	CMD_SET,
	CMD_SHOW,
	CMD_TODAY,
	CMD_LIGHT_ON,
	CMD_LIGHT_OFF,
	CMD_LIGHT_LEVEL,
	CMD_LIGHT_TIMEOUT,
	CMD_SETTINGS,
	CMD_PROTO,
	CMD_QUERY,
	CMD_TOUCH,
	CMD_STORAGE,
	CMD_SD,
	CMD_HELP
};
struct command {
	enum action action;
	struct date date;
	int hour, minute, second;
	int value;
};
struct command parse(const char *line);
