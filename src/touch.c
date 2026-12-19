#include "touch.h"
#include "render.h"
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/byteorder.h>
#include <zephyr/sys/printk.h>

#define PANEL DT_NODELABEL(touch)
static const struct device *const bus = DEVICE_DT_GET(DT_BUS(PANEL));
static const struct gpio_dt_spec rst = GPIO_DT_SPEC_GET(PANEL, reset_gpios);
static const struct gpio_dt_spec irq = GPIO_DT_SPEC_GET(PANEL, irq_gpios);
static uint16_t addr, width, height;
static char id[5];
static unsigned releases, errors;
static struct point start, last;

static int read_reg(uint16_t reg, void *data, size_t size)
{
	uint8_t prefix[2];
	sys_put_be16(reg, prefix);
	return i2c_write_read(bus, addr, prefix, sizeof(prefix), data, size);
}

void touch_init(void)
{
	/* Select 0x5d at reset. Keep the panel's factory calibration intact. */
	if (!device_is_ready(bus) || !gpio_is_ready_dt(&rst) || !gpio_is_ready_dt(&irq) ||
	    gpio_pin_configure_dt(&rst, GPIO_OUTPUT_ACTIVE)) return;
	int rc = gpio_pin_configure_dt(&irq, GPIO_OUTPUT_INACTIVE);
	k_msleep(20);
	if (gpio_pin_set_dt(&rst, 0) || rc) return;
	k_msleep(55);
	if (gpio_pin_configure_dt(&irq, GPIO_INPUT)) return;
	k_msleep(50);
	const uint16_t choices[] = {DT_REG_ADDR(PANEL), DT_PROP(PANEL, alt_addr)};
	for (int i = 0; i < ARRAY_SIZE(choices); i++) {
		uint8_t dims[4];
		addr = choices[i];
		if (read_reg(0x8140, id, 4) || id[0] != '9' ||
		    read_reg(0x8048, dims, sizeof(dims))) continue;
		width = sys_get_le16(dims);
		height = sys_get_le16(dims+2);
		if (width && height) return;
	}
	addr = 0;
}

bool touch_poll(struct point *from, struct point *to)
{
	static bool down, cancel;
	uint8_t state, xy[4];
	const uint8_t ack[] = {0x81, 0x4e, 0};
	if (!addr) return false;
	if (read_reg(0x814e, &state, 1)) goto failure;
	if (!(state & 0x80)) return false;
	int count = state & 15;
	if (count == 1 && read_reg(0x8150, xy, sizeof(xy))) goto failure;
	if (i2c_write(bus, ack, sizeof(ack), addr)) goto failure;
	if (!count) {
		bool complete = down && !cancel;
		down = cancel = false;
		if (complete) {
			*from = start;
			*to = last;
			releases++;
		}
		return complete;
	}
	if (count != 1) {
		cancel = true;
		return false;
	}
	int x = sys_get_le16(xy), y = sys_get_le16(xy+2);
	if (width < height) {
		last = (struct point){y*WIDTH/height, x*HEIGHT/width};
	} else {
		last = (struct point){x*WIDTH/width, y*HEIGHT/height};
	}
	last.x = MIN(last.x, WIDTH-1);
	last.y = MIN(last.y, HEIGHT-1);
	if (!down) start = last;
	down = true;
	return false;
failure:
	errors++;
	cancel = down;
	return false;
}

void touch_status(char *buf, size_t size)
{
	if (!addr) {
		snprintk(buf, size, "ERR TOUCH");
		return;
	}
	snprintk(buf, size, "OK GT%s 0x%02x %ux%u COUNT %u FROM %d %d TO %d %d ERRORS %u",
		 id, addr, width, height, releases, start.x, start.y, last.x, last.y, errors);
}
