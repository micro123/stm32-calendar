#include "todo.h"
#include "agenda.h"
#include "state.h"
#include <stdio.h>
#include <string.h>

struct todo todos[TODO_COUNT];

bool todo_empty(const struct todo *t)
{
	return !t->title[0];
}

bool todo_valid(const struct todo *t)
{
	return t->done <= 1 && memchr(t->title, 0, sizeof(t->title)) && event_title_valid(t->title);
}

int todo_count(void)
{
	int count = 0;
	for (int i = 0; i < TODO_COUNT; i++) {
		count += !todo_empty(&todos[i]);
	}
	return count;
}

int todo_pending(void)
{
	int count = 0;
	for (int i = 0; i < TODO_COUNT; i++) {
		count += !todo_empty(&todos[i]) && !todos[i].done;
	}
	return count;
}

static int parse_id(const char *s)
{
	int n = 0;
	if (!*s || *s == '0') {
		return -1;
	}
	while (*s) {
		if (*s < '0' || *s > '9' || n > TODO_COUNT) {
			return -1;
		}
		n = n * 10 + *s++ - '0';
	}
	return n <= TODO_COUNT ? n - 1 : -1;
}

static bool save(const struct todo *next)
{
	if (!state_save_todos(next)) {
		return false;
	}
	memcpy(todos, next, sizeof(todos));
	return true;
}

const char *todo_add(const char *title, int *index)
{
	if (!*title || strlen(title) >= sizeof(todos[0].title) || !event_title_valid(title)) {
		return "ERR TITLE";
	}
	struct todo next[TODO_COUNT];
	memcpy(next, todos, sizeof(next));
	int slot = -1;
	for (int i = 0; i < TODO_COUNT; i++) {
		if (!todo_empty(&next[i]) && !strcmp(next[i].title, title)) {
			return "ERR DUPLICATE";
		}
		if (todo_empty(&next[i]) && slot < 0) {
			slot = i;
		}
	}
	if (slot < 0) {
		return "ERR FULL";
	}
	struct todo item = {.done = 0, .title = {0}};
	strcpy(item.title, title);
	next[slot] = item;
	if (!save(next)) {
		return "ERR STORAGE";
	}
	*index = slot;
	return NULL;
}

const char *todo_delete(int index)
{
	if ((unsigned)index >= TODO_COUNT || todo_empty(&todos[index])) {
		return "ERR MISSING";
	}
	struct todo next[TODO_COUNT];
	memcpy(next, todos, sizeof(next));
	next[index] = (struct todo){0};
	return save(next) ? NULL : "ERR STORAGE";
}

const char *todo_set_done(int index, bool done)
{
	if ((unsigned)index >= TODO_COUNT || todo_empty(&todos[index])) {
		return "ERR MISSING";
	}
	struct todo next[TODO_COUNT];
	memcpy(next, todos, sizeof(next));
	next[index].done = done;
	return save(next) ? NULL : "ERR STORAGE";
}

bool todo_command(const char *line, char *buf, size_t size)
{
	const char *err = "ERR INPUT";
	if (!strcmp(line, "TODO LIST")) {
		snprintf(buf, size, "OK %s COUNT %d PENDING %d IDS", agenda_writable ? "READY" : "LOCKED",
			 todo_count(), todo_pending());
		size_t used = strlen(buf);
		for (int i = 0; i < TODO_COUNT && used < size; i++) {
			if (!todo_empty(&todos[i])) {
				used += snprintf(buf + used, size - used, " %d", i + 1);
			}
		}
		return false;
	}
	if (!strcmp(line, "TODO CLEAR")) {
		if (!todo_count()) {
			snprintf(buf, size, "OK");
			return false;
		}
		struct todo empty[TODO_COUNT] = {0};
		if (!save(empty)) {
			snprintf(buf, size, "ERR STORAGE");
			return false;
		}
		snprintf(buf, size, "OK");
		return true;
	}
	if (!strncmp(line, "TODO ADD ", 9)) {
		int id;
		err = todo_add(line + 9, &id);
		if (!err) {
			snprintf(buf, size, "OK %d", id + 1);
			return true;
		}
	} else if (!strncmp(line, "TODO GET ", 9)) {
		int id = parse_id(line + 9);
		if ((unsigned)id < TODO_COUNT && !todo_empty(&todos[id])) {
			snprintf(buf, size, "OK %d DONE %d TITLE %s", id + 1, todos[id].done,
				 todos[id].title);
			return false;
		}
		err = "ERR MISSING";
	} else if (!strncmp(line, "TODO DEL ", 9)) {
		err = todo_delete(parse_id(line + 9));
	} else if (!strncmp(line, "TODO DONE ", 10)) {
		err = todo_set_done(parse_id(line + 10), true);
	} else if (!strncmp(line, "TODO UNDO ", 10)) {
		err = todo_set_done(parse_id(line + 10), false);
	} else if (!strncmp(line, "TODO TOGGLE ", 12)) {
		int id = parse_id(line + 12);
		if ((unsigned)id < TODO_COUNT && !todo_empty(&todos[id])) {
			err = todo_set_done(id, !todos[id].done);
		} else {
			err = "ERR MISSING";
		}
	}
	if (!err) {
		snprintf(buf, size, "OK");
		return true;
	}
	snprintf(buf, size, "%s", err);
	return false;
}
