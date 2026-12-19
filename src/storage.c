#include <zephyr/drivers/spi.h>
#include <zephyr/sys/printk.h>

/* Identification only. Do not enable writes, mount, or format a possibly populated chip. */
#define NOR DT_NODELABEL(external_nor)
static const struct spi_dt_spec spi = SPI_DT_SPEC_GET(NOR, SPI_WORD_SET(8));
static const struct gpio_dt_spec hold = GPIO_DT_SPEC_GET(NOR, hold_gpios);
static const struct gpio_dt_spec wp = GPIO_DT_SPEC_GET(NOR, wp_gpios);

void storage_status(char *buf, size_t size)
{
	uint8_t tx[] = {0x9f, 0, 0, 0}, rx[4] = {0};
	struct spi_buf out = {.buf = tx, .len = sizeof(tx)};
	struct spi_buf in = {.buf = rx, .len = sizeof(rx)};
	const struct spi_buf_set request = {.buffers = &out, .count = 1};
	const struct spi_buf_set response = {.buffers = &in, .count = 1};

	if (!spi_is_ready_dt(&spi) || !gpio_is_ready_dt(&hold) || !gpio_is_ready_dt(&wp) ||
	    gpio_pin_configure_dt(&hold, GPIO_OUTPUT_INACTIVE) ||
	    gpio_pin_configure_dt(&wp, GPIO_OUTPUT_INACTIVE) ||
	    spi_transceive_dt(&spi, &request, &response)) {
		snprintk(buf, size, "ERR STORAGE");
		return;
	}
	if (rx[3] < 16 || rx[3] > 31 || rx[1] == 0 || rx[1] == 0xff) {
		snprintk(buf, size, "ERR JEDEC %02X%02X%02X", rx[1], rx[2], rx[3]);
		return;
	}
	snprintk(buf, size, "OK JEDEC %02X%02X%02X BYTES %u", rx[1], rx[2], rx[3], 1U << rx[3]);
}
