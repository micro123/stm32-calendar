#pragma once
#include "state_codec.h"
#include <stdbool.h>
#include <stddef.h>

size_t text_format_export(char *out, size_t cap, const struct app_state *st);
bool text_format_parse(const char *text, size_t len, struct app_state *st);
