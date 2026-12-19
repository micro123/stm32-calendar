#include "storage.h"
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/spi.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <string.h>

/* Identification by default; writes only touch the reserved state sectors. */
#define NOR DT_NODELABEL(external_nor)
#define PAGE_SIZE 256
#define SECTOR_SIZE 4096
static const struct spi_dt_spec spi = SPI_DT_SPEC_GET(NOR, SPI_WORD_SET(8));
static const struct gpio_dt_spec hold = GPIO_DT_SPEC_GET(NOR, hold_gpios);
static const struct gpio_dt_spec wp = GPIO_DT_SPEC_GET(NOR, wp_gpios);
static bool configured, ready;
static uint8_t jedec[3];
static uint32_t capacity;
static const uint8_t wren_cmd = 0x06, rdsr_cmd = 0x05;
static const uint8_t rdid_cmd = 0x9f;
static const uint8_t read_cmd = 0x03, program_cmd = 0x02, erase_cmd = 0x20;

static bool transfer(const uint8_t *tx, uint8_t *rx, size_t len)
{
	struct spi_buf out = {.buf = (void *)tx, .len = len};
	struct spi_buf in = {.buf = rx, .len = len};
	const struct spi_buf_set request = {.buffers = &out, .count = 1};
	const struct spi_buf_set response = {.buffers = &in, .count = 1};
	return spi_transceive_dt(&spi, &request, &response) == 0;
}

static bool command(const uint8_t *tx, uint8_t *rx, size_t len)
{
	return configured && transfer(tx, rx, len);
}

static bool probe(void)
{
	uint8_t tx[4] = {rdid_cmd, 0, 0, 0}, rx[4] = {0};
	if (!spi_is_ready_dt(&spi) || !gpio_is_ready_dt(&hold) || !gpio_is_ready_dt(&wp)) {
		return false;
	}
	if (!configured) {
		if (gpio_pin_configure_dt(&hold, GPIO_OUTPUT_INACTIVE) ||
		    gpio_pin_configure_dt(&wp, GPIO_OUTPUT_INACTIVE)) {
			return false;
		}
		configured = true;
	}
	if (!command(tx, rx, sizeof(tx)) || rx[3] < 16 || rx[3] > 31 || rx[1] == 0 ||
	    rx[1] == 0xff) {
		ready = false;
		return false;
	}
	jedec[0] = rx[1];
	jedec[1] = rx[2];
	jedec[2] = rx[3];
	capacity = 1U << rx[3];
	ready = true;
	return true;
}

bool ext_flash_init(void)
{
	return probe();
}

uint32_t ext_flash_size(void)
{
	return ready ? capacity : 0;
}

static bool wait_ready(void)
{
	uint8_t tx[2] = {rdsr_cmd, 0}, rx[2];
	for (int i = 0; i < 2000; i++) {
		if (!command(tx, rx, sizeof(tx))) {
			return false;
		}
		if (!(rx[1] & 1)) {
			return true;
		}
		k_msleep(1);
	}
	return false;
}

static bool write_enable(void)
{
	uint8_t rx = 0;
	return command(&wren_cmd, &rx, 1);
}

bool ext_flash_read(uint32_t offset, void *buf, size_t len)
{
	if (!ready && !probe()) {
		return false;
	}
	if (offset > capacity || len > capacity - offset) {
		return false;
	}
	uint8_t *out = buf;
	while (len) {
		size_t chunk = len > PAGE_SIZE ? PAGE_SIZE : len;
		uint8_t tx[4 + PAGE_SIZE], rx[4 + PAGE_SIZE];
		tx[0] = read_cmd;
		tx[1] = offset >> 16;
		tx[2] = offset >> 8;
		tx[3] = offset;
		memset(tx + 4, 0, chunk);
		if (!command(tx, rx, 4 + chunk)) {
			return false;
		}
		memcpy(out, rx + 4, chunk);
		out += chunk;
		offset += chunk;
		len -= chunk;
	}
	return true;
}

bool ext_flash_program(uint32_t offset, const void *data, size_t len)
{
	if (!ready && !probe()) {
		return false;
	}
	if (offset > capacity || len > capacity - offset) {
		return false;
	}
	const uint8_t *in = data;
	while (len) {
		size_t chunk = PAGE_SIZE - (offset & (PAGE_SIZE - 1));
		if (chunk > len) {
			chunk = len;
		}
		if (!write_enable()) {
			return false;
		}
		uint8_t tx[4 + PAGE_SIZE], rx[4 + PAGE_SIZE];
		tx[0] = program_cmd;
		tx[1] = offset >> 16;
		tx[2] = offset >> 8;
		tx[3] = offset;
		memcpy(tx + 4, in, chunk);
		if (!command(tx, rx, 4 + chunk) || !wait_ready()) {
			return false;
		}
		in += chunk;
		offset += chunk;
		len -= chunk;
	}
	return true;
}

bool ext_flash_erase_sector(uint32_t offset)
{
	if (!ready && !probe()) {
		return false;
	}
	if (offset >= capacity || offset % SECTOR_SIZE) {
		return false;
	}
	if (!write_enable()) {
		return false;
	}
	uint8_t tx[4] = {erase_cmd, offset >> 16, offset >> 8, offset}, rx[4];
	return command(tx, rx, sizeof(tx)) && wait_ready();
}

void storage_status(char *buf, size_t size)
{
	if (!probe()) {
		snprintk(buf, size, "ERR STORAGE");
		return;
	}
	snprintk(buf, size, "OK JEDEC %02X%02X%02X BYTES %u", jedec[0], jedec[1], jedec[2],
		 capacity);
}
