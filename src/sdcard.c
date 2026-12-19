#include <zephyr/sd/sdmmc.h>
#include <zephyr/sys/printk.h>
#include "sd_layout.h"

static const struct device *const host = DEVICE_DT_GET(DT_NODELABEL(sdmmc1));

static int read_sector(void *ctx, uint32_t lba, uint8_t *sector)
{
	return sdmmc_read_blocks(ctx, sector, lba, 1);
}

/* Probe only when requested. No card-detect line is available on this board. */
void sd_status(char *buf, size_t size)
{
	static uint8_t sector[512] __aligned(32);
	struct sd_card card = {0};
	int rc = device_is_ready(host) ? sd_init(host, &card) : -ENODEV;

	if (rc) {
		snprintk(buf, size, "ERR SD INIT %d", rc);
		return;
	}
	if (card.block_size != sizeof(sector) || !card.block_count) {
		snprintk(buf, size, "ERR SD GEOMETRY");
		return;
	}
	struct sd_layout info;
	rc = sd_layout_read(&info, card.block_count, sector, read_sector, &card);
	if (rc) {
		snprintk(buf, size, "ERR SD READ %d", rc);
		return;
	}
	snprintk(buf, size, "OK SD SECTORS %u BLOCK %u MIB %u TABLE %s START %u FS %s",
		 card.block_count, card.block_size, card.block_count / 2048, info.table, info.start,
		 info.fs);
}
