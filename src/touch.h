#pragma once
#include "gesture.h"
#include <stddef.h>

void touch_init(void);
void touch_register(void);
void touch_status(char *buf, size_t size);
