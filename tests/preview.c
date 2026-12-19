#include "lvgl_host.h"
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv)
{
	struct date today = {2026, 12, 19};
	if (argc == 4) {
		today = (struct date){atoi(argv[1]), atoi(argv[2]), atoi(argv[3])};
	}
	if (!valid_date(today)) {
		return 1;
	}
	start_display(NULL);
	set_app_page(PAGE_CALENDAR);
	draw_month(today, today, false);
	draw_clock(11, 35, 29);
	lv_refr_now(NULL);
	assert(flushes == 1);
	fwrite(front, sizeof(pixels[0]), 1, stdout);
	lv_deinit();
}
