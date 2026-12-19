#include "render.h"
#include "agenda.h"
#include <lvgl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef __ZEPHYR__
#include <zephyr/linker/devicetree_regions.h>
#endif
#include "glyphs.inc"

bool title_glyph(uint32_t cp)
{
	lv_font_glyph_dsc_t dsc;
	return lv_font_get_glyph_dsc(&font18, &dsc, cp, 0);
}

#define RGB(c) ((((c) >> 8) & 0xf800) | (((c) >> 5) & 0x07e0) | (((c) >> 3) & 31))
enum {
	paper = 0x121a19,
	pine = 0x0e2f31,
	ink = 0xe6efe9,
	jade = 0x3b9f87,
	fog = 0x8fa6a0,
	seal = 0xd65a45,
	gold = 0xf6d79a,
	line = 0x2c3b38,
	snow = 0xf4f7f1,
	card = 0x1b2927,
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

static lv_obj_t *screen, *ui_parent;
static lv_obj_t *page_root[PAGE_COUNT];
static lv_obj_t *nav_btn[PAGE_COUNT], *nav_label[PAGE_COUNT];
static lv_obj_t *clock_text;

static lv_obj_t *dow, *number, *moon_day, *zodiac, *countdown_label;
static lv_obj_t *title, *status, *holiday, *season, *reset_button;
static lv_obj_t *rules[6], *selection, *today_dot, *dates[31], *notes[31], *event_marks[31];

static lv_obj_t *todo_title, *todo_summary;
static lv_obj_t *todo_row_box[LIST_ROWS], *todo_row_btn[LIST_ROWS], *todo_row_label[LIST_ROWS];
static lv_obj_t *todo_del_btn[LIST_ROWS], *todo_del_label[LIST_ROWS];
static lv_obj_t *todo_prev_btn, *todo_next_btn, *todo_page_label;

static lv_obj_t *event_title, *event_summary;
static lv_obj_t *event_row_box[LIST_ROWS], *event_row_label[LIST_ROWS];
static lv_obj_t *event_view_btn[LIST_ROWS], *event_view_label[LIST_ROWS];
static lv_obj_t *event_del_btn[LIST_ROWS], *event_del_label[LIST_ROWS];
static lv_obj_t *event_prev_btn, *event_next_btn, *event_page_label;

static lv_obj_t *alarm_title, *alarm_summary;
static lv_obj_t *alarm_row_box[LIST_ROWS], *alarm_row_label[LIST_ROWS];
static lv_obj_t *alarm_toggle_btn[LIST_ROWS], *alarm_toggle_label[LIST_ROWS];
static lv_obj_t *alarm_del_btn[LIST_ROWS], *alarm_del_label[LIST_ROWS];
static lv_obj_t *alarm_prev_btn, *alarm_next_btn, *alarm_page_label;

static lv_obj_t *settings_title, *settings_label[3], *settings_value[3];
static lv_obj_t *settings_minus[3], *settings_plus[3];
static lv_obj_t *settings_minus_label[3], *settings_plus_label[3];
static lv_obj_t *settings_light_btn, *settings_light_label;

static lv_obj_t *detail_panel, *detail_heading, *detail_date, *detail_lines[8];
static lv_obj_t *detail_button, *detail_button_label;
static lv_obj_t *alarm_panel, *alarm_heading, *alarm_time, *alarm_title, *alarm_button,
	*alarm_button_label;

static bool marked_days[32];
static int current_page = PAGE_CALENDAR;
static gesture_cb on_gesture;
static alarm_cb on_alarm_close;
static alarm_cb on_detail_close;
static page_action_cb on_page_action;

static void visible(lv_obj_t *obj, bool show);
static void position(lv_obj_t *obj, int x, int y);
static lv_obj_t *label(int x, int y, const lv_font_t *font, int color);

static void page_action_clicked(lv_event_t *event)
{
	int packed = (int)(intptr_t)lv_event_get_user_data(event);
	if (on_page_action) {
		on_page_action(packed >> 4, packed & 15);
	}
}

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
	lv_obj_t *obj = lv_obj_create(ui_parent);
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
	lv_obj_t *obj = lv_label_create(ui_parent);
	lv_obj_set_clickable(obj, false);
	lv_obj_set_scrollable(obj, false);
	lv_obj_set_style_text_font(obj, font, 0);
	lv_obj_set_style_text_color(obj, lv_color_hex(color), 0);
	lv_label_set_text_static(obj, "");
	position(obj, x, y);
	return obj;
}

static lv_obj_t *label_clip(int x, int y, int width, const lv_font_t *font, int color)
{
	lv_obj_t *obj = label(x, y, font, color);
	lv_obj_set_width(obj, width);
	lv_label_set_long_mode(obj, LV_LABEL_LONG_CLIP);
	lv_obj_set_style_text_align(obj, LV_TEXT_ALIGN_LEFT, 0);
	return obj;
}

static void style_button(lv_obj_t *btn, int color)
{
	lv_obj_remove_style_all(btn);
	lv_obj_set_style_radius(btn, 10, 0);
	lv_obj_set_style_bg_color(btn, lv_color_hex(color), 0);
	lv_obj_set_style_bg_color(btn, lv_color_hex(pine), LV_STATE_PRESSED);
	lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, 0);
}

static lv_obj_t *make_button(int x, int y, int w, int h, const lv_font_t *font, int color,
			     const char *text, int action, int arg, lv_obj_t **label_out)
{
	lv_obj_t *btn = lv_button_create(ui_parent);
	style_button(btn, color);
	lv_obj_set_size(btn, w, h);
	position(btn, x, y);
	lv_obj_add_event_cb(btn, page_action_clicked, LV_EVENT_SHORT_CLICKED,
			    (void *)(intptr_t)((action << 4) | (arg & 15)));
	lv_obj_t *lab = label(x, y, font, snow);
	lv_label_set_text_static(lab, text);
	if (label_out) {
		*label_out = lab;
	}
	return btn;
}

static lv_obj_t *row_button(int x, int y, int w, int h, int action, int arg)
{
	lv_obj_t *btn = lv_button_create(ui_parent);
	lv_obj_remove_style_all(btn);
	lv_obj_set_size(btn, w, h);
	position(btn, x, y);
	lv_obj_set_style_bg_opa(btn, LV_OPA_TRANSP, 0);
	lv_obj_set_clickable(btn, true);
	lv_obj_add_event_cb(btn, page_action_clicked, LV_EVENT_SHORT_CLICKED,
			    (void *)(intptr_t)((action << 4) | (arg & 15)));
	return btn;
}

static lv_obj_t *make_page(void)
{
	lv_obj_t *root = lv_obj_create(screen);
	lv_obj_remove_style_all(root);
	lv_obj_set_clickable(root, false);
	lv_obj_set_scrollable(root, false);
	lv_obj_set_size(root, WIDTH, HEIGHT);
	lv_obj_set_pos(root, 0, 0);
	lv_obj_set_style_bg_opa(root, LV_OPA_TRANSP, 0);
	return root;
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

static void close_alarm(lv_event_t *event)
{
	(void)event;
	if (on_alarm_close) {
		on_alarm_close();
	}
}

static void close_detail(lv_event_t *event)
{
	(void)event;
	if (on_detail_close) {
		on_detail_close();
	}
}



static void draw_sidebar(struct date focus, struct date today, bool preview)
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
}

static void draw_pager_label(lv_obj_t *label_obj, int index, int count)
{
	char page[24];
	int total = count > 0 ? count : 1;
	snprintf(page, sizeof(page), "%d/%d", index + 1, total);
	lv_label_set_text(label_obj, page);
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

	for (int p = 0; p < PAGE_COUNT; p++) {
		page_root[p] = make_page();
	}

	/* Calendar page */
	ui_parent = page_root[PAGE_CALENDAR];
	box(0, 0, side, HEIGHT, pine, 0);
	landscape();
	static const lv_image_dsc_t img = {.header = {.magic = LV_IMAGE_HEADER_MAGIC,
						      .cf = LV_COLOR_FORMAT_RGB565,
						      .w = side,
						      .h = HEIGHT - SKY,
						      .stride = side * 2},
					   .data_size = sizeof(scene),
					   .data = (const uint8_t *)scene};
	lv_obj_t *hills = lv_image_create(ui_parent);
	lv_image_set_src(hills, &img);
	lv_obj_set_pos(hills, 0, SKY);
	lv_obj_set_clickable(hills, false);
	dow = label(155, 112, &font24, gold);
	number = label(155, 195, &font118, snow);
	moon_day = label(155, 270, &font24, snow);
	zodiac = label(155, 304, &font24, gold);
	countdown_label = label(155, 342, &font18, gold);
	lv_obj_set_width(countdown_label, 286);
	lv_label_set_long_mode(countdown_label, LV_LABEL_LONG_CLIP);
	lv_obj_set_style_text_align(countdown_label, LV_TEXT_ALIGN_CENTER, 0);
	title = label(425, 94, &font32, ink);
	holiday = label(585, 96, &font18, seal);
	season = label(665, 96, &font18, jade);
	reset_button = lv_button_create(ui_parent);
	style_button(reset_button, jade);
	lv_obj_set_size(reset_button, 104, 40);
	position(reset_button, 940, 94);
	lv_obj_add_event_cb(reset_button, go_live, LV_EVENT_SHORT_CLICKED, NULL);
	status = label(940, 94, &font18, fog);
	for (int col = 0; col < 7; col++) {
		lv_obj_t *day = label(GRID_X + CELL_W / 2 + CELL_W * col, 130, &font18,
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
		event_marks[i] = box(0, 0, 7, 7, jade, LV_RADIUS_CIRCLE);
		visible(event_marks[i], false);
	}

	/* Todo page */
	ui_parent = page_root[PAGE_TODO];
	todo_title = label(140, 100, &font32, ink);
	lv_label_set_text_static(todo_title, "待办");
	todo_summary = label_clip(850, 100, 300, &font18, fog);
	lv_obj_set_style_text_align(todo_summary, LV_TEXT_ALIGN_RIGHT, 0);
	for (int i = 0; i < LIST_ROWS; i++) {
		int y = 160 + i * 52;
		todo_row_box[i] = box(32, y - 23, 960, 46, card, 10);
		todo_row_btn[i] = row_button(430, y, 800, 44, UI_TODO_TOGGLE, i);
		todo_row_label[i] = label_clip(430, y, 760, &font18, ink);
		todo_del_btn[i] = make_button(928, y, 110, 36, &font18, jade, "删除",
					      UI_TODO_DELETE, i, &todo_del_label[i]);
	}
	todo_prev_btn = make_button(400, 545, 110, 36, &font18, jade, "上一页", UI_TODO_PREV, 0,
				    NULL);
	todo_page_label = label(512, 545, &font18, ink);
	todo_next_btn = make_button(624, 545, 110, 36, &font18, jade, "下一页", UI_TODO_NEXT, 0,
				    NULL);

	/* Events page */
	ui_parent = page_root[PAGE_EVENTS];
	event_title = label(140, 100, &font32, ink);
	lv_label_set_text_static(event_title, "日程");
	event_summary = label_clip(850, 100, 300, &font18, fog);
	lv_obj_set_style_text_align(event_summary, LV_TEXT_ALIGN_RIGHT, 0);
	for (int i = 0; i < LIST_ROWS; i++) {
		int y = 160 + i * 52;
		event_row_box[i] = box(32, y - 23, 960, 46, card, 10);
		event_row_label[i] = label_clip(350, y, 610, &font18, ink);
		event_view_btn[i] = make_button(755, y, 100, 36, &font18, jade, "查看",
						UI_EVENT_VIEW, i, &event_view_label[i]);
		event_del_btn[i] = make_button(885, y, 110, 36, &font18, seal, "删除",
					       UI_EVENT_DELETE, i, &event_del_label[i]);
	}
	event_prev_btn = make_button(400, 545, 110, 36, &font18, jade, "上一页", UI_EVENT_PREV,
				     0, NULL);
	event_page_label = label(512, 545, &font18, ink);
	event_next_btn = make_button(624, 545, 110, 36, &font18, jade, "下一页", UI_EVENT_NEXT,
				     0, NULL);

	/* Alarms page */
	ui_parent = page_root[PAGE_ALARMS];
	alarm_title = label(140, 100, &font32, ink);
	lv_label_set_text_static(alarm_title, "闹钟");
	alarm_summary = label_clip(850, 100, 300, &font18, fog);
	lv_obj_set_style_text_align(alarm_summary, LV_TEXT_ALIGN_RIGHT, 0);
	for (int i = 0; i < LIST_ROWS; i++) {
		int y = 160 + i * 52;
		alarm_row_box[i] = box(32, y - 23, 960, 46, card, 10);
		alarm_row_label[i] = label_clip(350, y, 610, &font18, ink);
		alarm_toggle_btn[i] = make_button(755, y, 100, 36, &font18, jade, "切换",
						  UI_ALARM_TOGGLE, i, &alarm_toggle_label[i]);
		alarm_del_btn[i] = make_button(885, y, 110, 36, &font18, seal, "删除",
					       UI_ALARM_DELETE, i, &alarm_del_label[i]);
	}
	alarm_prev_btn = make_button(400, 545, 110, 36, &font18, jade, "上一页", UI_ALARM_PREV,
				     0, NULL);
	alarm_page_label = label(512, 545, &font18, ink);
	alarm_next_btn = make_button(624, 545, 110, 36, &font18, jade, "下一页", UI_ALARM_NEXT,
				     0, NULL);

	/* Settings page */
	ui_parent = page_root[PAGE_SETTINGS];
	settings_title = label(140, 100, &font32, ink);
	lv_label_set_text_static(settings_title, "设置");
	static const char *const setting_text[3] = {"亮度", "熄屏", "提醒"};
	for (int i = 0; i < 3; i++) {
		int y = 210 + i * 105;
		settings_label[i] = label(300, y, &font24, ink);
		lv_label_set_text_static(settings_label[i], setting_text[i]);
		settings_value[i] = label(640, y, &font18, fog);
		settings_minus[i] = make_button(520, y, 56, 42, &font18, jade, "-",
						UI_BRIGHT_DOWN + i * 2, 0,
						&settings_minus_label[i]);
		settings_plus[i] = make_button(760, y, 56, 42, &font18, jade, "+",
					       UI_BRIGHT_UP + i * 2, 0,
					       &settings_plus_label[i]);
	}
	settings_light_btn = make_button(512, 520, 220, 48, &font24, jade, "背光开",
					 UI_LIGHT_TOGGLE, 0, &settings_light_label);

	/* Top navigation bar */
	ui_parent = screen;
	box(0, 0, WIDTH, 64, pine, 0);
	static const char *const nav_text[PAGE_COUNT] = {"日历", "待办", "日程", "闹钟", "设置"};
	for (int i = 0; i < PAGE_COUNT; i++) {
		nav_btn[i] = make_button(90 + i * 158, 32, 140, 42, &font24, card, nav_text[i],
					 UI_NAV, i, &nav_label[i]);
	}
	clock_text = label(915, 32, &font46, snow);

	/* Day detail overlay */
	ui_parent = screen;
	detail_panel = box(200, 70, 624, 500, pine, 20);
	detail_heading = label(512, 110, &font24, gold);
	lv_label_set_text_static(detail_heading, "日程详情");
	detail_date = label(512, 170, &font46, snow);
	for (int i = 0; i < 8; i++) {
		detail_lines[i] = label_clip(512, 225 + i * 32, 540, &font18, snow);
	}
	detail_button = lv_button_create(screen);
	style_button(detail_button, jade);
	lv_obj_set_size(detail_button, 140, 44);
	position(detail_button, 512, 515);
	lv_obj_add_event_cb(detail_button, close_detail, LV_EVENT_SHORT_CLICKED, NULL);
	detail_button_label = label(512, 515, &font18, snow);
	lv_label_set_text_static(detail_button_label, "关闭");
	draw_day_detail(false, NULL, NULL, 0);

	/* Modal notification */
	ui_parent = screen;
	alarm_panel = box(256, 120, 512, 380, pine, 20);
	alarm_heading = label(512, 175, &font32, gold);
	alarm_time = label(512, 242, &font46, snow);
	alarm_title = label(512, 330, &font18, snow);
	lv_obj_set_width(alarm_title, 460);
	lv_label_set_long_mode(alarm_title, LV_LABEL_LONG_WRAP);
	lv_obj_set_style_text_align(alarm_title, LV_TEXT_ALIGN_CENTER, 0);
	alarm_button = lv_button_create(screen);
	style_button(alarm_button, jade);
	lv_obj_set_size(alarm_button, 140, 52);
	position(alarm_button, 512, 450);
	lv_obj_add_event_cb(alarm_button, close_alarm, LV_EVENT_SHORT_CLICKED, NULL);
	alarm_button_label = label(512, 450, &font18, snow);
	lv_label_set_text_static(alarm_button_label, "关闭");
	draw_notification(false, NULL, NULL, NULL);
	draw_todo_page(NULL);
	draw_event_page(NULL);
	draw_alarm_page(NULL);
	set_app_page(PAGE_CALENDAR);
}

void draw_month(struct date focus, struct date today, bool preview)
{
	char month[16];
	draw_sidebar(focus, today, preview);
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
	visible(selection, false);
	for (int i = 0; i < 31; i++) {
		visible(dates[i], i < n);
		visible(notes[i], i < n);
		if (i >= n) {
			visible(event_marks[i], false);
			continue;
		}
		struct date d = {focus.year, focus.month, i + 1}, moon = lunar(d);
		int index = first + i, col = index % 7;
		int x = GRID_X + CELL_W / 2 + CELL_W * col,
		    cy = GRID_Y + (index / 7) * height + height / 2;
		bool selected = d.day == focus.day;
		if (selected) {
			position(selection, x, cy);
			visible(selection, true);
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
		visible(event_marks[i], marked_days[d.day]);
		if (marked_days[d.day]) {
			position(event_marks[i], x - 26, cy - 21);
			lv_obj_set_style_bg_color(event_marks[i],
						  lv_color_hex(selected ? snow : jade), 0);
		}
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

void set_event_days(const bool marks[32])
{
	memcpy(marked_days, marks, sizeof(marked_days));
}

void draw_countdown(const char *text)
{
	lv_label_set_text(countdown_label, text ? text : "");
}


void set_page_callback(page_action_cb callback)
{
	on_page_action = callback;
}

void set_app_page(int page)
{
	if (page < 0 || page >= PAGE_COUNT) {
		return;
	}
	current_page = page;
	for (int p = 0; p < PAGE_COUNT; p++) {
		visible(page_root[p], p == current_page);
		lv_obj_set_style_bg_color(nav_btn[p],
					  lv_color_hex(p == current_page ? seal : card), 0);
	}
}

static const char *empty_text_for_page(int page)
{
	if (page == PAGE_TODO) {
		return "暂无待办";
	}
	if (page == PAGE_EVENTS) {
		return "暂无日程";
	}
	return "暂无闹钟";
}

void draw_todo_page(const struct todo_view *view)
{
	char summary[64];
	int total = view ? view->total : 0, pending = view ? view->pending : 0;
	snprintf(summary, sizeof(summary), "共 %d 条 / 未完成 %d", total, pending);
	lv_label_set_text(todo_summary, summary);
	draw_pager_label(todo_page_label, view ? view->page_index : 0,
			 view ? view->page_count : 1);
	if (!view || view->count <= 0) {
		for (int i = 0; i < LIST_ROWS; i++) {
			visible(todo_row_box[i], i == 0);
			visible(todo_row_label[i], i == 0);
			visible(todo_row_btn[i], false);
			visible(todo_del_btn[i], false);
			visible(todo_del_label[i], false);
		}
		lv_label_set_text_static(todo_row_label[0], empty_text_for_page(PAGE_TODO));
		lv_obj_set_style_text_color(todo_row_label[0], lv_color_hex(fog), 0);
		return;
	}
	for (int i = 0; i < LIST_ROWS; i++) {
		bool present = i < view->count;
		visible(todo_row_box[i], present);
		visible(todo_row_btn[i], present);
		visible(todo_row_label[i], present);
		visible(todo_del_btn[i], present);
		visible(todo_del_label[i], present);
		if (!present) {
			continue;
		}
		char text[96];
		snprintf(text, sizeof(text), "[%c] %s", view->row_done[i] ? 'x' : ' ',
			 view->rows[i] ? view->rows[i] : "");
		lv_label_set_text(todo_row_label[i], text);
		lv_obj_set_style_text_color(todo_row_label[i],
					    lv_color_hex(view->row_done[i] ? fog : ink), 0);
	}
}

void draw_event_page(const struct list_view *view)
{
	char summary[48];
	int total = view ? view->total : 0;
	snprintf(summary, sizeof(summary), "共 %d 条", total);
	lv_label_set_text(event_summary, summary);
	draw_pager_label(event_page_label, view ? view->page_index : 0,
			 view ? view->page_count : 1);
	if (!view || view->count <= 0) {
		for (int i = 0; i < LIST_ROWS; i++) {
			visible(event_row_box[i], i == 0);
			visible(event_row_label[i], i == 0);
			visible(event_view_btn[i], false);
			visible(event_view_label[i], false);
			visible(event_del_btn[i], false);
			visible(event_del_label[i], false);
		}
		lv_label_set_text_static(event_row_label[0], empty_text_for_page(PAGE_EVENTS));
		lv_obj_set_style_text_color(event_row_label[0], lv_color_hex(fog), 0);
		return;
	}
	for (int i = 0; i < LIST_ROWS; i++) {
		bool present = i < view->count;
		visible(event_row_box[i], present);
		visible(event_row_label[i], present);
		visible(event_view_btn[i], present);
		visible(event_view_label[i], present);
		visible(event_del_btn[i], present);
		visible(event_del_label[i], present);
		if (!present) {
			continue;
		}
		lv_label_set_text(event_row_label[i], view->rows[i] ? view->rows[i] : "");
		lv_obj_set_style_text_color(event_row_label[i],
					    lv_color_hex(view->row_dim[i] ? fog : ink), 0);
	}
}

void draw_alarm_page(const struct list_view *view)
{
	char summary[48];
	int total = view ? view->total : 0;
	snprintf(summary, sizeof(summary), "共 %d 个", total);
	lv_label_set_text(alarm_summary, summary);
	draw_pager_label(alarm_page_label, view ? view->page_index : 0,
			 view ? view->page_count : 1);
	if (!view || view->count <= 0) {
		for (int i = 0; i < LIST_ROWS; i++) {
			visible(alarm_row_box[i], i == 0);
			visible(alarm_row_label[i], i == 0);
			visible(alarm_toggle_btn[i], false);
			visible(alarm_toggle_label[i], false);
			visible(alarm_del_btn[i], false);
			visible(alarm_del_label[i], false);
		}
		lv_label_set_text_static(alarm_row_label[0], empty_text_for_page(PAGE_ALARMS));
		lv_obj_set_style_text_color(alarm_row_label[0], lv_color_hex(fog), 0);
		return;
	}
	for (int i = 0; i < LIST_ROWS; i++) {
		bool present = i < view->count;
		visible(alarm_row_box[i], present);
		visible(alarm_row_label[i], present);
		visible(alarm_toggle_btn[i], present);
		visible(alarm_toggle_label[i], present);
		visible(alarm_del_btn[i], present);
		visible(alarm_del_label[i], present);
		if (!present) {
			continue;
		}
		lv_label_set_text(alarm_row_label[i], view->rows[i] ? view->rows[i] : "");
		lv_obj_set_style_text_color(alarm_row_label[i],
					    lv_color_hex(view->row_dim[i] ? fog : ink), 0);
	}
}

void draw_settings_page(int brightness, const char *timeout_text, const char *remind_text,
			bool light_on)
{
	char number[8];
	snprintf(number, sizeof(number), "%d", brightness);
	lv_label_set_text(settings_value[0], number);
	lv_label_set_text(settings_value[1], timeout_text ? timeout_text : "");
	lv_label_set_text(settings_value[2], remind_text ? remind_text : "");
	lv_label_set_text_static(settings_light_label, light_on ? "背光开" : "背光关");
	lv_obj_set_style_bg_color(settings_light_btn, lv_color_hex(light_on ? jade : card), 0);
}

void set_alarm_close_callback(alarm_cb callback)
{
	on_alarm_close = callback;
}

void draw_notification(bool active, const char *heading, const char *time_text,
		       const char *title)
{
	lv_obj_t *objects[] = {alarm_panel, alarm_heading, alarm_time, alarm_title,
			       alarm_button, alarm_button_label};
	for (size_t i = 0; i < sizeof(objects) / sizeof(objects[0]); i++) {
		visible(objects[i], active);
	}
	if (!active) {
		return;
	}
	lv_label_set_text(alarm_heading, heading ? heading : "");
	lv_label_set_text(alarm_time, time_text ? time_text : "");
	lv_label_set_text(alarm_title, title ? title : "");
}


void set_detail_close_callback(alarm_cb callback)
{
	on_detail_close = callback;
}

void draw_day_detail(bool active, const char *date_text, const char *const *lines, int count)
{
	lv_obj_t *objects[] = {detail_panel, detail_heading, detail_date, detail_button,
			       detail_button_label};
	for (size_t i = 0; i < sizeof(objects) / sizeof(objects[0]); i++) {
		visible(objects[i], active);
	}
	if (!active) {
		for (int i = 0; i < 8; i++) {
			visible(detail_lines[i], false);
		}
		return;
	}
	lv_label_set_text(detail_date, date_text ? date_text : "");
	for (int i = 0; i < 8; i++) {
		visible(detail_lines[i], i == 0 || i < count);
		if (i == 0 && count <= 0) {
			lv_label_set_text_static(detail_lines[i], "无日程");
			lv_obj_set_style_text_color(detail_lines[i], lv_color_hex(fog), 0);
		} else if (i < count && lines[i]) {
			lv_label_set_text(detail_lines[i], lines[i]);
			lv_obj_set_style_text_color(detail_lines[i], lv_color_hex(snow), 0);
		} else {
			lv_label_set_text_static(detail_lines[i], "");
		}
	}
}
