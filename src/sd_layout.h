#pragma once
#include <stdint.h>
struct sd_layout {
	const char *table;
	const char *fs;
	uint32_t start;
};

typedef int (*sector_reader)(void *ctx, uint32_t lba, uint8_t *sector);
int sd_layout_read(struct sd_layout *info, uint32_t count, uint8_t *sector, sector_reader read,
		   void *ctx);
