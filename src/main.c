#include "control.h"
#include "touch.h"
#include "render.h"
#include "agenda.h"
#include "alarm.h"
#include "backlight.h"
#include "settings.h"
#include "state.h"
#include "todo.h"
#include <zephyr/cache.h>
#include <zephyr/drivers/display.h>
#include <zephyr/drivers/rtc.h>
#include <zephyr/drivers/uart.h>
#include <zephyr/kernel.h>
#include <lvgl.h>
#include <lvgl_zephyr.h>
#include <zephyr/sys/printk.h>
#include <string.h>

static const struct device *const lcd = DEVICE_DT_GET(DT_CHOSEN(zephyr_display));
static const struct device *const clock_dev = DEVICE_DT_GET(DT_NODELABEL(rtc));
static const struct device *const usb = DEVICE_DT_GET(DT_CHOSEN(zephyr_console));
static struct date preview;
static bool ui_ready;
static unsigned frames;
static bool light = true, sleeping;
static bool redraw = true;
static int active_alarm = -1;
static bool active_reminder;
static bool detail_open;
static int current_page = PAGE_CALENDAR;
static int todo_page_index, event_page_index, alarm_page_index;
static int todo_page_ids[LIST_ROWS], event_page_ids[LIST_ROWS], alarm_page_ids[LIST_ROWS];
static int last_reminder_day = -1;
static int64_t alarm_started, last_activity;

static struct date get_clock(struct rtc_time *time)
{
	if (device_is_ready(clock_dev) && !rtc_get_time(clock_dev, time)) {
		return (struct date){time->tm_year + 1900, time->tm_mon + 1, time->tm_mday};
	}
	return (struct date){0};
}

static void reply(const char *s)
{
	while (*s) {
		uart_poll_out(usb, *s++);
	}
	uart_poll_out(usb, '\r');
	uart_poll_out(usb, '\n');
}

void storage_status(char *buf, size_t size);
void sd_status(char *buf, size_t size);

static void update_backlight(void)
{
	uint8_t level = 0;
	if (active_alarm >= 0 || active_reminder) {
		level = ((k_uptime_get() - alarm_started) / 500) % 2 ? 0 : settings.brightness;
	} else if (light && !sleeping) {
		level = settings.brightness;
	}
	backlight_set_level(level);
}

static void dismiss_notification(void)
{
	if (active_alarm < 0 && !active_reminder) {
		return;
	}
	active_alarm = -1;
	active_reminder = false;
	draw_notification(false, NULL, NULL, NULL);
	last_activity = k_uptime_get();
	update_backlight();
}

static void close_day_detail(void);

static void show_event_reminder(struct date today)
{
	const char *titles[3];
	int count = agenda_matches(today, titles, 3);
	if (!count) {
		return;
	}
	char text[160], time_text[8];
	size_t used = 0;
	for (int i = 0; i < count && i < 3; i++) {
		int n = snprintf(text + used, sizeof(text) - used, "%s%s", i ? "\n" : "", titles[i]);
		if (n < 0 || (size_t)n >= sizeof(text) - used) {
			break;
		}
		used += (size_t)n;
	}
	if (count > 3) {
		snprintf(text + used, sizeof(text) - used, " +%d", count - 3);
	}
	snprintf(time_text, sizeof(time_text), "%02u:%02u", settings.reminder_hour,
		 settings.reminder_minute);
	active_reminder = true;
	alarm_started = k_uptime_get();
	sleeping = false;
	close_day_detail();
	draw_notification(true, "纪念日提醒", time_text, text);
}

static void draw_next_countdown(struct date today)
{
	char text[64] = "";
	if (valid_date(today)) {
		struct occurrence list[EVENT_COUNT];
		int count = agenda_sorted(today, list);
		for (int i = 0; i < count; i++) {
			if (!list[i].date.year || list[i].days < 0) {
				continue;
			}
			const char *title = agenda.items[list[i].index].title;
			if (list[i].days == 0) {
				snprintf(text, sizeof(text), "今天 %s", title);
			} else {
				snprintf(text, sizeof(text), "距%s %d天", title, list[i].days);
			}
			break;
		}
	}
	draw_countdown(text);
}

static bool parse_time_value(const char *s, uint8_t *hour, uint8_t *minute)
{
	if (strlen(s) != 5 || s[2] != ':' || s[0] < '0' || s[0] > '9' || s[1] < '0' ||
	    s[1] > '9' || s[3] < '0' || s[3] > '9' || s[4] < '0' || s[4] > '9') {
		return false;
	}
	int h = (s[0] - '0') * 10 + s[1] - '0', m = (s[3] - '0') * 10 + s[4] - '0';
	if (h > 23 || m > 59) {
		return false;
	}
	*hour = h;
	*minute = m;
	return true;
}

static void draw_schedule(struct date focus)
{
	bool marks[32] = {0};
	int days = days_in_month(focus.year, focus.month);
	for (int day = 1; day <= days; day++) {
		struct date d = {focus.year, focus.month, day};
		for (int i = 0; i < EVENT_COUNT; i++) {
			if (event_matches(&agenda.items[i], d)) {
				marks[day] = true;
				break;
			}
		}
	}
	set_event_days(marks);
}

static void close_day_detail(void)
{
	if (!detail_open) {
		return;
	}
	detail_open = false;
	draw_day_detail(false, NULL, NULL, 0);
	last_activity = k_uptime_get();
}

static void open_day_detail(struct date d)
{
	char date_text[16];
	static const char *const types[] = {"ONCE", "YEAR", "LUNAR"};
	char text[8][80];
	const char *lines[8];
	int count = 0;
	snprintf(date_text, sizeof(date_text), "%04u-%02u-%02u", d.year, d.month, d.day);
	for (int i = 0; i < EVENT_COUNT && count < 8; i++) {
		const struct event *e = &agenda.items[i];
		if (!event_matches(e, d)) {
			continue;
		}
		snprintf(text[count], sizeof(text[count]), "%s %s", types[e->repeat], e->title);
		lines[count] = text[count];
		count++;
	}
	detail_open = true;
	last_activity = k_uptime_get();
	draw_day_detail(true, date_text, lines, count);
}

static void refresh_todo_page(void)
{
	int ids[TODO_COUNT], total = 0;
	for (int done = 0; done <= 1; done++) {
		for (int i = 0; i < TODO_COUNT; i++) {
			if (!todo_empty(&todos[i]) && todos[i].done == done) {
				ids[total++] = i;
			}
		}
	}
	int pages = total ? (total + LIST_ROWS - 1) / LIST_ROWS : 1;
	if (todo_page_index < 0) {
		todo_page_index = 0;
	}
	if (todo_page_index >= pages) {
		todo_page_index = pages - 1;
	}
	struct todo_view view = {.count = 0,
				 .page_index = todo_page_index,
				 .page_count = pages,
				 .total = total,
				 .pending = todo_pending()};
	for (int i = 0; i < LIST_ROWS; i++) {
		todo_page_ids[i] = -1;
	}
	if (total) {
		int start = todo_page_index * LIST_ROWS;
		view.count = total - start > LIST_ROWS ? LIST_ROWS : total - start;
		for (int i = 0; i < view.count; i++) {
			int id = ids[start + i], len;
			todo_page_ids[i] = id;
			view.row_done[i] = todos[id].done;
			len = snprintf(NULL, 0, "%d. %s", id + 1, todos[id].title);
			(void)len;
			static char text[LIST_ROWS][96];
			snprintf(text[i], sizeof(text[i]), "%d. %s", id + 1, todos[id].title);
			view.rows[i] = text[i];
		}
	}
	draw_todo_page(&view);
}

static void refresh_event_page(struct date today)
{
	int total = 0;
	for (int i = 0; i < EVENT_COUNT; i++) {
		total += agenda.items[i].year != 0;
	}
	int pages = total ? (total + LIST_ROWS - 1) / LIST_ROWS : 1;
	if (event_page_index < 0) {
		event_page_index = 0;
	}
	if (event_page_index >= pages) {
		event_page_index = pages - 1;
	}
	struct list_view view = {.count = 0,
				 .page_index = event_page_index,
				 .page_count = pages,
				 .total = total};
	for (int i = 0; i < LIST_ROWS; i++) {
		event_page_ids[i] = -1;
	}
	if (total) {
		struct occurrence list[EVENT_COUNT];
		agenda_sorted(today, list);
		int start = event_page_index * LIST_ROWS;
		view.count = total - start > LIST_ROWS ? LIST_ROWS : total - start;
		static char text[LIST_ROWS][96];
		static const char *const types[] = {"ONCE", "YEAR", "LUNAR"};
		for (int i = 0; i < view.count; i++) {
			const struct occurrence *item = &list[start + i];
			const struct event *e = &agenda.items[item->index];
			event_page_ids[i] = item->index;
			snprintf(text[i], sizeof(text[i]), "%d. %04u-%02u-%02u %s %s",
				 item->index + 1, e->year, e->month, e->day, types[e->repeat],
				 e->title);
			view.rows[i] = text[i];
		}
	}
	draw_event_page(&view);
}

static void refresh_alarm_page(void)
{
	int ids[ALARM_COUNT], total = 0;
	for (int i = 0; i < ALARM_COUNT; i++) {
		if (!alarm_empty(&alarms[i])) {
			ids[total++] = i;
		}
	}
	int pages = total ? (total + LIST_ROWS - 1) / LIST_ROWS : 1;
	if (alarm_page_index < 0) {
		alarm_page_index = 0;
	}
	if (alarm_page_index >= pages) {
		alarm_page_index = pages - 1;
	}
	struct list_view view = {.count = 0,
				 .page_index = alarm_page_index,
				 .page_count = pages,
				 .total = total};
	for (int i = 0; i < LIST_ROWS; i++) {
		alarm_page_ids[i] = -1;
	}
	if (total) {
		int start = alarm_page_index * LIST_ROWS;
		view.count = total - start > LIST_ROWS ? LIST_ROWS : total - start;
		static char text[LIST_ROWS][96];
		for (int i = 0; i < view.count; i++) {
			int id = ids[start + i];
			const struct alarm *a = &alarms[id];
			alarm_page_ids[i] = id;
			view.row_dim[i] = !a->enabled;
			snprintf(text[i], sizeof(text[i]), "%d. %02u:%02u %s %s", id + 1,
				 a->hour, a->minute, a->enabled ? "ON" : "OFF", a->title);
			view.rows[i] = text[i];
		}
	}
	draw_alarm_page(&view);
}

static void refresh_settings_page(void)
{
	char timeout_text[16], remind_text[16];
	if (!settings.idle_seconds) {
		strcpy(timeout_text, "关闭");
	} else {
		snprintf(timeout_text, sizeof(timeout_text), "%u秒", settings.idle_seconds);
	}
	if (settings.reminder_enabled) {
		snprintf(remind_text, sizeof(remind_text), "%02u:%02u", settings.reminder_hour,
			 settings.reminder_minute);
	} else {
		strcpy(remind_text, "关闭");
	}
	draw_settings_page(settings.brightness, timeout_text, remind_text, light);
}

static void handle(const char *line)
{
	last_activity = k_uptime_get();
	struct rtc_time t = {0};
	char buf[192];
	if (!strcmp(line, "EVENT STOP")) {
		if (active_reminder) {
			dismiss_notification();
		}
		reply("OK");
		return;
	}
	if (!strncmp(line, "EVENT REMIND ", 13)) {
		struct settings next = settings;
		const char *value = line + 13;
		if (!strcmp(value, "OFF")) {
			next.reminder_enabled = 0;
		} else if (parse_time_value(value, &next.reminder_hour, &next.reminder_minute)) {
			next.reminder_enabled = 1;
		} else {
			reply("ERR INPUT");
			return;
		}
		if (!state_save_settings(&next)) {
			reply("ERR STORAGE");
			return;
		}
		settings = next;
		last_reminder_day = -1;
		redraw = true;
		reply("OK");
		return;
	}
	if (!strncmp(line, "EVENT ", 6)) {
		if (agenda_command(line, get_clock(&t), buf, sizeof(buf))) {
			redraw = true;
			last_reminder_day = -1;
		}
		reply(buf);
		return;
	}
	if (!strncmp(line, "ALARM ", 6)) {
		if (!strcmp(line, "ALARM STOP")) {
			dismiss_notification();
			reply("OK");
			return;
		}
		if (alarm_command(line, buf, sizeof(buf))) {
			redraw = true;
		}
		reply(buf);
		return;
	}
	if (!strncmp(line, "TODO ", 5)) {
		if (todo_command(line, buf, sizeof(buf))) {
			redraw = true;
		}
		reply(buf);
		return;
	}
	if (!strcmp(line, "SD BACKUP")) {
		state_backup_sd(buf, sizeof(buf));
		reply(buf);
		return;
	}
	if (!strcmp(line, "SD RESTORE")) {
		if (state_restore_sd(buf, sizeof(buf))) {
			redraw = true;
			last_reminder_day = -1;
			todo_page_index = event_page_index = alarm_page_index = 0;
			update_backlight();
		}
		reply(buf);
		return;
	}
	if (!strcmp(line, "SD EXPORT")) {
		state_export_text(buf, sizeof(buf));
		reply(buf);
		return;
	}
	if (!strcmp(line, "SD IMPORT")) {
		if (state_import_text(buf, sizeof(buf))) {
			redraw = true;
			last_reminder_day = -1;
			todo_page_index = event_page_index = alarm_page_index = 0;
			update_backlight();
		}
		reply(buf);
		return;
	}
	struct command c = parse(line);
	switch (c.action) {
	case CMD_SET:
		t.tm_year = c.date.year - 1900;
		t.tm_mon = c.date.month - 1;
		t.tm_mday = c.date.day;
		t.tm_wday = weekday(c.date);
		t.tm_hour = c.hour;
		t.tm_min = c.minute;
		t.tm_sec = c.second;
		if (!device_is_ready(clock_dev) || rtc_set_time(clock_dev, &t)) {
			reply("ERR RTC");
			return;
		}
		last_reminder_day = -1;
		close_day_detail();
		__fallthrough;
	case CMD_TODAY:
		close_day_detail();
		preview = (struct date){0};
		break;
	case CMD_SHOW:
		close_day_detail();
		preview = preview_for(c.date, get_clock(&t));
		break;
	case CMD_LIGHT_ON:
	case CMD_LIGHT_OFF:
		if (!ui_ready) {
			reply("ERR LCD");
			return;
		}
		light = c.action == CMD_LIGHT_ON;
		sleeping = false;
		update_backlight();
		break;
	case CMD_LIGHT_LEVEL: {
		struct settings next = settings;
		next.brightness = c.value;
		if (!state_save_settings(&next)) {
			reply("ERR STORAGE");
			return;
		}
		settings = next;
		update_backlight();
		break;
	}
	case CMD_LIGHT_TIMEOUT: {
		struct settings next = settings;
		next.idle_seconds = c.value;
		if (!state_save_settings(&next)) {
			reply("ERR STORAGE");
			return;
		}
		settings = next;
		sleeping = false;
		last_activity = k_uptime_get();
		update_backlight();
		break;
	}
	case CMD_SETTINGS: {
		char remind[8] = "OFF";
		if (settings.reminder_enabled) {
			snprintk(remind, sizeof(remind), "%02u:%02u", settings.reminder_hour,
				 settings.reminder_minute);
		}
		snprintk(buf, sizeof(buf), "OK BRIGHTNESS %u TIMEOUT %u LIGHT %d REMIND %s",
			 settings.brightness, settings.idle_seconds, light, remind);
		reply(buf);
		return;
	}
	case CMD_PROTO:
		reply("OK PROTO 1");
		return;
	case CMD_GET:
	case CMD_QUERY: {
		struct date d = c.action == CMD_GET ? get_clock(&t) : c.date;
		if (!valid_date(d)) {
			reply("ERR UNSET");
			return;
		}
		struct date l = lunar(d);
		struct date view = preview.year ? preview : d;
		if (c.action == CMD_GET) {
			snprintk(buf, sizeof(buf),
				 "OK %04d-%02d-%02d %02d:%02d:%02d LUNAR %d %d %d "
				 "VIEW %04d-%02d-%02d %s LCD %d LIGHT %d FRAMES %u "
				 "BRIGHT %u TIMEOUT %u",
				 d.year, d.month, d.day, t.tm_hour, t.tm_min, t.tm_sec, l.year,
				 l.month, l.day, view.year, view.month, view.day,
				 preview.year ? "FIXED" : "LIVE", ui_ready, light, frames,
				 settings.brightness, settings.idle_seconds);
		} else {
			snprintk(buf, sizeof(buf),
				 "OK LUNAR %d %d %d WEEKDAY %d FESTIVAL [%s] TERM [%s]", l.year,
				 l.month, l.day, weekday(d), festival(d, l), solar_term(d));
		}
		reply(buf);
		return;
	}
	case CMD_SD:
		sd_status(buf, sizeof(buf));
		reply(buf);
		return;
	case CMD_STORAGE:
		storage_status(buf, sizeof(buf));
		reply(buf);
		return;
	case CMD_TOUCH:
		touch_status(buf, sizeof(buf));
		reply(buf);
		return;
	case CMD_HELP:
		reply("OK GET | SET YYYY-MM-DD HH:MM:SS | SHOW YYYY-MM-DD | QUERY YYYY-MM-DD | "
		      "TODAY | TOUCH | STORAGE | SD | SD BACKUP | SD RESTORE | SD EXPORT | SD IMPORT | "
		      "EVENT LIST/GET/ADD/DEL/CLEAR/REMIND/STOP | "
		      "ALARM LIST/GET/ADD/DEL/ON/OFF/STOP/CLEAR | "
		      "TODO LIST/GET/ADD/DEL/DONE/UNDO/TOGGLE/CLEAR | "
		      "LIGHT ON/OFF/LEVEL/TIMEOUT | SETTINGS | PROTO");
		return;
	default:
		reply("ERR INPUT");
		return;
	}
	redraw = true;
	reply("OK");
}

static void poll_commands(void)
{
	static char line[64];
	static unsigned n;
	static bool invalid;
	unsigned char c;
	for (int i = 0; i < 128 && !uart_poll_in(usb, &c); i++) {
		if (c == '\n' || c == '\r') {
			line[n] = 0;
			if (invalid) {
				reply("ERR INPUT");
			} else if (n) {
				handle(line);
			}
			n = 0;
			invalid = false;
		} else if (c < 32 || c == 127 || n >= sizeof(line) - 1) {
			invalid = true;
		} else {
			line[n++] = c;
		}
	}
}

/* Detect bad SDRAM data/address lines before turning on the backlight. */
static bool check_frame(uint16_t *p)
{
	if (!p || !device_is_ready(DEVICE_DT_GET(DT_NODELABEL(sdram)))) {
		return false;
	}
	uint32_t *words = (uint32_t *)p;
	const size_t bytes = WIDTH * HEIGHT * sizeof(*p);
	for (size_t i = 0; i < bytes / 4; i++) {
		words[i] = 0x5aa5a55aU ^ (i * 2654435761U);
	}
	sys_cache_data_flush_and_invd_range(p, bytes);
	for (size_t i = 0; i < bytes / 4; i++) {
		if (words[i] != (0x5aa5a55aU ^ (i * 2654435761U))) {
			return false;
		}
	}
	return true;
}

static struct date focus_date(struct date today)
{
	return preview.year ? preview : (valid_date(today) ? today : (struct date){2026, 1, 1});
}

static const uint16_t timeout_presets[] = {0, 30, 60, 120, 300, 600, 1800, 3600};
static const int16_t reminder_presets[] = {-1, 8 * 60, 9 * 60, 12 * 60, 20 * 60};

static int nearest_index_u16(uint16_t value, const uint16_t *values, int count)
{
	int best = 0, best_diff = 0x7fffffff;
	for (int i = 0; i < count; i++) {
		int diff = values[i] > value ? values[i] - value : value - values[i];
		if (diff < best_diff) {
			best_diff = diff;
			best = i;
		}
	}
	return best;
}

static int nearest_index_s16(int value, const int16_t *values, int count)
{
	int best = 0, best_diff = 0x7fffffff;
	for (int i = 0; i < count; i++) {
		int diff = values[i] > value ? values[i] - value : value - values[i];
		if (diff < best_diff) {
			best_diff = diff;
			best = i;
		}
	}
	return best;
}

static void on_page_action(int action, int arg)
{
	last_activity = k_uptime_get();
	switch (action) {
	case UI_NAV:
		if (arg >= 0 && arg < PAGE_COUNT) {
			close_day_detail();
			current_page = arg;
			set_app_page(current_page);
			redraw = true;
		}
		break;
	case UI_TODO_TOGGLE:
		if (arg >= 0 && arg < LIST_ROWS) {
			int id = todo_page_ids[arg];
			if (id >= 0 && !todo_set_done(id, !todos[id].done)) {
				redraw = true;
			}
		}
		break;
	case UI_TODO_DELETE:
		if (arg >= 0 && arg < LIST_ROWS) {
			int id = todo_page_ids[arg];
			if (id >= 0 && !todo_delete(id)) {
				redraw = true;
			}
		}
		break;
	case UI_TODO_PREV:
	case UI_TODO_NEXT: {
		int total = todo_count();
		int pages = total ? (total + LIST_ROWS - 1) / LIST_ROWS : 1;
		int delta = action == UI_TODO_NEXT ? 1 : -1;
		todo_page_index = (todo_page_index + delta + pages) % pages;
		redraw = true;
		break;
	}
	case UI_EVENT_VIEW:
		if (arg >= 0 && arg < LIST_ROWS) {
			int id = event_page_ids[arg];
			if (id >= 0 && agenda.items[id].year) {
				struct rtc_time t = {0};
				struct date today = get_clock(&t);
				struct date chosen = {agenda.items[id].year, agenda.items[id].month,
						      agenda.items[id].day};
				close_day_detail();
				preview = preview_for(chosen, today);
				current_page = PAGE_CALENDAR;
				set_app_page(current_page);
				redraw = true;
			}
		}
		break;
	case UI_EVENT_DELETE:
		if (arg >= 0 && arg < LIST_ROWS) {
			int id = event_page_ids[arg];
			if (id >= 0 && !agenda_delete(id)) {
				redraw = true;
				last_reminder_day = -1;
			}
		}
		break;
	case UI_EVENT_PREV:
	case UI_EVENT_NEXT: {
		int total = 0;
		for (int i = 0; i < EVENT_COUNT; i++) {
			total += agenda.items[i].year != 0;
		}
		int pages = total ? (total + LIST_ROWS - 1) / LIST_ROWS : 1;
		int delta = action == UI_EVENT_NEXT ? 1 : -1;
		event_page_index = (event_page_index + delta + pages) % pages;
		redraw = true;
		break;
	}
	case UI_ALARM_TOGGLE:
		if (arg >= 0 && arg < LIST_ROWS) {
			int id = alarm_page_ids[arg];
			if (id >= 0 && !alarm_enable(id, !alarms[id].enabled)) {
				redraw = true;
			}
		}
		break;
	case UI_ALARM_DELETE:
		if (arg >= 0 && arg < LIST_ROWS) {
			int id = alarm_page_ids[arg];
			if (id >= 0 && !alarm_delete(id)) {
				redraw = true;
			}
		}
		break;
	case UI_ALARM_PREV:
	case UI_ALARM_NEXT: {
		int total = alarm_due_count();
		int pages = total ? (total + LIST_ROWS - 1) / LIST_ROWS : 1;
		int delta = action == UI_ALARM_NEXT ? 1 : -1;
		alarm_page_index = (alarm_page_index + delta + pages) % pages;
		redraw = true;
		break;
	}
	case UI_BRIGHT_DOWN:
	case UI_BRIGHT_UP: {
		struct settings next = settings;
		int value = (int)next.brightness + (action == UI_BRIGHT_UP ? 1 : -1);
		if (value < 1) {
			value = 1;
		}
		if (value > BRIGHTNESS_MAX) {
			value = BRIGHTNESS_MAX;
		}
		next.brightness = value;
		if (next.brightness != settings.brightness && state_save_settings(&next)) {
			settings = next;
			update_backlight();
			redraw = true;
		}
		break;
	}
	case UI_TIMEOUT_DOWN:
	case UI_TIMEOUT_UP: {
		struct settings next = settings;
		int count = sizeof(timeout_presets) / sizeof(timeout_presets[0]);
		int idx = nearest_index_u16(next.idle_seconds, timeout_presets, count);
		idx = (idx + (action == UI_TIMEOUT_UP ? 1 : -1) + count) % count;
		next.idle_seconds = timeout_presets[idx];
		if (next.idle_seconds != settings.idle_seconds && state_save_settings(&next)) {
			settings = next;
			sleeping = false;
			last_activity = k_uptime_get();
			redraw = true;
		}
		break;
	}
	case UI_REMIND_DOWN:
	case UI_REMIND_UP: {
		struct settings next = settings;
		int count = sizeof(reminder_presets) / sizeof(reminder_presets[0]);
		int current = next.reminder_enabled
			      ? next.reminder_hour * 60 + next.reminder_minute
			      : -1;
		int idx = nearest_index_s16(current, reminder_presets, count);
		idx = (idx + (action == UI_REMIND_UP ? 1 : -1) + count) % count;
		int value = reminder_presets[idx];
		next.reminder_enabled = value >= 0;
		if (value >= 0) {
			next.reminder_hour = value / 60;
			next.reminder_minute = value % 60;
		}
		if (state_save_settings(&next)) {
			settings = next;
			last_reminder_day = -1;
			redraw = true;
		}
		break;
	}
	case UI_LIGHT_TOGGLE:
		light = !light;
		sleeping = false;
		update_backlight();
		redraw = true;
		break;
	default:
		break;
	}
}

static void refresh(void)
{
	static struct date previous;
	static int last_second = -1;
	struct rtc_time t = {0};
	struct date today = get_clock(&t);
	if (!ui_ready) {
		return;
	}
	if (preview.year && !preview_for(preview, today).year) {
		preview = (struct date){0};
		redraw = true;
	}
	bool synced = valid_date(today);
	struct date focus = focus_date(today);
	bool full = redraw || today.day != previous.day || today.month != previous.month ||
		    today.year != previous.year;
	if (synced) {
		int due = alarm_poll(today, t.tm_hour, t.tm_min);
		if (due >= 0 && active_alarm < 0 && !active_reminder) {
			char time_text[8];
			active_alarm = due;
			alarm_started = k_uptime_get();
			sleeping = false;
			snprintf(time_text, sizeof(time_text), "%02u:%02u", alarms[due].hour,
				 alarms[due].minute);
			close_day_detail();
			draw_notification(true, "闹钟提醒", time_text, alarms[due].title);
			redraw = true;
			full = true;
		}
		if (active_alarm < 0 && !active_reminder && settings.reminder_enabled) {
			int day = days_between((struct date){2000, 1, 1}, today);
			int now_min = t.tm_hour * 60 + t.tm_min;
			int remind_min = settings.reminder_hour * 60 + settings.reminder_minute;
			if (day != last_reminder_day && now_min >= remind_min &&
			    agenda_matches(today, NULL, 0) > 0) {
				last_reminder_day = day;
				show_event_reminder(today);
				redraw = true;
				full = true;
			}
		}
	}
	if (!full && last_second == t.tm_sec) {
		return;
	}
	if (full) {
		draw_schedule(focus);
		draw_next_countdown(today);
		refresh_todo_page();
		refresh_event_page(today);
		refresh_alarm_page();
		refresh_settings_page();
		draw_month(focus, today, preview.year != 0);
	}
	draw_clock(synced ? t.tm_hour : -1, t.tm_min, t.tm_sec);
	redraw = false;
	previous = today;
	last_second = t.tm_sec;
}

static void on_gesture(struct point from, struct point to)
{
	last_activity = k_uptime_get();
	if (active_alarm >= 0 || active_reminder) {
		dismiss_notification();
		return;
	}
	if (detail_open) {
		close_day_detail();
		return;
	}
	if (sleeping) {
		sleeping = false;
		update_backlight();
		return;
	}
	if (to.x == 0 && to.y == 0) {
		if (current_page == PAGE_CALENDAR) {
			preview = (struct date){0};
			redraw = true;
		}
		return;
	}
	if (current_page != PAGE_CALENDAR || to.y < 64) {
		return;
	}
	struct rtc_time t = {0};
	struct date today = get_clock(&t), selected;
	struct date focus = focus_date(today);
	bool changed = gesture(from, to, focus, &selected);
	if (light && changed) {
		if (selected.year && selected.year == focus.year &&
		    selected.month == focus.month && selected.day == focus.day) {
			open_day_detail(selected);
		} else {
			preview = preview_for(selected, today);
			redraw = true;
		}
	}
}

static void frame_done(lv_event_t *event)
{
	(void)event;
	frames++;
}

int calendar_usb_start(void);

int main(void)
{
	calendar_usb_start();
	state_init();
	touch_init();
	if (device_is_ready(lcd) && check_frame(display_get_framebuffer(lcd)) && !lvgl_init()) {
		lv_display_add_event_cb(lv_display_get_default(), frame_done, LV_EVENT_FLUSH_FINISH,
					NULL);
		set_alarm_close_callback(dismiss_notification);
		set_detail_close_callback(close_day_detail);
		set_page_callback(on_page_action);
		calendar_screen_create(on_gesture);
		set_app_page(current_page);
		touch_register();
		backlight_init();
		ui_ready = true;
		last_activity = k_uptime_get();
		refresh();
		lv_refr_now(NULL);
		update_backlight();
	}
	for (;;) {
		if (device_is_ready(usb)) {
			poll_commands();
		}
		if (ui_ready) {
			if (light && !sleeping && !detail_open && active_alarm < 0 &&
			    !active_reminder && settings.idle_seconds &&
			    k_uptime_get() - last_activity >= (int64_t)settings.idle_seconds * 1000) {
				sleeping = true;
			}
			update_backlight();
		}
		refresh();
		if (ui_ready) {
			lv_timer_handler();
		}
		k_sleep(K_MSEC(5));
	}
}
