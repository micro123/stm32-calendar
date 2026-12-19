#include "control.h"
#include "touch.h"
#include "render.h"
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
static bool light, redraw = true;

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

static void handle(const char *line)
{
	struct command c = parse(line);
	struct rtc_time t = {0};
	char buf[192];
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
		__fallthrough;
	case CMD_TODAY:
		preview = (struct date){0};
		break;
	case CMD_SHOW:
		preview = preview_for(c.date, get_clock(&t));
		break;
	case CMD_LIGHT_ON:
	case CMD_LIGHT_OFF:
		if (!ui_ready || (c.action == CMD_LIGHT_ON ? display_blanking_off(lcd)
							   : display_blanking_on(lcd))) {
			reply("ERR LCD");
			return;
		}
		light = c.action == CMD_LIGHT_ON;
		break;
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
				 "VIEW %04d-%02d-%02d %s LCD %d LIGHT %d FRAMES %u",
				 d.year, d.month, d.day, t.tm_hour, t.tm_min, t.tm_sec, l.year,
				 l.month, l.day, view.year, view.month, view.day,
				 preview.year ? "FIXED" : "LIVE", ui_ready, light, frames);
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
		      "TODAY | TOUCH | STORAGE | SD | LIGHT ON/OFF");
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
		} else if (c < 32 || c > 126 || n >= sizeof(line) - 1) {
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
	if (!full && last_second == t.tm_sec) {
		return;
	}
	if (full) {
		draw_month(focus, today, preview.year != 0);
	}
	draw_clock(synced ? t.tm_hour : -1, t.tm_min, t.tm_sec);
	redraw = false;
	previous = today;
	last_second = t.tm_sec;
}

static void on_gesture(struct point from, struct point to)
{
	struct rtc_time t = {0};
	struct date today = get_clock(&t), selected;
	if (light && gesture(from, to, focus_date(today), &selected)) {
		preview = preview_for(selected, today);
		redraw = true;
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
	touch_init();
	if (device_is_ready(lcd) && check_frame(display_get_framebuffer(lcd)) && !lvgl_init()) {
		lv_display_add_event_cb(lv_display_get_default(), frame_done, LV_EVENT_FLUSH_FINISH,
					NULL);
		calendar_screen_create(on_gesture);
		touch_register();
		ui_ready = true;
		refresh();
		lv_refr_now(NULL);
		light = display_blanking_off(lcd) == 0;
	}
	for (;;) {
		if (device_is_ready(usb)) {
			poll_commands();
		}
		refresh();
		if (ui_ready) {
			lv_timer_handler();
		}
		k_sleep(K_MSEC(5));
	}
}
