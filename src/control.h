#pragma once
#include "calendar.h"

enum action {
	CMD_INVALID,
	CMD_GET,
	CMD_SET,
	CMD_SHOW,
	CMD_TODAY,
	CMD_LIGHT_ON,
	CMD_LIGHT_OFF,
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
};
struct command parse(const char *line);
