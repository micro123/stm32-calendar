#pragma once
#include "render.h"
#include <lvgl.h>
#include <assert.h>

static uint16_t pixels[2][WIDTH * HEIGHT];
static uint16_t *front;
static unsigned flushes;
static void flush(lv_display_t *disp, const lv_area_t *area, uint8_t *buf)
{
	(void)area;
	if (lv_display_flush_is_last(disp)) {
		assert(front != (uint16_t *)buf);
		front = (uint16_t *)buf;
		flushes++;
	}
	lv_display_flush_ready(disp);
}

static void start_display(gesture_cb callback)
{
	lv_init();
	lv_display_t *disp = lv_display_create(WIDTH, HEIGHT);
	lv_display_set_color_format(disp, LV_COLOR_FORMAT_RGB565);
	lv_display_set_buffers(disp, pixels[0], pixels[1], sizeof(pixels[0]),
			       LV_DISPLAY_RENDER_MODE_DIRECT);
	lv_display_set_flush_cb(disp, flush);
	calendar_screen_create(callback);
}
