#include "sd_layout.h"
#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>

static uint8_t first[512], second[512];
static uint32_t fail_at = UINT32_MAX;
static uint32_t reads;

static int read_sector(void *ctx, uint32_t lba, uint8_t *out)
{
	(void)ctx;
	assert(lba == 0 || lba == 63);
	reads++;
	if (lba == fail_at) return -EIO;
	memcpy(out, lba == 0 ? first : second, 512);
	return 0;
}

int main(void)
{
	struct sd_layout result;
	uint8_t buf[512];

	assert(sd_layout_read(&result, 4096, buf, read_sector, NULL) == 0);
	assert(!strcmp(result.table, "UNKNOWN"));
	first[510] = 0x55;
	first[511] = 0xaa;
	first[0] = 0xeb;
	memcpy(first + 3, "EXFAT   ", 8);
	assert(sd_layout_read(&result, 4096, buf, read_sector, NULL) == 0);
	assert(!strcmp(result.fs, "exFAT") && !strcmp(result.table, "DIRECT"));

	first[0] = 0;
	first[446 + 4] = 0x0c;
	first[446 + 8] = 63;
	first[446 + 13] = 15;
	second[0] = 0xeb;
	second[510] = 0x55;
	second[511] = 0xaa;
	second[12] = 2;
	second[13] = 8;
	second[16] = 2;
	memcpy(second + 82, "FAT32   ", 8);
	assert(sd_layout_read(&result, 4096, buf, read_sector, NULL) == 0);
	assert(result.start == 63 && !strcmp(result.fs, "FAT32") && !strcmp(result.table, "MBR"));

	reads = 0;
	first[446 + 13] = 16;
	assert(sd_layout_read(&result, 4096, buf, read_sector, NULL) == 0);
	assert(!strcmp(result.fs, "UNKNOWN") && reads == 1);
	first[446 + 13] = 15;
	first[446 + 4] = 0xee;
	assert(sd_layout_read(&result, 4096, buf, read_sector, NULL) == 0);
	assert(!strcmp(result.table, "PROTECTIVE_MBR") && reads == 2);
	first[446 + 4] = 0x0c;
	fail_at = 63;
	assert(sd_layout_read(&result, 4096, buf, read_sector, NULL) == -EIO);
	fail_at = 0;
	assert(sd_layout_read(&result, 4096, buf, read_sector, NULL) == -EIO);
	puts("SD layout tests passed");
}
