#pragma once
#include "agenda.h"
#include "alarm.h"
#include "settings.h"
#include "todo.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

extern bool agenda_writable;

bool state_init(void);
bool state_save_agenda(const struct agenda *a);
bool state_save_alarms(const struct alarm *a);
bool state_save_settings(const struct settings *s);
bool state_save_todos(const struct todo *t);
bool state_backup_sd(char *buf, size_t size);
bool state_restore_sd(char *buf, size_t size);
bool state_export_text(char *buf, size_t size);
bool state_import_text(char *buf, size_t size);
