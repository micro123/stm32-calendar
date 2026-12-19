#pragma once
#include "calendar.h"
#include "gesture.h"
#include <stdbool.h>
#include <stdint.h>

#define WIDTH  1024
#define HEIGHT 600
#define GRID_X 338
#define GRID_Y 146
#define GRID_H 430
#define CELL_W 94
#define LIST_ROWS 7

enum app_page {
	PAGE_CALENDAR,
	PAGE_TODO,
	PAGE_EVENTS,
	PAGE_ALARMS,
	PAGE_SETTINGS,
	PAGE_COUNT
};

enum ui_action {
	UI_NAV,
	UI_TODO_TOGGLE,
	UI_TODO_DELETE,
	UI_TODO_PREV,
	UI_TODO_NEXT,
	UI_EVENT_VIEW,
	UI_EVENT_DELETE,
	UI_EVENT_PREV,
	UI_EVENT_NEXT,
	UI_ALARM_TOGGLE,
	UI_ALARM_DELETE,
	UI_ALARM_PREV,
	UI_ALARM_NEXT,
	UI_BRIGHT_DOWN,
	UI_BRIGHT_UP,
	UI_TIMEOUT_DOWN,
	UI_TIMEOUT_UP,
	UI_REMIND_DOWN,
	UI_REMIND_UP,
	UI_LIGHT_TOGGLE
};

struct todo_view {
	const char *rows[LIST_ROWS];
	bool row_done[LIST_ROWS];
	int count;
	int page_index;
	int page_count;
	int total;
	int pending;
};

struct list_view {
	const char *rows[LIST_ROWS];
	bool row_dim[LIST_ROWS];
	int count;
	int page_index;
	int page_count;
	int total;
};

typedef void (*gesture_cb)(struct point from, struct point to);
typedef void (*alarm_cb)(void);
typedef void (*page_action_cb)(int action, int arg);

void calendar_screen_create(gesture_cb callback);
void draw_month(struct date focus, struct date today, bool preview);
void draw_clock(int hour, int minute, int second);
void set_event_days(const bool marks[32]);
void draw_countdown(const char *text);
void set_detail_close_callback(alarm_cb callback);
void draw_day_detail(bool active, const char *date_text, const char *const *lines, int count);
void set_page_callback(page_action_cb callback);
void set_app_page(int page);
void draw_todo_page(const struct todo_view *view);
void draw_event_page(const struct list_view *view);
void draw_alarm_page(const struct list_view *view);
void draw_settings_page(int brightness, const char *timeout_text, const char *remind_text,
			bool light_on);
void set_alarm_close_callback(alarm_cb callback);
void draw_notification(bool active, const char *heading, const char *time_text,
		       const char *title);
