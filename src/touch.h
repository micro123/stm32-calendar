#pragma once
#include "gesture.h"
#include <stddef.h>

void touch_init(void);
bool touch_poll(struct point *from, struct point *to);
void touch_status(char *buf, size_t size);
