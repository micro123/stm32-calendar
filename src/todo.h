#pragma once
#include "calendar.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define TODO_COUNT 16
struct todo {
	uint8_t done;
	char title[25];
};
extern struct todo todos[TODO_COUNT];

bool todo_empty(const struct todo *t);
bool todo_valid(const struct todo *t);
int todo_count(void);
int todo_pending(void);
const char *todo_add(const char *title, int *index);
const char *todo_delete(int index);
const char *todo_set_done(int index, bool done);
bool todo_command(const char *line, char *buf, size_t size);
