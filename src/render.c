#include "render.h"
#include <lvgl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef __ZEPHYR__
#include <zephyr/linker/devicetree_regions.h>
#endif
#include "glyphs.inc"

#define RGB(c) ((((c) >> 8) & 0xf800) | (((c) >> 5) & 0x07e0) | (((c) >> 3) & 31))
enum {
	paper = 0xfaf8ef,
	pine = 0x113e40,
	ink = 0x173c3a,
	jade = 0x247564,
	fog = 0x576e69,
	seal = 0xc14a36,
	gold = 0xf6d79a,
	line = 0xdcded2,
	snow = 0xfffef5,
	side = 310,
	SKY = 400
};

#ifdef __ZEPHYR__
Z_GENERIC_SECTION(LINKER_DT_NODE_REGION_NAME_TOKEN(DT_NODELABEL(sdram1)))
#endif
static uint16_t scene[HEIGHT - SKY][side] __attribute__((aligned(32)));

static void landscape(void)
{
	static const int ridge[][12] = {
		{467, 448, 460, 444, 458, 469, 447, 439, 455, 433, 416, 431},
		{461, 469, 485, 477, 472, 489, 493, 480, 470, 467, 451, 462},
		{492, 499, 515, 511, 504, 519, 525, 517, 495, 504, 491, 478},
		{506, 521, 534, 549, 552, 561, 559, 544, 538, 532, 515, 504}};
	static const uint16_t colors[] = {RGB(0x5e9183), RGB(0x397670), RGB(0x235c59),
					  RGB(0x0c3338)};
	for (int y = SKY; y < HEIGHT; ++y) {
		for (int x = 0; x < side; ++x) {
			scene[y - SKY][x] = (x - 209) * (x - 209) + (y - 448) * (y - 448) <= 45 * 45
						    ? RGB(gold)
						    : RGB(pine);
		}
	}
	for (int x = 0; x < side; x++) {
		int i = x / 29, p = x % 29;
		for (int k = 0; k < 4; k++) {
			int y = (ridge[k][i] * (29 - p) + ridge[k][i + 1] * p) / 29;
			y += ((x * 37 + k * 11) % 17) / 7;
			for (; y < HEIGHT; y++) {
				scene[y - SKY][x] = colors[k];
			}
		}
	}
	for (int i = 0; i < 3; i++) {
		int x = 59 + i * 31, y = 420 - (i % 2) * 15;
		for (int j = -9; j <= 9; j++) {
			int row = y + (9 - abs(j)) / 3 - SKY;
			scene[row][x + j] = scene[row + 1][x + j] = RGB(gold);
		}
	}
}

static const char *const weekdays[] = {"日", "一", "二", "三", "四", "五", "六"};
static const char *const months_cn[] = {"",     "正月", "二月", "三月", "四月", "五月", "六月",
					"七月", "八月", "九月", "十月", "冬月", "腊月"};
static const char *const days_cn[] = {
	"",     "初一", "初二", "初三", "初四", "初五", "初六", "初七", "初八", "初九", "初十",
	"十一", "十二", "十三", "十四", "十五", "十六", "十七", "十八", "十九", "二十", "廿一",
	"廿二", "廿三", "廿四", "廿五", "廿六", "廿七", "廿八", "廿九", "三十"};

static void moon_month(char *s, struct date l)
{
	snprintf(s, 16, "%s%s", l.month < 0 ? "闰" : "",
		 months_cn[l.month < 0 ? -l.month : l.month]);
}

static lv_obj_t *screen, *dow, *number, *moon_day, *zodiac, *clock_text;
static lv_obj_t *title, *status, *holiday, *season, *reset_button;
static lv_obj_t *rules[6], *selection, *today_dot, *dates[31], *notes[31];
static gesture_cb on_gesture;

static void visible(lv_obj_t *obj, bool show)
{
	lv_obj_set_hidden(obj, !show);
}

static void position(lv_obj_t *obj, int x, int y)
{
	lv_obj_align(obj, LV_ALIGN_CENTER, x - WIDTH / 2, y - HEIGHT / 2);
}

static lv_obj_t *box(int x, int y, int w, int h, int color, int radius)
{
	lv_obj_t *obj = lv_obj_create(screen);
	lv_obj_remove_style_all(obj);
	lv_obj_set_clickable(obj, false);
	lv_obj_set_scrollable(obj, false);
	lv_obj_set_size(obj, w, h);
	lv_obj_set_pos(obj, x, y);
	lv_obj_set_style_radius(obj, radius, 0);
	lv_obj_set_style_bg_color(obj, lv_color_hex(color), 0);
	lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
	return obj;
}

static lv_obj_t *label(int x, int y, const lv_font_t *font, int color)
{
	lv_obj_t *obj = lv_label_create(screen);
	lv_obj_set_clickable(obj, false);
	lv_obj_set_scrollable(obj, false);
	lv_obj_set_style_text_font(obj, font, 0);
	lv_obj_set_style_text_color(obj, lv_color_hex(color), 0);
	lv_label_set_text_static(obj, "");
	position(obj, x, y);
	return obj;
}

static void pointer_event(lv_event_t *event)
{
	static struct point start;
	lv_point_t p;
	lv_indev_get_point(lv_event_get_indev(event), &p);
	if (lv_event_get_code(event) == LV_EVENT_PRESSED) {
		start = (struct point){p.x, p.y};
	} else if (on_gesture) {
		on_gesture(start, (struct point){p.x, p.y});
	}
}

static void go_live(lv_event_t *event)
{
	(void)event;
	if (on_gesture) {
		on_gesture((struct point){0}, (struct point){0});
	}
}

void calendar_screen_create(gesture_cb callback)
{
	on_gesture = callback;
	screen = lv_screen_active();
	lv_obj_remove_style_all(screen);
	lv_obj_set_style_bg_color(screen, lv_color_hex(paper), 0);
	lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);
	lv_obj_set_scrollable(screen, false);
	lv_obj_set_clickable(screen, true);
	lv_obj_set_press_lock(screen, true);
	lv_obj_add_event_cb(screen, pointer_event, LV_EVENT_PRESSED, NULL);
	lv_obj_add_event_cb(screen, pointer_event, LV_EVENT_RELEASED, NULL);
	box(0, 0, side, HEIGHT, pine, 0);
	landscape();
	static const lv_image_dsc_t img = {.header = {.magic = LV_IMAGE_HEADER_MAGIC,
						      .cf = LV_COLOR_FORMAT_RGB565,
						      .w = side,
						      .h = HEIGHT - SKY,
						      .stride = side * 2},
					   .data_size = sizeof(scene),
					   .data = (const uint8_t *)scene};
	lv_obj_t *hills = lv_image_create(screen);
	lv_image_set_src(hills, &img);
	lv_obj_set_pos(hills, 0, SKY);
	lv_obj_set_clickable(hills, false);
	dow = label(155, 51, &font24, gold);
	number = label(155, 143, &font118, snow);
	moon_day = label(155, 238, &font24, snow);
	zodiac = label(155, 277, &font24, gold);
	clock_text = label(155, 343, &font46, snow);
	title = label(447, 52, &font32, ink);
	holiday = label(827, 52, &font18, seal);
	season = label(748, 52, &font18, jade);
	reset_button = lv_button_create(screen);
	lv_obj_remove_style_all(reset_button);
	lv_obj_set_size(reset_button, 104, 48);
	position(reset_button, 926, 52);
	lv_obj_set_style_radius(reset_button, 10, 0);
	lv_obj_set_style_bg_color(reset_button, lv_color_hex(jade), 0);
	lv_obj_set_style_bg_color(reset_button, lv_color_hex(pine), LV_STATE_PRESSED);
	lv_obj_set_style_bg_opa(reset_button, LV_OPA_COVER, 0);
	lv_obj_add_event_cb(reset_button, go_live, LV_EVENT_SHORT_CLICKED, NULL);
	status = label(926, 52, &font18, fog);
	for (int col = 0; col < 7; col++) {
		lv_obj_t *day = label(GRID_X + CELL_W / 2 + CELL_W * col, 109, &font18,
				      col >= 5 ? seal : fog);
		lv_label_set_text_static(day, weekdays[(col + 1) % 7]);
	}
	for (int i = 0; i < 6; i++) {
		rules[i] = box(GRID_X, GRID_Y, 7 * CELL_W, 1, line, 0);
	}
	selection = box(0, 0, 68, 68, seal, LV_RADIUS_CIRCLE);
	today_dot = box(0, 0, 8, 8, seal, LV_RADIUS_CIRCLE);
	for (int i = 0; i < 31; i++) {
		dates[i] = label(0, 0, &font29, ink);
		notes[i] = label(0, 0, &font18, fog);
	}
}

void draw_month(struct date focus, struct date today, bool preview)
{
	static const char *const stems[] = {"甲", "乙", "丙", "丁", "戊",
					    "己", "庚", "辛", "壬", "癸"};
	static const char *const branches[] = {"子", "丑", "寅", "卯", "辰", "巳",
					       "午", "未", "申", "酉", "戌", "亥"};
	static const char *const animals[] = {"鼠", "牛", "虎", "兔", "龙", "蛇",
					      "马", "羊", "猴", "鸡", "狗", "猪"};
	char month[16];
	struct date l = lunar(focus);
	moon_month(month, l);
	int y = l.year - 4;
	lv_label_set_text_fmt(dow, "星期%s", weekdays[weekday(focus)]);
	lv_label_set_text_fmt(number, "%02d", focus.day);
	lv_label_set_text_fmt(moon_day, "农历%s%s", month, days_cn[l.day]);
	lv_label_set_text_fmt(zodiac, "%s%s%s年", stems[y % 10], branches[y % 12], animals[y % 12]);
	lv_label_set_text_fmt(title, "%d年%02d月", focus.year, focus.month);
	lv_label_set_text_static(holiday, festival(focus, l));
	lv_label_set_text_static(season, solar_term(focus));
	visible(reset_button, preview);
	lv_label_set_text_static(status, preview             ? "回今天"
					 : valid_date(today) ? "今天"
							     : "待校时");
	lv_obj_set_style_text_color(status, lv_color_hex(preview ? snow : fog), 0);
	int first = (weekday((struct date){focus.year, focus.month, 1}) + 6) % 7;
	int n = days_in_month(focus.year, focus.month);
	int rows = (first + n + 6) / 7, height = GRID_H / rows;
	for (int i = 0; i < 6; i++) {
		visible(rules[i], i < rows);
		if (i < rows) {
			lv_obj_set_y(rules[i], GRID_Y + i * height);
		}
	}
	visible(today_dot, false);
	for (int i = 0; i < 31; i++) {
		visible(dates[i], i < n);
		visible(notes[i], i < n);
		if (i >= n) {
			continue;
		}
		struct date d = {focus.year, focus.month, i + 1}, moon = lunar(d);
		int index = first + i, col = index % 7;
		int x = GRID_X + CELL_W / 2 + CELL_W * col,
		    cy = GRID_Y + (index / 7) * height + height / 2;
		bool selected = d.day == focus.day;
		if (selected) {
			position(selection, x, cy);
		} else if (today.year == d.year && today.month == d.month && today.day == d.day) {
			position(today_dot, x + 26, cy - 21);
			visible(today_dot, true);
		}
		position(dates[i], x, cy - 12);
		lv_label_set_text_fmt(dates[i], "%d", d.day);
		lv_obj_set_style_text_color(dates[i],
					    lv_color_hex(selected   ? snow
							 : col >= 5 ? seal
								    : ink),
					    0);
		moon_month(month, moon);
		const char *event = festival(d, moon), *term = solar_term(d);
		const char *note = *event          ? event
				   : *term         ? term
				   : moon.day == 1 ? month
						   : days_cn[moon.day];
		position(notes[i], x, cy + 15);
		lv_label_set_text(notes[i], note);
		lv_obj_set_style_text_color(notes[i],
					    lv_color_hex(selected ? snow
							 : *event ? seal
							 : *term  ? jade
								  : fog),
					    0);
	}
}

void draw_clock(int hour, int minute, int second)
{
	if (hour < 0) {
		lv_label_set_text_static(clock_text, "--:--:--");
	} else {
		lv_label_set_text_fmt(clock_text, "%02d:%02d:%02d", hour, minute, second);
	}
}
