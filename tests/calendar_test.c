#include "control.h"
#include "lvgl_host.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>

static void check(struct date d, int y, int m, int day, const char *name)
{
	struct date l = lunar(d);
	assert(l.year == y && l.month == m && l.day == day);
	assert(!strcmp(festival(d, l), name));
}

int main(void)
{
	check((struct date){2000, 1, 1}, 1999, 11, 25, "元旦");
	check((struct date){2025, 7, 25}, 2025, -6, 1, "");
	check((struct date){2025, 10, 6}, 2025, 8, 15, "中秋");
	check((struct date){2026, 2, 16}, 2025, 12, 29, "除夕");
	check((struct date){2026, 2, 17}, 2026, 1, 1, "春节");
	check((struct date){2033, 12, 22}, 2033, -11, 1, "");
	assert(!strcmp(solar_term((struct date){2026, 12, 22}), "冬至"));
	assert(parse("SET 2024-02-29 23:59:59").action == CMD_SET);
	assert(parse("SET 2026-02-29 23:59:59").action == CMD_INVALID);
	assert(parse("SET 2026-01-01 24:00:00").action == CMD_INVALID);
	assert(parse("SET 2026-01-01 15:70:00").action == CMD_INVALID);
	assert(parse("SHOW 2099-12-31").action == CMD_SHOW);
	assert(parse("SHOW 2100-01-01").action == CMD_INVALID);
	assert(parse("SHOW 2026-00-01").action == CMD_INVALID);
	assert(parse("QUERY 2026-02-17!").action == CMD_INVALID);
	assert(parse("TODAY").action == CMD_TODAY);
	assert(parse("LIGHT OFF").action == CMD_LIGHT_OFF);
	assert(parse("GET").action == CMD_GET);
	assert(parse("TOUCH").action == CMD_TOUCH);
	assert(parse("STORAGE").action == CMD_STORAGE);
	assert(parse("SD").action == CMD_SD);
	start_display(NULL);
	int count = 0;
	struct date prev = {0};
	for (int year = 2000; year < 2100; year++) {
		int terms = 0;
		for (int month = 1; month <= 12; month++) {
			for (int day = 1; day <= days_in_month(year, month); day++) {
				struct date d = {year, month, day}, l = lunar(d);
				assert(weekday(d) == (count + 6) % 7);
				assert(l.day > 0 && l.day <= 30 && l.month && l.month >= -12 &&
				       l.month <= 12);
				if (count && l.day == 1) {
					assert(prev.day == 29 || prev.day == 30);
				} else if (count) {
					assert(l.day == prev.day + 1 && l.month == prev.month);
				}
				if (*solar_term(d)) {
					terms++;
				}
				if (year == 2026 || (day == 1 && year % 10 == 0)) {
					draw_month(d, d, false);
					draw_clock(23, 59, 59);
					lv_refr_now(NULL);
				}
				prev = l;
				count++;
			}
		}
		assert(terms == 24);
	}
	assert(count == 36525);
	assert(flushes > 365);
	lv_deinit();
	printf("%d days, all checks passed\n", count);
}
