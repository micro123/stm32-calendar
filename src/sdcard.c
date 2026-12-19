#include <zephyr/storage/disk_access.h>
#include <zephyr/sys/printk.h>
#include "sd_layout.h"

#define SD_DISK "SD"

static int read_sector(void *ctx, uint32_t lba, uint8_t *sector)
{
	(void)ctx;
	return disk_access_read(SD_DISK, sector, lba, 1);
}

/* Probe only when requested. No card-detect line is available on this board. */
void sd_status(char *buf, size_t size)
{
	static uint8_t sector[512] __aligned(32);
	uint32_t sectors = 0, block = 0;
	int rc = disk_access_init(SD_DISK);
	if (rc) {
		snprintk(buf, size, "ERR SD INIT %d", rc);
		return;
	}
	if (disk_access_ioctl(SD_DISK, DISK_IOCTL_GET_SECTOR_COUNT, &sectors) ||
	    disk_access_ioctl(SD_DISK, DISK_IOCTL_GET_SECTOR_SIZE, &block)) {
		snprintk(buf, size, "ERR SD GEOMETRY");
		return;
	}
	if (block != sizeof(sector) || !sectors) {
		snprintk(buf, size, "ERR SD GEOMETRY");
		return;
	}
	struct sd_layout info;
	rc = sd_layout_read(&info, sectors, sector, read_sector, NULL);
	if (rc) {
		snprintk(buf, size, "ERR SD READ %d", rc);
		return;
	}
	snprintk(buf, size, "OK SD SECTORS %u BLOCK %u MIB %u TABLE %s START %u FS %s",
		 sectors, block, sectors / 2048, info.table, info.start, info.fs);
}
