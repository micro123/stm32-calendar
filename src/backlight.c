#include "backlight.h"
#include <zephyr/drivers/gpio.h>
#include <zephyr/kernel.h>

#define LCD DT_NODELABEL(ltdc)
static const struct gpio_dt_spec bl = GPIO_DT_SPEC_GET(LCD, bl_ctrl_gpios);
static volatile uint8_t level, phase;

static void pwm_tick(struct k_timer *timer)
{
	(void)timer;
	if (phase >= 10) {
		phase = 0;
	}
	phase++;
	gpio_pin_set_dt(&bl, phase <= level);
}

K_TIMER_DEFINE(bl_pwm, pwm_tick, NULL);

void backlight_init(void)
{
	if (!gpio_is_ready_dt(&bl)) {
		return;
	}
	gpio_pin_configure_dt(&bl, GPIO_OUTPUT_INACTIVE);
	level = 0;
	k_timer_stop(&bl_pwm);
}

void backlight_set_level(uint8_t value)
{
	if (!gpio_is_ready_dt(&bl) || value == level) {
		return;
	}
	level = value > 10 ? 10 : value;
	if (level == 0) {
		k_timer_stop(&bl_pwm);
		gpio_pin_set_dt(&bl, 0);
	} else if (level >= 10) {
		k_timer_stop(&bl_pwm);
		gpio_pin_set_dt(&bl, 1);
	} else {
		phase = 0;
		gpio_pin_set_dt(&bl, 1);
		k_timer_start(&bl_pwm, K_USEC(100), K_USEC(100));
	}
}

uint8_t backlight_get_level(void)
{
	return level;
}
