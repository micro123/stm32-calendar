#include "lvgl_host.h"
#include "agenda.h"

static const struct date today = {2026, 12, 19};
static int last_action = -1, last_arg = -1;
static int detail_closed;

static void detail_callback(void)
{
	detail_closed++;
}

static void action_callback(int action, int arg)
{
	last_action = action;
	last_arg = arg;
}

static struct date preview;
static lv_indev_data_t sample;

static void pointer(lv_indev_t *device, lv_indev_data_t *data)
{
	(void)device;
	*data = sample;
}

static void select_date(struct point from, struct point to)
{
	struct date selected;
	if (gesture(from, to, preview.year ? preview : today, &selected)) {
		preview = preview_for(selected, today);
	}
}

static void month_cell(struct date d, int *x, int *y)
{
	int first = (weekday((struct date){d.year, d.month, 1}) + 6) % 7;
	int rows = (first + days_in_month(d.year, d.month) + 6) / 7;
	int height = GRID_H / rows;
	int index = first + d.day - 1;
	*x = GRID_X + CELL_W / 2 + CELL_W * (index % 7);
	*y = GRID_Y + (index / 7) * height + height / 2;
}

static void interact(lv_indev_t *dev, int x, int y, int end_x, bool redraw_month)
{
	sample.point = (lv_point_t){x, y};
	sample.state = LV_INDEV_STATE_PRESSED;
	lv_indev_read(dev);
	sample.point.x = end_x;
	lv_indev_read(dev);
	sample.state = LV_INDEV_STATE_RELEASED;
	lv_indev_read(dev);
	if (redraw_month) {
		draw_month(preview.year ? preview : today, today, preview.year != 0);
	}
	lv_refr_now(NULL);
}

int main(void)
{
	assert(title_glyph(0x65e5));
	assert(title_glyph(0x7a0b));
	assert(title_glyph(0x89c6));
	assert(!title_glyph(0x5e7f));
	assert(!title_glyph(0x7121));
	set_page_callback(action_callback);
	set_alarm_close_callback(NULL);
	set_detail_close_callback(detail_callback);
	start_display(select_date);
	lv_indev_t *dev = lv_indev_create();
	lv_indev_set_type(dev, LV_INDEV_TYPE_POINTER);
	lv_indev_set_read_cb(dev, pointer);
	set_app_page(PAGE_CALENDAR);
	draw_month(today, today, false);
	draw_clock(12, 15, 0);
	lv_refr_now(NULL);
	const int button = 94 * WIDTH + 895;
	uint16_t plain = front[button];
	int x, y;
	struct date day18 = {2026, 12, 18}, day19 = {2026, 12, 19};
	month_cell(day18, &x, &y);
	interact(dev, x, y, x, true);
	assert(preview.day == 18 && front[button] != plain);
	month_cell(day19, &x, &y);
	interact(dev, x, y, x, true);
	assert(!preview.year && front[button] == plain);
	interact(dev, 900, GRID_Y + 100, 680, true);
	assert(preview.year == 2027 && preview.month == 1);
	interact(dev, 940, 94, 940, true);
	assert(!preview.year && front[button] == plain);
	interact(dev, 420, GRID_Y + 100, 810, true);
	assert(preview.year == 2026 && preview.month == 11);
	interact(dev, 160, 250, 160, true);
	assert(!preview.year);

	draw_day_detail(true, "2026-12-19", NULL, 0);
	lv_refr_now(NULL);
	detail_closed = 0;
	interact(dev, 512, 515, 512, false);
	assert(detail_closed == 1);
	draw_day_detail(false, NULL, NULL, 0);

	last_action = -1;
	interact(dev, 90, 32, 90, false);
	assert(last_action == UI_NAV && last_arg == PAGE_CALENDAR);
	last_action = -1;
	interact(dev, 248, 32, 248, false);
	assert(last_action == UI_NAV && last_arg == PAGE_TODO);
	last_action = -1;
	interact(dev, 564, 32, 564, false);
	assert(last_action == UI_NAV && last_arg == PAGE_ALARMS);

	struct todo_view todos = {.count = 1, .page_index = 0, .page_count = 2,
				  .total = 8, .pending = 6};
	todos.rows[0] = "1. 买药";
	todos.row_done[0] = false;
	set_app_page(PAGE_TODO);
	draw_todo_page(&todos);
	lv_refr_now(NULL);
	last_action = -1;
	interact(dev, 430, 160, 430, false);
	assert(last_action == UI_TODO_TOGGLE && last_arg == 0);
	last_action = -1;
	interact(dev, 928, 160, 928, false);
	assert(last_action == UI_TODO_DELETE && last_arg == 0);
	last_action = -1;
	interact(dev, 624, 545, 624, false);
	assert(last_action == UI_TODO_NEXT);

	struct list_view events = {.count = 1, .page_index = 0, .page_count = 1, .total = 1};
	events.rows[0] = "1. 2026-12-20 ONCE 考试";
	set_app_page(PAGE_EVENTS);
	draw_event_page(&events);
	lv_refr_now(NULL);
	last_action = -1;
	interact(dev, 755, 160, 755, false);
	assert(last_action == UI_EVENT_VIEW && last_arg == 0);
	last_action = -1;
	interact(dev, 885, 160, 885, false);
	assert(last_action == UI_EVENT_DELETE && last_arg == 0);

	struct list_view alarms = {.count = 1, .page_index = 0, .page_count = 1, .total = 1};
	alarms.rows[0] = "1. 07:30 ON 起床";
	set_app_page(PAGE_ALARMS);
	draw_alarm_page(&alarms);
	lv_refr_now(NULL);
	last_action = -1;
	interact(dev, 755, 160, 755, false);
	assert(last_action == UI_ALARM_TOGGLE && last_arg == 0);
	last_action = -1;
	interact(dev, 885, 160, 885, false);
	assert(last_action == UI_ALARM_DELETE && last_arg == 0);

	set_app_page(PAGE_SETTINGS);
	draw_settings_page(5, "关闭", "09:00", true);
	lv_refr_now(NULL);
	last_action = -1;
	interact(dev, 520, 210, 520, false);
	assert(last_action == UI_BRIGHT_DOWN);
	last_action = -1;
	interact(dev, 760, 420, 760, false);
	assert(last_action == UI_REMIND_UP);
	last_action = -1;
	interact(dev, 512, 520, 512, false);
	assert(last_action == UI_LIGHT_TOGGLE);
	lv_deinit();
}
