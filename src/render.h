#pragma once
#include "calendar.h"
#include <stdint.h>

#define WIDTH 1024
#define HEIGHT 600
#define CLOCK_Y 311
#define CLOCK_H 64
void draw_month(uint16_t *pixels, struct date focus, struct date today, bool preview);
void draw_clock(uint16_t *pixels, int hour, int minute, int second);

#define GRID_X 338
#define GRID_Y 134
#define GRID_H 444
#define CELL_W 94
