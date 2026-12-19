#pragma once
#include "calendar.h"
#include "gesture.h"
#include <stdint.h>

#define WIDTH  1024
#define HEIGHT 600
#define GRID_X 338
#define GRID_Y 134
#define GRID_H 444
#define CELL_W 94

typedef void (*gesture_cb)(struct point from, struct point to);
void calendar_screen_create(gesture_cb callback);
void draw_month(struct date focus, struct date today, bool preview);
void draw_clock(int hour, int minute, int second);
