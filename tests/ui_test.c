#include "lvgl_host.h"

static const struct date today = {2026, 12, 19};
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

static void interact(lv_indev_t *dev, int x, int y, int end_x)
{
	sample.point = (lv_point_t){x, y};
	sample.state = LV_INDEV_STATE_PRESSED;
	lv_indev_read(dev);
	sample.point.x = end_x;
	lv_indev_read(dev);
	sample.state = LV_INDEV_STATE_RELEASED;
	lv_indev_read(dev);
	draw_month(preview.year ? preview : today, today, preview.year != 0);
	lv_refr_now(NULL);
}

int main(void)
{
	start_display(select_date);
	lv_indev_t *dev = lv_indev_create();
	lv_indev_set_type(dev, LV_INDEV_TYPE_POINTER);
	lv_indev_set_read_cb(dev, pointer);
	draw_month(today, today, false);
	draw_clock(12, 15, 0);
	lv_refr_now(NULL);
	const int button = 52 * WIDTH + 890;
	uint16_t plain = front[button];
	interact(dev, 761, 354, 761);
	assert(preview.day == 18 && front[button] != plain);
	interact(dev, 855, 354, 855);
	assert(!preview.year && front[button] == plain);
	interact(dev, 850, 350, 450);
	assert(preview.year == 2027 && preview.month == 1);
	interact(dev, 926, 52, 926);
	assert(!preview.year && front[button] == plain);
	interact(dev, 420, 330, 810);
	assert(preview.year == 2026 && preview.month == 11);
	interact(dev, 160, 250, 160);
	assert(!preview.year);
	lv_deinit();
}
